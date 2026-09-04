/// <reference path="../pb_data/types.d.ts" />
/**
 * Tasks: derive status from state; stamp document on confirm.
 * Push delivery is host/tools/deliver-notices.mjs (Node + FCM), not this hook.
 *
 * Registration only; the bodies are in reminders_util.js (TDD step 2.3, gap
 * C9). State is the engine of record. status is derived there only.
 *
 * The derivation sits on the model-level onRecordCreate and onRecordUpdate
 * hooks, not on the *Request hooks. The reminder engine writes tasks with
 * app.save() (reminders_eval_lib.js), and app.save() skips request hooks. A
 * request-only derivation left every engine-written task with a null or stale
 * status (gap C2). Model hooks fire for the request and for the engine, so one
 * copy of the rule covers both.
 *
 * The model hooks filter by the "tasks" tag, not by e.collection.name.
 * core.RecordEvent carries app, context, record, and type only; it has no
 * collection field. Reading e.collection.name raised inside the handler, and
 * PocketBase reported that raise as "Failed to create record" on whatever
 * collection was being written - users included.
 *
 * Each callback requires its library itself: JSVM does not close over
 * file-level helpers.
 */

onRecordCreate((e) => {
  require(`${__hooks}/reminders_util.js`).deriveTaskStatus(e.record, "create")
  e.next()
}, "tasks")

onRecordUpdate((e) => {
  require(`${__hooks}/reminders_util.js`).deriveTaskStatus(e.record, "update")
  e.next()
}, "tasks")

onRecordUpdateRequest((e) => {
  if (e.collection.name === "tasks") {
    require(`${__hooks}/reminders_util.js`).stampDocumentOnConfirm(
      e.app,
      e.record,
      e.today
    )
  }
  e.next()
})
