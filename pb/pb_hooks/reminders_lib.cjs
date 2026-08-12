/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure reminder evaluator (Brief 02).
 * No database, no network, no clock: pass `today` as YYYY-MM-DD (UTC date).
 *
 * Also loaded by Node tests via createRequire.
 */

/** Default watch offsets (days before expires_on) when document.watch_rule is empty. */
var DEFAULT_WATCH = {
  passport: [365, 180],
  visa: [90, 30],
  insurance: [60, 14],
  boarding_pass: [14, 3],
  other: [30],
}

function parseUTC(iso) {
  if (!iso || typeof iso !== "string") return null
  var m = /^(\d{4})-(\d{2})-(\d{2})/.exec(iso)
  if (!m) return null
  var y = Number(m[1])
  var mo = Number(m[2]) - 1
  var d = Number(m[3])
  var dt = new Date(Date.UTC(y, mo, d))
  if (dt.getUTCFullYear() !== y || dt.getUTCMonth() !== mo || dt.getUTCDate() !== d) {
    return null
  }
  return dt
}

function formatUTC(dt) {
  var y = dt.getUTCFullYear()
  var m = String(dt.getUTCMonth() + 1)
  if (m.length < 2) m = "0" + m
  var d = String(dt.getUTCDate())
  if (d.length < 2) d = "0" + d
  return y + "-" + m + "-" + d
}

function addDays(iso, days) {
  var dt = parseUTC(iso)
  if (!dt) return null
  if (typeof days !== "number" || !isFinite(days)) return null
  dt.setUTCDate(dt.getUTCDate() + Math.trunc(days))
  return formatUTC(dt)
}

function cmpDate(a, b) {
  if (a < b) return -1
  if (a > b) return 1
  return 0
}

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

function asId(v) {
  if (!v) return ""
  if (typeof v === "string") return v
  if (v.id) return String(v.id)
  return ""
}

/**
 * @param {object} input
 * @param {object[]} input.travelers
 * @param {object[]} input.documents
 * @param {object[]} input.trips  each may have prompts: [{ concern, deadline, remediation_days, buffer_days, title, traveler_id? }]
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

  var travelers = Array.isArray(input.travelers) ? input.travelers : []
  var documents = Array.isArray(input.documents) ? input.documents : []
  var trips = Array.isArray(input.trips) ? input.trips : []

  var travelerById = {}
  for (var t = 0; t < travelers.length; t++) {
    var tr = travelers[t]
    var tid = asId(tr.id)
    if (tid) travelerById[tid] = tr
  }

  var notices = []

  // ---- Standing document watches ----
  for (var d = 0; d < documents.length; d++) {
    var doc = documents[d]
    var expires = doc.expires_on
    if (!expires) continue
    if (!parseUTC(expires)) continue

    var travId = asId(doc.traveler_id || doc.traveler)
    var offsets = watchOffsets(doc)
    var confirmed = doc.last_confirmed_on ? String(doc.last_confirmed_on).slice(0, 10) : ""

    for (var o = 0; o < offsets.length; o++) {
      var offset = offsets[o]
      var fireDate = addDays(expires, -offset)
      if (!fireDate) continue

      // Already past expiry: still surface one expired concern once if unconfirmed
      // and fire window reached (fireDate <= today).
      if (cmpDate(fireDate, today) > 0) continue

      // If user confirmed on/after this fire date against current expiry, skip.
      if (confirmed && cmpDate(confirmed, fireDate) >= 0) continue

      var concern =
        "watch:" + asId(doc.id || "unknown") + ":" + offset
      notices.push({
        source: "watch",
        concern_key: concern,
        fire_date: fireDate,
        deadline: expires,
        remediation_days: 0,
        buffer_days: 0,
        offset_days: offset,
        title: "A document needs attention",
        traveler_id: travId || null,
        document_id: asId(doc.id) || null,
        trip_id: null,
        scope_id: asId(doc.scope_id || doc.scope) || null,
        module: "documents",
      })
    }
  }

  // ---- Trip-triggered prompts ----
  for (var p = 0; p < trips.length; p++) {
    var trip = trips[p]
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

      notices.push({
        source: "trip",
        concern_key: ckey,
        fire_date: fire,
        deadline: pr.deadline,
        remediation_days: typeof rem === "number" ? Math.trunc(rem) : 0,
        buffer_days: typeof buf === "number" ? Math.trunc(buf) : 0,
        title: pr.title || "A document needs attention",
        traveler_id: tTrav || null,
        document_id: tDoc || null,
        trip_id: asId(trip.id) || null,
        scope_id: asId(trip.scope_id || trip.scope || pr.scope_id) || null,
        module: pr.module || "timeline",
      })
    }
  }

  // ---- Deduplicate on concern_key; keep earliest fire_date ----
  // Trip prompt and standing watch collapse when they share concern_key.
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

module.exports = {
  evaluate: evaluate,
  computeFireDate: computeFireDate,
  addDays: addDays,
  parseUTC: parseUTC,
  formatUTC: formatUTC,
  watchOffsets: watchOffsets,
  DEFAULT_WATCH: DEFAULT_WATCH,
}
