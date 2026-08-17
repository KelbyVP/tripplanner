/// <reference path="../pb_data/types.d.ts" />
/**
 * Shared helpers for reminder hooks and Node workers.
 * Date math comes from reminders_lib (lazy require — single pure source).
 * This module owns clock (todayUTC) and delivery policy (shouldResend).
 */

function loadLib() {
  // PB JSVM: __hooks absolute. Node: relative path next to this file.
  try {
    if (typeof __hooks !== "undefined" && __hooks) {
      return require(__hooks + "/reminders_lib.js")
    }
  } catch (err) {}
  return require("./reminders_lib.js")
}

function asId(v) {
  return loadLib().asId(v)
}

function parseUTC(iso) {
  return loadLib().parseUTC(iso)
}

function addDays(iso, days) {
  return loadLib().addDays(iso, days)
}

function buildRelativeTripPrompts(tripPlain) {
  return loadLib().buildRelativeTripPrompts(tripPlain)
}

function buildPassportTripPrompts(tripPlain, documents) {
  return loadLib().buildPassportTripPrompts(tripPlain, documents)
}

function noticeToTaskFields(notice) {
  return loadLib().noticeToTaskFields(notice)
}

function watchConcernKey(docId, offset) {
  return loadLib().watchConcernKey(docId, offset)
}

function todayUTC(d) {
  if (typeof d === "string") {
    if (!parseUTC(d)) throw new Error("todayUTC: today must be YYYY-MM-DD")
    return String(d).slice(0, 10)
  }
  if (d && typeof d.getUTCFullYear !== "function") {
    throw new Error("todayUTC: today must be a Date or YYYY-MM-DD")
  }
  var dt = d || new Date()
  var y = dt.getUTCFullYear()
  var m = String(dt.getUTCMonth() + 1)
  if (m.length < 2) m = "0" + m
  var day = String(dt.getUTCDate())
  if (day.length < 2) day = "0" + day
  return y + "-" + m + "-" + day
}

/** Stamp a document confirm day. Pass today so tests do not patch the clock. */
function stampLastConfirmedOn(doc, today) {
  var day = todayUTC(today)
  if (doc && typeof doc.set === "function") {
    doc.set("last_confirmed_on", day)
  }
  return day
}

function daysBetween(a, b) {
  var da = parseUTC(a)
  var db = parseUTC(b)
  if (!da || !db) return null
  return Math.round((db - da) / 86400000)
}

/**
 * Engine state is the single source of truth.
 * status is derived for legacy UI fields only (open | done | skipped).
 */
function statusFromState(state) {
  if (state === "confirmed") return "done"
  if (state === "dismissed") return "skipped"
  return "open"
}

var RESEND_AFTER_DAYS = 3

function shouldResend(task, today, resendAfterDays) {
  var state = task.state || (task.get && task.get("state"))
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
 * Confirm stamp gate: only concern keys that start with watch: update documents.
 * entry: never stamps. Trip passport prompts reuse watch: keys and must stamp.
 */
function shouldStampDocumentOnConfirm(concernKey) {
  return String(concernKey || "").indexOf("watch:") === 0
}

function asIdList(val) {
  if (!val) return []
  if (!Array.isArray(val)) {
    if (typeof val === "string") return val ? [val] : []
    if (val.id) return [String(val.id)]
    return []
  }
  var out = []
  for (var i = 0; i < val.length; i++) {
    var id = asId(val[i])
    if (id) out.push(id)
  }
  return out
}

module.exports = {
  asId: asId,
  asIdList: asIdList,
  todayUTC: todayUTC,
  stampLastConfirmedOn: stampLastConfirmedOn,
  parseUTC: parseUTC,
  addDays: addDays,
  daysBetween: daysBetween,
  statusFromState: statusFromState,
  shouldResend: shouldResend,
  shouldStampDocumentOnConfirm: shouldStampDocumentOnConfirm,
  RESEND_AFTER_DAYS: RESEND_AFTER_DAYS,
  buildRelativeTripPrompts: buildRelativeTripPrompts,
  buildPassportTripPrompts: buildPassportTripPrompts,
  noticeToTaskFields: noticeToTaskFields,
  watchConcernKey: watchConcernKey,
}
