/// <reference path="../pb_data/types.d.ts" />
/**
 * After a subject row is saved, enqueue from ARTWORK_OF and CAPTION_OF.
 * Requires the library inside each callback: JSVM does not close over
 * file-level helpers.
 */

onRecordAfterCreateSuccess((e) => {
  var enqueue = require(`${__hooks}/pipeline/enqueue.js`)
  enqueue.runHook(e, "create")
  e.next()
})

onRecordAfterUpdateSuccess((e) => {
  var enqueue = require(`${__hooks}/pipeline/enqueue.js`)
  enqueue.runHook(e, "update")
  e.next()
})

onRecordAfterDeleteSuccess((e) => {
  var enqueue = require(`${__hooks}/pipeline/enqueue.js`)
  enqueue.runHook(e, "delete")
  e.next()
})
