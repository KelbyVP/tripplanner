/// <reference path="../pb_data/types.d.ts" />
/**
 * The one wired half of the derivation pipeline (invariant I3). The engine
 * discovers the subject type from the written record, the way denorm.pb.js
 * discovers a scope field, so there is no per-subject hook file. After-success,
 * so the subject already has an id. Everything is required inside the callback:
 * the JSVM re-evaluates a handler body in a fresh VM. The engine reports a
 * failure as { ok: false, error }, never as a raise, so it is handed a log
 * function rather than swallowing it (gap C5).
 */

onRecordAfterCreateSuccess((e) => {
  var engine = require(`${__hooks}/pipeline/enqueue.js`)
  try {
    engine.runAll(e.app, e.record, null, function (line) {
      console.log(line)
    }, "create")
  } catch (err) {
    console.log("pipeline: enqueue failed: " + err)
  }
  e.next()
})

onRecordAfterUpdateSuccess((e) => {
  var engine = require(`${__hooks}/pipeline/enqueue.js`)
  var previous = null
  try {
    previous = e.record.original()
  } catch (err) {
    previous = null
  }
  try {
    engine.runAll(e.app, e.record, previous, function (line) {
      console.log(line)
    }, "update")
  } catch (err) {
    console.log("pipeline: enqueue failed: " + err)
  }
  e.next()
})

// A deleted row derives nothing of its own; it still dirties whatever named it
// as a signal (Brief 09 K27: an occasion delete refreshes its day's caption).
onRecordAfterDeleteSuccess((e) => {
  var engine = require(`${__hooks}/pipeline/enqueue.js`)
  try {
    engine.runAll(e.app, e.record, null, function (line) {
      console.log(line)
    }, "delete")
  } catch (err) {
    console.log("pipeline: enqueue failed: " + err)
  }
  e.next()
})
