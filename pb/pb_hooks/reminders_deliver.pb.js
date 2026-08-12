/// <reference path="../pb_data/types.d.ts" />
/**
 * Task confirmation / dismissal (API path).
 * Push delivery is tools/deliver-notices.mjs (Node + FCM), not this hook.
 *
 * State is the engine of record. status is derived.
 */

onRecordUpdateRequest((e) => {
  if (e.collection.name !== "tasks") {
    e.next()
    return
  }
  // require inside callback (JSVM does not close over outer helpers)
  var u = require(`${__hooks}/reminders_util.js`)
  var state = e.record.get("state")

  if (state === "confirmed") {
    // Stamp document confirmation first when possible; log if it fails.
    var docId = u.asId(e.record.get("document"))
    if (docId) {
      try {
        var doc = e.app.findRecordById("documents", docId)
        doc.set("last_confirmed_on", u.todayUTC())
        e.app.save(doc)
      } catch (err) {
        console.log("reminders: confirm document stamp failed: " + err)
        // Still allow task confirm; evaluator respects last_confirmed_on when set.
      }
    }
    e.record.set("status", u.statusFromState("confirmed"))
  } else if (state === "dismissed") {
    e.record.set("status", u.statusFromState("dismissed"))
  } else if (state) {
    e.record.set("status", u.statusFromState(state))
  }

  e.next()
}, "tasks")
