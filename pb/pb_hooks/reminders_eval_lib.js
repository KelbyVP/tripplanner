/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure evaluation projection and notice-to-task mapping.
 * No app handle, no clock, and no log sink. Pass a loaded snapshot and today.
 */

/** PB JSVM: __hooks absolute. Node tests: relative next to this file. */
function hookRequire(name) {
  if (typeof __hooks !== "undefined" && __hooks) {
    return require(__hooks + "/" + name)
  }
  return require("./" + name)
}

function loadUtil() {
  return hookRequire("reminders_util.js")
}

function loadLib() {
  return hookRequire("reminders_lib.js")
}

function loadEntryRules() {
  return hookRequire("entry_rules_lib.js")
}

function loadCashPlanner() {
  return hookRequire("cash_planner_lib.js")
}

function loadPromptBundle() {
  return hookRequire("prompt_bundle_lib.js")
}

function recordToPlainDoc(rec, u) {
  var plain = {
    id: rec.id,
    kind: rec.get("kind"),
    expires_on: rec.get("expires_on") ? String(rec.get("expires_on")).slice(0, 10) : "",
    watch_rule: rec.get("watch_rule"),
    last_confirmed_on: rec.get("last_confirmed_on")
      ? String(rec.get("last_confirmed_on")).slice(0, 10)
      : "",
    traveler: u.asId(rec.get("traveler")),
    traveler_id: u.asId(rec.get("traveler")),
    scope: u.asId(rec.get("scope")),
    scope_id: u.asId(rec.get("scope")),
  }
  var issued = rec.get("issued_on")
  if (issued) plain.issued_on = String(issued).slice(0, 10)
  var issuing = rec.get("issuing_country")
  if (issuing) plain.issuing_country = issuing
  return plain
}

/**
 * Resolve created_by from already-loaded lookups.
 * A missing lookup is a miss. The caller loads fail-closed.
 */
function resolveCreatedBy(notice, lookups, u) {
  lookups = lookups || {}
  if (notice.created_by && u.asId(notice.created_by)) {
    return u.asId(notice.created_by)
  }
  if (notice.document_id && lookups.document) {
    var by = u.asId(lookups.document.get("created_by"))
    if (by) return by
  }
  if (notice.traveler_id && lookups.traveler) {
    var user = u.asId(lookups.traveler.get("user"))
    if (user) return user
    var tby = u.asId(lookups.traveler.get("created_by"))
    if (tby) return tby
  }
  if (notice.scope_id && lookups.scope) {
    var owners = lookups.scope.get("owners") || []
    if (owners.length) {
      var oid = u.asId(owners[0])
      if (oid) return oid
    }
  }
  return ""
}

function applyNoticeToRecord(rec, notice) {
  rec.set("title", notice.title || "A document needs attention")
  rec.set("module", notice.module || "documents")
  rec.set("source", notice.source)
  rec.set("concern_key", notice.concern_key)
  rec.set("fire_date", notice.fire_date)
  rec.set("deadline", notice.deadline)
  rec.set("remediation_days", notice.remediation_days || 0)
  rec.set("buffer_days", notice.buffer_days || 0)
  rec.set("lead_days", notice.offset_days || notice.remediation_days || 0)
  rec.set("due_rule", "fire_date=" + notice.fire_date)
  if (notice.traveler_id) rec.set("traveler", notice.traveler_id)
  if (notice.document_id) rec.set("document", notice.document_id)
  if (notice.trip_id) rec.set("trip", notice.trip_id)
  // Clear stale meta on rewrite. SelectField authority must use null (not "").
  // Text fields pack_version/detail also null-clear so SDK/JSVM stay consistent.
  rec.set("authority", notice.authority ? notice.authority : null)
  rec.set("pack_version", notice.pack_version ? notice.pack_version : null)
  rec.set("detail", notice.detail ? notice.detail : null)
  rec.set("state", "due")
  // status derived by tasks hook on create/update
}

function recordToPlainTraveler(trv, u) {
  var travPlain = {
    id: trv.id,
    user: u.asId(trv.get("user")),
    scope: u.asId(trv.get("scope")),
    scope_id: u.asId(trv.get("scope")),
  }
  var nationality = trv.get("nationality")
  if (nationality) travPlain.nationality = nationality
  return travPlain
}

function recordToPlainScope(sc, u) {
  return {
    id: sc.id,
    members: u.asIdList(sc.get("members")),
    trip: u.asId(sc.get("trip")),
  }
}

function recordToPlainCashPlan(cpr, u, cash, cashPack) {
  var country = cpr.get("country") || ""
  return {
    id: cpr.id,
    trip_id: u.asId(cpr.get("trip")),
    scope_id: u.asId(cpr.get("scope")),
    scope: u.asId(cpr.get("scope")),
    country: country,
    currency: cpr.get("currency") || "",
    amount: cpr.get("amount"),
    include_in_bank_order: cash.includeInBankOrder(cashPack, country),
    pack_version: cpr.get("pack_version") || "",
  }
}

/**
 * Evaluate notices from an already-loaded snapshot.
 * today is YYYY-MM-DD. The caller owns the clock.
 */
function runEvaluation(snapshot, today) {
  if (!snapshot || typeof snapshot !== "object") {
    throw new Error("runEvaluation: snapshot is required")
  }
  if (!today) {
    throw new Error("runEvaluation: today is required")
  }
  var u = loadUtil()
  var lib = loadLib()
  var entry = loadEntryRules()
  var cash = loadCashPlanner()
  var bundle = loadPromptBundle()
  var pack = entry.loadPack()
  var cashPack = cash.loadCashPack()

  var docs = snapshot.documents || []
  var travelers = snapshot.travelers || []
  var trips = snapshot.trips || []
  var days = snapshot.days || []
  var scopes = snapshot.scopes || []
  var cashPlanRecs = snapshot.cash_plans || []

  var plainDocs = []
  for (var i = 0; i < docs.length; i++) plainDocs.push(recordToPlainDoc(docs[i], u))

  var plainTrav = []
  for (var j = 0; j < travelers.length; j++) {
    plainTrav.push(recordToPlainTraveler(travelers[j], u))
  }

  var plainScopes = []
  for (var s = 0; s < scopes.length; s++) {
    plainScopes.push(recordToPlainScope(scopes[s], u))
  }

  var plainCashPlans = []
  for (var cp = 0; cp < cashPlanRecs.length; cp++) {
    plainCashPlans.push(recordToPlainCashPlan(cashPlanRecs[cp], u, cash, cashPack))
  }

  var daysByTrip = {}
  for (var d = 0; d < days.length; d++) {
    var dayRec = days[d]
    var dayTripId = u.asId(dayRec.get("trip"))
    if (!dayTripId) continue
    if (!daysByTrip[dayTripId]) daysByTrip[dayTripId] = []
    daysByTrip[dayTripId].push({
      date: dayRec.get("date") ? String(dayRec.get("date")).slice(0, 10) : "",
      country: dayRec.get("country") || "",
      kind: dayRec.get("kind"),
    })
  }

  var plainTrips = []
  var primaryByTrip = {}
  for (var k = 0; k < trips.length; k++) {
    var tr = trips[k]
    var plain = {
      id: tr.id,
      scope: u.asId(tr.get("scope")),
      scope_id: u.asId(tr.get("scope")),
      start: tr.get("start") ? String(tr.get("start")).slice(0, 10) : "",
      end: tr.get("end") ? String(tr.get("end")).slice(0, 10) : "",
      reservation: tr.get("reservation") || "",
    }
    primaryByTrip[plain.id] = plain.scope_id

    var party = entry.selectTripParty(plain, plainTrav, plainScopes, {})
    var partyIds = {}
    for (var p = 0; p < party.length; p++) {
      var pid = u.asId(party[p].id)
      if (pid) partyIds[pid] = true
    }
    var partyDocs = []
    for (var pd = 0; pd < plainDocs.length; pd++) {
      var docTrav = u.asId(plainDocs[pd].traveler_id || plainDocs[pd].traveler)
      if (docTrav && partyIds[docTrav]) partyDocs.push(plainDocs[pd])
    }
    var daysForTrip = daysByTrip[plain.id] || []

    var tripPlans = []
    var planScopeIds = []
    for (var tpi = 0; tpi < plainCashPlans.length; tpi++) {
      if (plainCashPlans[tpi].trip_id !== plain.id) continue
      tripPlans.push(plainCashPlans[tpi])
      if (plainCashPlans[tpi].scope_id) planScopeIds.push(plainCashPlans[tpi].scope_id)
    }
    var bankScope = cash.resolveBankOrderScope({}, planScopeIds, plain)
    // Always pass cashOpts so two bank scopes still emit a named prompt (C33).
    var cashOpts = {
      bank_order_scope_id: bankScope || "",
      plan_scope_ids: planScopeIds,
      cash_plans: tripPlans,
      pack_version: cashPack.pack_version,
      home_currency: cashPack.home_currency || "USD",
    }

    plain.prompts = bundle.buildTripPromptBundle(
      plain,
      daysForTrip,
      party,
      partyDocs,
      pack,
      cashOpts
    )
    plain.trip_primary_scope_id = plain.scope_id
    plainTrips.push(plain)
  }

  var notices = lib.evaluate({
    today: today,
    travelers: plainTrav,
    documents: plainDocs,
    trips: plainTrips,
  })

  for (var n = 0; n < notices.length; n++) {
    var notice = notices[n]
    if (notice.trip_id && primaryByTrip[notice.trip_id]) {
      notice.trip_primary_scope_id = primaryByTrip[notice.trip_id]
    }
  }
  return { notices: notices, primaryByTrip: primaryByTrip }
}

module.exports = {
  runEvaluation: runEvaluation,
  resolveCreatedBy: resolveCreatedBy,
  applyNoticeToRecord: applyNoticeToRecord,
  recordToPlainDoc: recordToPlainDoc,
}
