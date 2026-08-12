/// <reference path="../pb_data/types.d.ts" />
/**
 * Delivery cron: due tasks -> FCM (via dry_run in-hook or Node worker) -> notice_log.
 * Never puts document names or expiry dates in notification text.
 */

function asId(v) {
  if (!v) return ""
  if (typeof v === "string") return v
  if (v.id) return String(v.id)
  return ""
}

function todayUTC() {
  var d = new Date()
  var y = d.getUTCFullYear()
  var m = String(d.getUTCMonth() + 1)
  if (m.length < 2) m = "0" + m
  var day = String(d.getUTCDate())
  if (day.length < 2) day = "0" + day
  return y + "-" + m + "-" + day
}

function deliverDue($app) {
  var fcm = require(`${__hooks}/fcm_lib.js`)
  var today = todayUTC()
  var tasks = []
  try {
    tasks = $app.findRecordsByFilter(
      "tasks",
      "state = 'due' || state = 'sent'",
      "-fire_date",
      200,
      0
    )
  } catch (err) {
    console.log("deliver: list tasks failed: " + err)
    return
  }

  for (var i = 0; i < tasks.length; i++) {
    var task = tasks[i]
    var fire = task.get("fire_date") ? String(task.get("fire_date")).slice(0, 10) : ""
    if (fire && fire > today) continue
    var st = task.get("state")
    if (st === "confirmed" || st === "dismissed") continue

    var scopeId = asId(task.get("scope"))
    var ownerId = asId(task.get("created_by"))
    var tokens = []
    try {
      tokens = $app.findRecordsByFilter(
        "push_tokens",
        "enabled = true",
        "-created",
        50,
        0
      )
    } catch (err) {
      tokens = []
    }

    // Only tokens for users in this task scope (author or members later).
    var sentAny = false
    for (var t = 0; t < tokens.length; t++) {
      var tok = tokens[t]
      if (asId(tok.get("scope")) !== scopeId && asId(tok.get("user")) !== ownerId) {
        // Prefer matching user via traveler later; for now match scope.
        if (asId(tok.get("scope")) !== scopeId) continue
      }
      var result = fcm.sendNotice(
        tok.get("token"),
        "TripPlanner",
        "A document needs attention"
      )
      try {
        var logCol = $app.findCollectionByNameOrId("notice_log")
        var log = new Record(logCol)
        log.set("scope", scopeId)
        log.set("created_by", ownerId || asId(tok.get("created_by")))
        log.set("task", task.id)
        log.set("push_token", tok.id)
        log.set("outcome", result.outcome || "failed")
        log.set("detail", result.detail || "")
        log.set("attempted_on", today)
        $app.save(log)
      } catch (err) {
        console.log("deliver: notice_log save failed: " + err)
      }
      if (result.outcome === "sent" || result.outcome === "dry_run") sentAny = true
    }

    if (sentAny) {
      try {
        task.set("state", "sent")
        $app.save(task)
      } catch (err) {
        console.log("deliver: task state update failed: " + err)
      }
    }
  }
}

// Shortly after evaluation
cronAdd("reminder-deliver-daily", "30 6 * * *", () => {
  try {
    deliverDue($app)
  } catch (err) {
    console.log("deliver: cron failed: " + err)
  }
})

// Confirmation / dismissal: client sets state; re-arm watches via last_confirmed_on
onRecordUpdateRequest((e) => {
  if (e.collection.name !== "tasks") {
    e.next()
    return
  }
  var state = e.record.get("state")
  if (state === "confirmed") {
    var docId = asId(e.record.get("document"))
    if (docId) {
      try {
        var doc = e.app.findRecordById("documents", docId)
        var d = new Date()
        var y = d.getUTCFullYear()
        var m = String(d.getUTCMonth() + 1)
        if (m.length < 2) m = "0" + m
        var day = String(d.getUTCDate())
        if (day.length < 2) day = "0" + day
        doc.set("last_confirmed_on", y + "-" + m + "-" + day)
        e.app.save(doc)
      } catch (err) {
        console.log("reminders: confirm document stamp failed: " + err)
      }
    }
    e.record.set("status", "done")
  }
  if (state === "dismissed") {
    e.record.set("status", "skipped")
  }
  e.next()
}, "tasks")
