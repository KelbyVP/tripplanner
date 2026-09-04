/// <reference path="../pb_data/types.d.ts" />
/**
 * The one wired half of the derivation pipeline (invariant I3). The engine
 * discovers the subject type from the written record, the way denorm.pb.js
 * discovers a scope field, so there is no per-subject hook file. After-success,
 * so the subject already has an id.
 *
 * Registration only: the body is pipeline/enqueue.js `runFromHook`, held once
 * rather than three times, and measured by the coverage gate rather than
 * hidden in the JSVM (TDD step 2.3, gap C9).
 *
 * A deleted row derives nothing of its own; it still dirties whatever named it
 * as a signal (Brief 09 K27: an occasion delete refreshes its day's caption).
 *
 * Everything is required inside the callback: the JSVM re-evaluates a handler
 * body in a fresh VM.
 */

onRecordAfterCreateSuccess((e) => {
  require(`${__hooks}/pipeline/enqueue.js`).runFromHook(e.app, e.record, "create", console.log)
  e.next()
})

onRecordAfterUpdateSuccess((e) => {
  require(`${__hooks}/pipeline/enqueue.js`).runFromHook(e.app, e.record, "update", console.log)
  e.next()
})

onRecordAfterDeleteSuccess((e) => {
  require(`${__hooks}/pipeline/enqueue.js`).runFromHook(e.app, e.record, "delete", console.log)
  e.next()
})
