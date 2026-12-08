/// <reference path="../../pb_data/types.d.ts" />
/**
 * Pure reminder evaluation assembly.
 * No app handle, no clock, no console: every input arrives as an argument.
 * Callers set state only; status is derived by the tasks hook.
 */

var rem = require("./reminders_lib.js")
var entry = require("../entry/entry_rules_lib.js")
var cashLib = require("../cash/cash_planner_lib.js")
var bundle = require("../shared/prompt_bundle_lib.js")
var packLib = require("../shared/pack_lib.js")
var policy = require("./task_policy_lib.js")

var asId = rem.asId

function sliceDay(val) {
  return val ? String(val).slice(0, 10) : ""
}

function recordToPlainDoc(rec, u) {
  u = u || { asId: asId }
  var plain = {
    id: rec.id,
    kind: rec.get("kind"),
    expires_on: sliceDay(rec.get("expires_on")),
    // The one reader. A json column reaches the JSVM as the bytes of its
    // text, so a bare get handed watchOffsets character codes and a
    // 180/90/30 passport was watched at 93, 91, 57, 56, 51, 49, 48 and 44
    // days - eight reminders on wrong dates, and no error anywhere.
    watch_rule: packLib.recordValue(rec, "watch_rule"),
    last_confirmed_on: sliceDay(rec.get("last_confirmed_on")),
    traveler: u.asId(rec.get("traveler")),
    traveler_id: u.asId(rec.get("traveler")),
    scope: u.asId(rec.get("scope")),
    scope_id: u.asId(rec.get("scope")),
  }
  var issued = rec.get("issued_on")
  if (issued) plain.issued_on = sliceDay(issued)
  var issuing = rec.get("issuing_country")
  if (issuing) plain.issuing_country = issuing
  return plain
}

/**
 * Miss (empty list) stays distinct from a lookup failure (throw).
 * Callers must not pass a thrown result.
 */
function firstRecordOrNull(rows) {
  if (!Array.isArray(rows)) {
    throw new Error("reminders: lookup must return a list")
  }
  if (!rows.length) return null
  return rows[0]
}

/**
 * Apply the ONE notice-to-task map to a record.
 *
 * TDD step 2b.4 (gap S26): this body used to spell fifteen `rec.set(...)`
 * calls, and `reminders_lib.noticeToTaskFields` spelled the same fifteen for
 * the Node seed and the SDK, with nothing comparing them. They could drift so
 * that every test passed while production wrote a different set of fields.
 * `noticeToTaskFields` is the map; this function only applies it.
 *
 * `undefined` is skipped rather than written, because the three relations are
 * `undefined` when the notice names none and PocketBase rejects a relation set
 * to an empty value. `null` IS written: a select or text field is cleared with
 * null, never with "", and both halves of the pair have always agreed on that.
 */
function applyNoticeToRecord(rec, notice) {
  var fields = rem.noticeToTaskFields(notice)
  var keys = Object.keys(fields)
  for (var i = 0; i < keys.length; i++) {
    if (fields[keys[i]] === undefined) continue
    rec.set(keys[i], fields[keys[i]])
  }
  // status derived by tasks hook on create/update
}

function daysByTripOf(daysIn) {
  var daysByTrip = {}
  var list = Array.isArray(daysIn) ? daysIn : []
  for (var d = 0; d < list.length; d++) {
    var dayRec = list[d]
    var dayTripId = asId(dayRec.trip_id || dayRec.trip)
    if (!dayTripId) continue
    if (!daysByTrip[dayTripId]) daysByTrip[dayTripId] = []
    daysByTrip[dayTripId].push({
      date: sliceDay(dayRec.date),
      country: dayRec.country || "",
      kind: dayRec.kind,
    })
  }
  return daysByTrip
}

function cashOptsForTrip(cash, cashPack, plain, plainCashPlans) {
  var tripPlans = []
  var planScopeIds = []
  var list = Array.isArray(plainCashPlans) ? plainCashPlans : []
  for (var tpi = 0; tpi < list.length; tpi++) {
    if (list[tpi].trip_id !== plain.id) continue
    tripPlans.push(list[tpi])
    if (list[tpi].scope_id) planScopeIds.push(list[tpi].scope_id)
  }
  var bankScope = cash.resolveBankOrderScope({}, planScopeIds, plain)
  if (bankScope && typeof bankScope === "object") return { cash_order_prompt: bankScope }
  if (!bankScope) return null
  return {
    bank_order_scope_id: bankScope,
    cash_plans: tripPlans,
    pack_version: cashPack.pack_version,
    home_currency: cashPack.home_currency || "USD",
  }
}

function plainTripOf(tr, daysByTrip, plainTrav, plainScopes, plainDocs, plainCashPlans, pack, cash, cashPack) {
  var plain = {
    id: tr.id,
    scope: asId(tr.scope || tr.scope_id),
    scope_id: asId(tr.scope_id || tr.scope),
    start: sliceDay(tr.start),
    end: sliceDay(tr.end),
    reservation: tr.reservation || "",
  }
  var party = entry.selectTripParty(plain, plainTrav, plainScopes, {})
  var partyIds = {}
  for (var p = 0; p < party.length; p++) {
    var pid = asId(party[p].id)
    if (pid) partyIds[pid] = true
  }
  var partyDocs = []
  for (var pd = 0; pd < plainDocs.length; pd++) {
    var docTrav = asId(plainDocs[pd].traveler_id || plainDocs[pd].traveler)
    if (docTrav && partyIds[docTrav]) partyDocs.push(plainDocs[pd])
  }
  plain.prompts = bundle.buildTripPromptBundle(
    plain,
    daysByTrip[plain.id] || [],
    party,
    partyDocs,
    pack,
    cashOptsForTrip(cash, cashPack, plain, plainCashPlans)
  )
  plain.trip_primary_scope_id = plain.scope_id
  return plain
}

function stampPrimaryScopes(notices, primaryByTrip) {
  for (var n = 0; n < notices.length; n++) {
    var notice = notices[n]
    if (notice.trip_id && primaryByTrip[notice.trip_id]) {
      notice.trip_primary_scope_id = primaryByTrip[notice.trip_id]
    }
  }
  return notices
}

function assembleNotices(input) {
  if (!input || typeof input !== "object") {
    throw new Error("assembleNotices: input object required")
  }
  if (!input.today) throw new Error("assembleNotices: today required")

  var pack = input.entryPack || entry.loadPack()
  var cashPack = input.cashPack || cashLib.loadCashPack()
  var cash = input.cash || cashLib
  var plainDocs = Array.isArray(input.documents) ? input.documents : []
  var plainTrav = Array.isArray(input.travelers) ? input.travelers : []
  var plainScopes = Array.isArray(input.scopes) ? input.scopes : []
  var plainCashPlans = Array.isArray(input.cashPlans) ? input.cashPlans : []
  var daysByTrip = daysByTripOf(input.days)
  var tripsIn = Array.isArray(input.trips) ? input.trips : []
  var onTripError = typeof input.onTripError === "function" ? input.onTripError : null
  var plainTrips = []
  var primaryByTrip = {}
  for (var k = 0; k < tripsIn.length; k++) {
    var tr = tripsIn[k]
    if (!tr || rem.isPastTrip(tr, input.today)) continue
    try {
      var plain = plainTripOf(
        tr,
        daysByTrip,
        plainTrav,
        plainScopes,
        plainDocs,
        plainCashPlans,
        pack,
        cash,
        cashPack
      )
      primaryByTrip[plain.id] = plain.scope_id
      plainTrips.push(plain)
    } catch (tripErr) {
      if (onTripError) onTripError(tr, tripErr)
    }
  }
  var notices = rem.evaluate({
    today: input.today,
    travelers: plainTrav,
    documents: plainDocs,
    trips: plainTrips,
  })
  return stampPrimaryScopes(notices, primaryByTrip)
}

function scopeMismatchReason(concernKey) {
  var boundId = policy.scopeBoundIdOf(concernKey)
  if (boundId) return boundId + "_scope_mismatch"
  var rows = policy.policiesFor(concernKey)
  var ns = rows.length ? rows[0].id : "task"
  return ns + "_scope_mismatch"
}

function planTaskUpsert(existing, notice) {
  if (!notice || !notice.concern_key) {
    return { action: "skip", notice: notice, reason: "no_concern" }
  }
  if (!asId(notice.scope_id)) {
    return { action: "skip", notice: notice, reason: "no_scope" }
  }
  if (!existing) return { action: "create", notice: notice }
  var state = String(existing.state || "")
  if (state === "confirmed" || state === "dismissed") {
    return { action: "skip", notice: notice, reason: "terminal_state" }
  }
  var existScope = asId(existing.scope_id || existing.scope)
  var wantScope = asId(notice.scope_id)
  if (existScope && wantScope && existScope !== wantScope) {
    return {
      action: "delete_then_create",
      notice: notice,
      reason: scopeMismatchReason(notice.concern_key),
    }
  }
  return { action: "update", notice: notice }
}

module.exports = {
  assembleNotices: assembleNotices,
  applyNoticeToRecord: applyNoticeToRecord,
  recordToPlainDoc: recordToPlainDoc,
  firstRecordOrNull: firstRecordOrNull,
  planTaskUpsert: planTaskUpsert,
}
