/// <reference path="../pb_data/types.d.ts" />
/**
 * Shared helpers for reminder hooks and Node workers.
 * Date math comes from reminders_lib (lazy require — single pure source).
 * This module owns clock (todayUTC) and delivery policy (shouldResend).
 */

function loadHook(file) {
  // PB JSVM: __hooks absolute. Node: relative path next to this file.
  try {
    if (typeof __hooks !== "undefined" && __hooks) {
      return require(__hooks + "/" + file)
    }
  } catch (err) {}
  return require("./" + file)
}

function loadLib() {
  return loadHook("reminders_lib.js")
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
    var s = d.slice(0, 10)
    if (!parseUTC(s)) throw new Error("todayUTC: today must be YYYY-MM-DD")
    return s
  }
  var dt = d || new Date()
  var y = dt.getUTCFullYear()
  var m = String(dt.getUTCMonth() + 1)
  if (m.length < 2) m = "0" + m
  var day = String(dt.getUTCDate())
  if (day.length < 2) day = "0" + day
  return y + "-" + m + "-" + day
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
  // TDD step 2b.1 (gap S25). This was an if-chain spelling `done` and `skipped`
  // beside a `tasks.status` column that spelled the same three values, with
  // nothing comparing them. The map is pack data now; an unknown state is still
  // `open`, which is the legacy field's own default.
  var map = loadHook("vocabulary_pack.js").task_state_status
  return map[state] || "open"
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
 * Confirm stamp gate: only a namespace that declares it updates documents.
 * Trip passport prompts reuse watch: keys deliberately, and so they stamp.
 *
 * TDD step 2b.5 (gap S34): this was `indexOf("watch:") === 0`, a policy keyed
 * on a prefix in code, with the set of namespaces named nowhere.
 */
function shouldStampDocumentOnConfirm(concernKey) {
  return loadHook("task_policy_lib.js").stampsDocumentOnConfirm(concernKey)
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

/**
 * Derive `status` from `state` on a task write, and reject the write when the
 * derivation raises.
 *
 * Moved out of reminders_deliver.pb.js by TDD step 2.3 (gap C9). State is the
 * engine of record; status is derived here only, and always - including when
 * state is missing. A swallowed raise here would leave a task whose two
 * columns disagree, which is the shape gap C2 was.
 */
function deriveTaskStatus(record, when) {
  try {
    record.set("status", statusFromState(record.get("state")))
  } catch (err) {
    console.log("reminders: status derive on " + when + " failed: " + err)
    throw err
  }
}

/**
 * On confirm, stamp the watched document's `last_confirmed_on`.
 *
 * Only standing/trip passport watches (`watch:` keys) stamp; `entry:` never
 * does. A failure to stamp is logged and swallowed on purpose: the confirm
 * itself is the user's action and must not 400 because a related document row
 * has moved.
 */
function stampDocumentOnConfirm(app, record, today) {
  try {
    if (record.get("state") !== "confirmed") return
    var docId = asId(record.get("document"))
    if (!docId || !shouldStampDocumentOnConfirm(record.get("concern_key"))) return
    try {
      var doc = app.findRecordById("documents", docId)
      doc.set("last_confirmed_on", todayUTC(today))
      app.save(doc)
    } catch (err) {
      console.log("reminders: confirm document stamp failed: " + err)
    }
  } catch (err) {
    console.log("reminders: confirm stamp on update failed: " + err)
  }
}

module.exports = {
  deriveTaskStatus: deriveTaskStatus,
  stampDocumentOnConfirm: stampDocumentOnConfirm,
  asId: asId,
  asIdList: asIdList,
  todayUTC: todayUTC,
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
