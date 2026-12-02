/**
 * Pure delivery plan. No PocketBase, no process.exit.
 *
 * shouldResend and RESEND_AFTER_DAYS live here. reminders_util re-exports
 * them so the hooks keep one name.
 */
var dateLib = require("./shared/date_lib.js")
var ids = require("./shared/ids_lib.js")

var RESEND_AFTER_DAYS = 3

function daysBetween(a, b) {
  var da = dateLib.parseUTC(a)
  var db = dateLib.parseUTC(b)
  if (!da || !db) return null
  return Math.round((db - da) / 86400000)
}

function shouldResend(task, today, resendAfterDays) {
  var row = task || {}
  var state = row.state || (row.get && row.get("state"))
  if (state === "confirmed" || state === "dismissed") return false
  if (state === "due" || state === "open" || !state) return true
  if (state !== "sent") return true
  var last = row.last_sent_at || (row.get && row.get("last_sent_at"))
  if (!last) return true
  var lastDay = String(last).slice(0, 10)
  var n = typeof resendAfterDays === "number" ? resendAfterDays : RESEND_AFTER_DAYS
  var gap = daysBetween(lastDay, today)
  if (gap === null) return true
  return gap >= n
}

function recipientIds(task, membersByScope, travelersById) {
  var scopeId = ids.asId(task.scope)
  var members = (membersByScope && membersByScope[scopeId]) || []
  var users = {}
  for (var i = 0; i < members.length; i++) {
    if (members[i]) users[members[i]] = true
  }
  var travId = ids.asId(task.traveler)
  var travUser = travId && travelersById ? travelersById[travId] : ""
  if (travUser) users[travUser] = true
  var author = ids.asId(task.created_by)
  if (author) users[author] = true
  return Object.keys(users)
}

function tokensFor(userIds, tokens) {
  var want = {}
  for (var i = 0; i < userIds.length; i++) want[userIds[i]] = true
  var out = []
  var list = tokens || []
  for (var t = 0; t < list.length; t++) {
    var uid = ids.asId(list[t].user)
    if (want[uid]) out.push(list[t])
  }
  return out
}

/**
 * Decide skip vs deliver for every task. membersByScope maps a scope id to
 * member user ids. travelersById maps a traveler id to its user id. tokens
 * is the one enabled-token read for the whole run.
 */
function planDeliveries(input) {
  var src = input || {}
  var tasks = src.tasks || []
  var today = src.today
  var actions = []
  for (var i = 0; i < tasks.length; i++) {
    var task = tasks[i]
    var fire = task.fire_date ? String(task.fire_date).slice(0, 10) : ""
    if (fire && fire > today) {
      actions.push({ kind: "skip", task: task, reason: "future" })
      continue
    }
    if (!shouldResend(task, today, src.resendAfterDays)) {
      actions.push({ kind: "skip", task: task, reason: "backoff" })
      continue
    }
    var recipients = recipientIds(task, src.membersByScope, src.travelersById)
    actions.push({
      kind: "deliver",
      task: task,
      recipients: recipients,
      tokens: tokensFor(recipients, src.tokens),
    })
  }
  return { today: today, actions: actions }
}

module.exports = {
  RESEND_AFTER_DAYS: RESEND_AFTER_DAYS,
  shouldResend: shouldResend,
  planDeliveries: planDeliveries,
}
