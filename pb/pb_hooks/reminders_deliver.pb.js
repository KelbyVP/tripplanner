/// <reference path="../pb_data/types.d.ts" />
/**
 * Tasks: derive status from state; stamp document on confirm.
 * Push delivery is tools/deliver-notices.mjs (Node + FCM), not this hook.
 *
 * State is the engine of record. status is derived here only.
 *
 * The derivation sits on the model-level onRecordCreate and onRecordUpdate
 * hooks, not on the *Request hooks. The reminder engine writes tasks with
 * app.save() (reminders_eval_lib.js), and app.save() skips request hooks. A
 * request-only derivation left every engine-written task with a null or stale
 * status (gap C2). Model hooks fire for the request and for the engine, so one
 * copy of the rule covers both.
 *
 * Each callback requires its library itself: JSVM does not close over
 * file-level helpers.
 *
 * The model hooks filter by the "tasks" tag, not by e.collection.name.
 * core.RecordEvent carries app, context, record, and type only; it has no
 * collection field. Reading e.collection.name raised inside the handler, and
 * PocketBase reported that raise as "Failed to create record" on whatever
 * collection was being written - users included.
 *
 * A raise from derivation must reject the write. Swallowing it left a stale
 * status in place (gap C22). A missing state still derives, so status cannot
 * stay stale.
 */

onRecordCreate((e) => {
  try {
    var u = require(`${__hooks}/reminders_util.js`)
    e.record.set("status", u.statusFromState(e.record.get("state")))
  } catch (err) {
    console.log("reminders: status derive on create failed: " + err)
    throw err
  }
  e.next()
}, "tasks")

onRecordUpdate((e) => {
  try {
    var u = require(`${__hooks}/reminders_util.js`)
    e.record.set("status", u.statusFromState(e.record.get("state")))
  } catch (err) {
    console.log("reminders: status derive on update failed: " + err)
    throw err
  }
  e.next()
}, "tasks")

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
  } catch (err) {
    console.log("reminders: confirm stamp on update failed: " + err)
  }
  e.next()
})
