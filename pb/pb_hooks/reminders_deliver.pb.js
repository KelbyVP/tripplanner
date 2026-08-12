/// <reference path="../pb_data/types.d.ts" />
/**
 * Tasks: derive status from state; stamp document on confirm.
 * Push delivery is tools/deliver-notices.mjs (Node + FCM), not this hook.
 *
 * State is the engine of record. status is derived here only.
 */

onRecordCreateRequest((e) => {
  if (e.collection.name !== "tasks") {
    e.next()
    return
  }
  try {
    var u = require(`${__hooks}/reminders_util.js`)
    var state = e.record.get("state")
    if (state) {
      e.record.set("status", u.statusFromState(state))
    }
  } catch (err) {
    console.log("reminders: status derive on create failed: " + err)
  }
  e.next()
})

onRecordUpdateRequest((e) => {
  if (e.collection.name !== "tasks") {
    e.next()
    return
  }
  try {
    var u = require(`${__hooks}/reminders_util.js`)
    var state = e.record.get("state")

    if (state === "confirmed") {
      // Stamp only standing/trip passport watches (watch: keys). entry: never stamps.
      var concernKey = e.record.get("concern_key")
      var docId = u.asId(e.record.get("document"))
      if (docId && u.shouldStampDocumentOnConfirm(concernKey)) {
        try {
          var doc = e.app.findRecordById("documents", docId)
          doc.set("last_confirmed_on", u.todayUTC())
          e.app.save(doc)
        } catch (err) {
          console.log("reminders: confirm document stamp failed: " + err)
        }
      }
    }

    if (state) {
      e.record.set("status", u.statusFromState(state))
    }
  } catch (err) {
    console.log("reminders: status derive on update failed: " + err)
  }
  e.next()
})
