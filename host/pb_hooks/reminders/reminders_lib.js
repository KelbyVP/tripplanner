/// <reference path="../../pb_data/types.d.ts" />
/**
 * Pure reminder evaluator (Brief 02).
 * No database, no network, no clock: pass `today` as YYYY-MM-DD (UTC date).
 *
 * Also loaded by Node tests via createRequire.
 *
 * Day math lives in shared/date_lib.js. The names below are those functions.
 */

/**
 * Default watch offsets (days before expires_on) when document.watch_rule is
 * empty, one row per `documents.kind`.
 *
 * TDD step 2b.1 (gap S25): this table and the `documents.kind` select column
 * were written separately, so a new document type was two edits and nothing
 * compared them. sync-vocabulary.mjs refuses a pack whose offsets do not cover
 * every kind, and host/tests/schema/vocabulary_twin.test.js refuses a pack
 * whose kinds are not the column's.
 */
var DEFAULT_WATCH = require("../vocabulary_pack.js").default_watch

var taskPolicy = require("./task_policy_lib.js")
var packLib = require("../shared/pack_lib.js")
var dates = require("../shared/date_lib.js")
var ids = require("../shared/ids_lib.js")
var parseUTC = dates.parseUTC
var formatUTC = dates.formatUTC
var addDays = dates.addDays
var asId = ids.asId

// TDD step 2b.3 (gap S18): this was byte-identical to entry_rules_lib's copy.
var cmpDate = packLib.cmpDate

/**
 * fire_date = deadline - remediation_days - buffer_days
 */
function computeFireDate(deadline, remediationDays, bufferDays) {
  var rem = typeof remediationDays === "number" && isFinite(remediationDays)
    ? Math.trunc(remediationDays)
    : 0
  var buf = typeof bufferDays === "number" && isFinite(bufferDays)
    ? Math.trunc(bufferDays)
    : 0
  return addDays(deadline, -(rem + buf))
}

function watchOffsets(doc) {
  if (doc && Array.isArray(doc.watch_rule) && doc.watch_rule.length) {
    var out = []
    for (var i = 0; i < doc.watch_rule.length; i++) {
      var n = Number(doc.watch_rule[i])
      if (isFinite(n) && n >= 0) out.push(Math.trunc(n))
    }
    return uniqueNums(out)
  }
  var kind = (doc && doc.kind) || "other"
  return (DEFAULT_WATCH[kind] || DEFAULT_WATCH.other).slice()
}

function uniqueNums(arr) {
  var seen = {}
  var out = []
  for (var i = 0; i < arr.length; i++) {
    var k = arr[i]
    if (seen[k]) continue
    seen[k] = true
    out.push(k)
  }
  out.sort(function (a, b) { return b - a })
  return out
}

/**
 * Standing-watch concern identity. Trip passport prompts reuse the same key
 * so trip + standing collapse on (document, offset).
 */
function watchConcernKey(docId, offset) {
  return "watch:" + asId(docId || "unknown") + ":" + offset
}

function isPastTrip(trip, today) {
  if (!trip || typeof trip !== "object" || !today || !parseUTC(today)) return false
  var end = trip.end ? String(trip.end).slice(0, 10) : ""
  var start = trip.start ? String(trip.start).slice(0, 10) : ""
  var cutoff = end && parseUTC(end) ? end : start && parseUTC(start) ? start : ""
  if (!cutoff) return false
  return cmpDate(cutoff, today) < 0
}

/**
 * @param {object} input
 * @param {object[]} input.travelers
 * @param {object[]} input.documents
 * @param {object[]} input.trips  each may have prompts: [...]
 * @param {string} input.today YYYY-MM-DD UTC
 * @returns {object[]} notices ready for task upsert
 */
function evaluate(input) {
  if (!input || typeof input !== "object") {
    throw new Error("evaluate: input object required")
  }
  var today = input.today
  if (!parseUTC(today)) {
    throw new Error("evaluate: today must be YYYY-MM-DD")
  }

  var documents = Array.isArray(input.documents) ? input.documents : []
  var trips = Array.isArray(input.trips) ? input.trips : []

  var notices = []
  var docScopeById = {}

  // ---- Standing document watches ----
  for (var d = 0; d < documents.length; d++) {
    var doc = documents[d]
    var docId = asId(doc && doc.id)
    var docScope = asId(doc && (doc.scope_id || doc.scope))
    if (docId && docScope) docScopeById[docId] = docScope

    var expires = doc && doc.expires_on
    if (!expires) continue
    if (!parseUTC(expires)) continue

    var travId = asId(doc.traveler_id || doc.traveler)
    var offsets = watchOffsets(doc)
    var confirmed = doc.last_confirmed_on ? String(doc.last_confirmed_on).slice(0, 10) : ""

    for (var o = 0; o < offsets.length; o++) {
      var offset = offsets[o]
      var fireDate = addDays(expires, -offset)
      if (!fireDate) continue
      if (cmpDate(fireDate, today) > 0) continue
      if (confirmed && cmpDate(confirmed, fireDate) >= 0) continue

      notices.push(packLib.makeNotice({
        source: "watch",
        concern_key: watchConcernKey(docId, offset),
        fire_date: fireDate,
        deadline: expires,
        remediation_days: 0,
        buffer_days: 0,
        offset_days: offset,
        title: "A document needs attention",
        traveler_id: travId || null,
        document_id: docId || null,
        trip_id: null,
        scope_id: asId(doc.scope_id || doc.scope) || null,
        module: "documents",
      }))
    }
  }

  // ---- Trip-triggered prompts ----
  for (var p = 0; p < trips.length; p++) {
    var trip = trips[p]
    if (!trip || isPastTrip(trip, today)) continue
    var prompts = Array.isArray(trip.prompts) ? trip.prompts : []
    for (var i = 0; i < prompts.length; i++) {
      var pr = prompts[i]
      if (!pr || !pr.deadline || !parseUTC(pr.deadline)) continue
      var rem = pr.remediation_days
      var buf = pr.buffer_days
      var fire = computeFireDate(pr.deadline, rem, buf)
      if (!fire) continue
      if (cmpDate(fire, today) > 0) continue

      var tTrav = asId(pr.traveler_id || pr.traveler)
      var tDoc = asId(pr.document_id || pr.document)
      var ckey =
        pr.concern_key ||
        ("trip:" + asId(trip.id || "t") + ":" + (pr.concern || pr.title || i))

      // Prefer explicit source; otherwise the concern key's namespace decides.
      // TDD step 2b.5 (gap S34): this read `indexOf("entry:") === 0 ? "entry"
      // : "trip"`, a third policy keyed on a literal in a third file.
      var source = pr.source
      if (!source) {
        source = taskPolicy.sourceFor(ckey)
      }

      var notice = packLib.makeNotice({
        source: source,
        concern_key: ckey,
        fire_date: fire,
        deadline: pr.deadline,
        remediation_days: typeof rem === "number" ? Math.trunc(rem) : 0,
        buffer_days: typeof buf === "number" ? Math.trunc(buf) : 0,
        offset_days: pr.offset_days,
        title: pr.title || "A document needs attention",
        traveler_id: tTrav || null,
        document_id: tDoc || null,
        trip_id: asId(trip.id) || null,
        scope_id:
          (tDoc && docScopeById[tDoc]) ||
          asId(pr.scope_id || trip.scope_id || trip.scope) ||
          null,
        module: pr.module || "timeline",
      })
      if (pr.authority) notice.authority = pr.authority
      if (pr.pack_version) notice.pack_version = pr.pack_version
      if (pr.detail) notice.detail = pr.detail
      notices.push(notice)
    }
  }

  // ---- Deduplicate on concern_key; keep earliest fire_date ----
  var byKey = {}
  for (var n = 0; n < notices.length; n++) {
    var notice = notices[n]
    var key = notice.concern_key
    var prev = byKey[key]
    if (!prev || cmpDate(notice.fire_date, prev.fire_date) < 0) {
      byKey[key] = notice
    }
  }

  var result = []
  var keys = Object.keys(byKey)
  for (var k = 0; k < keys.length; k++) {
    result.push(byKey[keys[k]])
  }
  result.sort(function (a, b) {
    return cmpDate(a.fire_date, b.fire_date) ||
      String(a.concern_key).localeCompare(String(b.concern_key))
  })
  return result
}

/**
 * Relative trip prompts from start/end only (no Escape calendar dates).
 * Passport validity is expanded separately so keys match standing watches.
 */
function buildRelativeTripPrompts(tripPlain) {
  var start = tripPlain.start ? String(tripPlain.start).slice(0, 10) : ""
  var end = tripPlain.end ? String(tripPlain.end).slice(0, 10) : ""
  if (!start || !parseUTC(start)) return []
  var id = tripPlain.id || "t"
  var scope = asId(tripPlain.scope_id || tripPlain.scope)
  return [
    packLib.makeNotice({
      concern_key: "trip:" + id + ":checkin",
      deadline: start,
      remediation_days: 0,
      buffer_days: 1,
      title: "Online check-in opens",
      module: "timeline",
      scope_id: scope,
    }),
    packLib.makeNotice({
      concern_key: "trip:" + id + ":card_notice",
      deadline: start,
      remediation_days: 0,
      buffer_days: 7,
      title: "Card travel notice",
      module: "timeline",
      scope_id: scope,
    }),
    // cash_order moved to cash_planner_lib.buildCashOrderPrompt (Brief 04) —
    // Scope B bank-order scope with amount detail; not trip Scope A.
  ]
}

/**
 * Trip passport prompts that reuse standing-watch concern keys so they collapse.
 * fire formula: deadline = trip end (or start), rem 42, buffer 14.
 */
function buildPassportTripPrompts(tripPlain, documents) {
  var start = tripPlain.start ? String(tripPlain.start).slice(0, 10) : ""
  var end = tripPlain.end ? String(tripPlain.end).slice(0, 10) : ""
  var deadline = end && parseUTC(end) ? end : start
  if (!deadline || !parseUTC(deadline)) return []
  var tripScope = asId(tripPlain.scope_id || tripPlain.scope)
  var docs = Array.isArray(documents) ? documents : []
  var out = []
  for (var i = 0; i < docs.length; i++) {
    var doc = docs[i]
    if ((doc.kind || "") !== "passport") continue
    var docId = asId(doc.id)
    if (!docId) continue
    var travId = asId(doc.traveler_id || doc.traveler)
    var docScope = asId(doc.scope_id || doc.scope) || tripScope
    var offsets = watchOffsets(doc)
    for (var o = 0; o < offsets.length; o++) {
      var offset = offsets[o]
      out.push(packLib.makeNotice({
        concern_key: watchConcernKey(docId, offset),
        deadline: deadline,
        remediation_days: 42,
        buffer_days: 14,
        offset_days: offset,
        title: "Passport validity for this sailing",
        module: "documents",
        scope_id: docScope,
        traveler_id: travId || null,
        document_id: docId,
      }))
    }
  }
  return out
}

/**
 * Shared field bag for task create/update (Node seed + tests).
 * Does not set status — hooks derive status from state.
 */
function noticeToTaskFields(notice) {
  var fields = {
    title: notice.title || "A document needs attention",
    module: notice.module || "documents",
    source: notice.source,
    concern_key: notice.concern_key,
    fire_date: notice.fire_date,
    deadline: notice.deadline,
    remediation_days: notice.remediation_days || 0,
    buffer_days: notice.buffer_days || 0,
    lead_days: notice.offset_days || notice.remediation_days || 0,
    due_rule: "fire_date=" + notice.fire_date,
    state: "due",
    traveler: notice.traveler_id || undefined,
    document: notice.document_id || undefined,
    trip: notice.trip_id || undefined,
  }
  // Clear stale meta on rewrite. SelectField authority: null/omit, never "".
  // pack_version/detail (text) use null clear for the same rewrite semantics.
  fields.authority = notice.authority ? notice.authority : null
  fields.pack_version = notice.pack_version ? notice.pack_version : null
  fields.detail = notice.detail ? notice.detail : null
  return fields
}

module.exports = {
  evaluate: evaluate,
  isPastTrip: isPastTrip,
  computeFireDate: computeFireDate,
  addDays: addDays,
  parseUTC: parseUTC,
  formatUTC: formatUTC,
  asId: asId,
  watchOffsets: watchOffsets,
  watchConcernKey: watchConcernKey,
  buildRelativeTripPrompts: buildRelativeTripPrompts,
  buildPassportTripPrompts: buildPassportTripPrompts,
  noticeToTaskFields: noticeToTaskFields,
  DEFAULT_WATCH: DEFAULT_WATCH,
  cmpDate: cmpDate,
}
