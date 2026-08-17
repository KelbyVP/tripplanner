/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure last-run observer for the daily evaluation cron (C33).
 * A cron has no request to reject, so deliver-notices reads this record.
 */

var reminders = require("./reminders_lib.js")

var EVAL_LAST_RUN_PREFIX = "eval_last_run:"
var EVAL_LAST_RUN_MAX_AGE_DAYS = 1
var EVAL_LAST_RUN_CONCERN = "system:eval:last_run"

function buildLastRunRecord(input) {
  var src = input || {}
  var outcome = src.outcome === "ok" ? "ok" : "failed"
  var attempted = src.attempted_on ? String(src.attempted_on).slice(0, 10) : ""
  return {
    outcome: outcome,
    attempted_on: attempted,
    detail: src.detail != null ? String(src.detail) : "",
  }
}

function noticeLogFields(record) {
  var rec = buildLastRunRecord(record)
  var detail = EVAL_LAST_RUN_PREFIX + rec.outcome
  if (rec.outcome === "failed" && rec.detail) {
    detail += ":" + rec.detail
  }
  return {
    outcome: rec.outcome === "ok" ? "sent" : "failed",
    detail: detail,
    attempted_on: rec.attempted_on,
  }
}

function lastRunFromNotice(row) {
  if (!row) return null
  var detail = String(row.detail || "")
  if (detail.indexOf(EVAL_LAST_RUN_PREFIX) !== 0) return null
  var rest = detail.slice(EVAL_LAST_RUN_PREFIX.length)
  var outcome = "failed"
  var message = rest
  if (rest === "ok" || rest.indexOf("ok:") === 0) {
    outcome = "ok"
    message = rest === "ok" ? "" : rest.slice(3)
  } else if (rest.indexOf("failed:") === 0) {
    message = rest.slice("failed:".length)
  } else if (rest === "failed") {
    message = ""
  }
  if (String(row.outcome || "") === "failed") outcome = "failed"
  var attempted = row.attempted_on ? String(row.attempted_on).slice(0, 10) : ""
  return {
    outcome: outcome,
    attempted_on: attempted,
    detail: message,
  }
}

function judgeLastRun(record, today) {
  if (!record) {
    return { ok: false, reason: "eval last-run missing" }
  }
  var attempted = String(record.attempted_on || "").slice(0, 10)
  if (!reminders.parseUTC(attempted)) {
    return { ok: false, reason: "eval last-run missing" }
  }
  if (record.outcome !== "ok") {
    return { ok: false, reason: "eval last-run failed" }
  }
  var cutoff = reminders.addDays(String(today).slice(0, 10), -EVAL_LAST_RUN_MAX_AGE_DAYS)
  if (!cutoff || attempted < cutoff) {
    return { ok: false, reason: "eval last-run stale" }
  }
  return { ok: true }
}

module.exports = {
  EVAL_LAST_RUN_PREFIX: EVAL_LAST_RUN_PREFIX,
  EVAL_LAST_RUN_MAX_AGE_DAYS: EVAL_LAST_RUN_MAX_AGE_DAYS,
  EVAL_LAST_RUN_CONCERN: EVAL_LAST_RUN_CONCERN,
  buildLastRunRecord: buildLastRunRecord,
  noticeLogFields: noticeLogFields,
  lastRunFromNotice: lastRunFromNotice,
  judgeLastRun: judgeLastRun,
}
