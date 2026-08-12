/// <reference path="../pb_data/types.d.ts" />
/**
 * Shared helpers for reminder hooks and Node workers.
 * Plain CJS so PB JSVM and Node createRequire both load it.
 */

function asId(v) {
  if (!v) return ""
  if (typeof v === "string") return v
  if (v.id) return String(v.id)
  return ""
}

function todayUTC(d) {
  var dt = d || new Date()
  var y = dt.getUTCFullYear()
  var m = String(dt.getUTCMonth() + 1)
  if (m.length < 2) m = "0" + m
  var day = String(dt.getUTCDate())
  if (day.length < 2) day = "0" + day
  return y + "-" + m + "-" + day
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

function addDays(iso, days) {
  var dt = parseUTC(iso)
  if (!dt) return null
  if (typeof days !== "number" || !isFinite(days)) return null
  dt.setUTCDate(dt.getUTCDate() + Math.trunc(days))
  var y = dt.getUTCFullYear()
  var m = String(dt.getUTCMonth() + 1)
  if (m.length < 2) m = "0" + m
  var d = String(dt.getUTCDate())
  if (d.length < 2) d = "0" + d
  return y + "-" + m + "-" + d
}

/** Days between two YYYY-MM-DD strings (b - a). */
function daysBetween(a, b) {
  var da = parseUTC(a)
  var db = parseUTC(b)
  if (!da || !db) return null
  return Math.round((db - da) / 86400000)
}

/**
 * Engine state is the single source of truth.
 * status is derived for legacy UI fields only.
 */
function statusFromState(state) {
  if (state === "confirmed") return "done"
  if (state === "dismissed") return "skipped"
  return "open"
}

/** Default repeat interval (days) between re-sends while still due. */
var RESEND_AFTER_DAYS = 3

function shouldResend(task, today, resendAfterDays) {
  var state = task.state || task.get && task.get("state")
  if (state === "confirmed" || state === "dismissed") return false
  if (state === "due" || state === "open" || !state) return true
  if (state !== "sent") return true
  var last = task.last_sent_at || (task.get && task.get("last_sent_at"))
  if (!last) return true
  var lastDay = String(last).slice(0, 10)
  var n = typeof resendAfterDays === "number" ? resendAfterDays : RESEND_AFTER_DAYS
  var gap = daysBetween(lastDay, today)
  if (gap === null) return true
  return gap >= n
}

/**
 * Relative trip prompts derived only from start/end (any trip).
 * Absolute Escape calendar dates live in tools/seed-escape-deadlines.mjs only.
 */
function buildRelativeTripPrompts(tripPlain) {
  var start = tripPlain.start ? String(tripPlain.start).slice(0, 10) : ""
  var end = tripPlain.end ? String(tripPlain.end).slice(0, 10) : ""
  if (!start || !parseUTC(start)) return []
  var id = tripPlain.id || "t"
  var scope = asId(tripPlain.scope_id || tripPlain.scope)
  var prompts = [
    {
      concern_key: "trip:" + id + ":checkin",
      deadline: start,
      remediation_days: 0,
      buffer_days: 1,
      title: "Online check-in opens",
      module: "timeline",
      scope_id: scope,
    },
    {
      concern_key: "trip:" + id + ":card_notice",
      deadline: start,
      remediation_days: 0,
      buffer_days: 7,
      title: "Card travel notice",
      module: "timeline",
      scope_id: scope,
    },
    {
      concern_key: "trip:" + id + ":cash_order",
      deadline: start,
      remediation_days: 14,
      buffer_days: 3,
      title: "Order foreign cash",
      module: "budget",
      scope_id: scope,
    },
    {
      concern_key: "trip:" + id + ":passport_trip",
      deadline: end && parseUTC(end) ? end : start,
      remediation_days: 42,
      buffer_days: 14,
      title: "Passport validity for this sailing",
      module: "documents",
      scope_id: scope,
    },
  ]
  return prompts
}

module.exports = {
  asId: asId,
  todayUTC: todayUTC,
  parseUTC: parseUTC,
  addDays: addDays,
  daysBetween: daysBetween,
  statusFromState: statusFromState,
  shouldResend: shouldResend,
  RESEND_AFTER_DAYS: RESEND_AFTER_DAYS,
  buildRelativeTripPrompts: buildRelativeTripPrompts,
}
