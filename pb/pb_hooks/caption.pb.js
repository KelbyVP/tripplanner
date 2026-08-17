/// <reference path="../pb_data/types.d.ts" />
/**
 * Thin caption lifecycle hook (Brief 09).
 * Loads the library inside each callback. No file-level helpers:
 * the JSVM does not reliably close over them.
 */

onRecordCreateRequest((e) => {
  var lifecycle = require(`${__hooks}/pipeline/lifecycle.js`)
  lifecycle.runHook(e, "create", "captions")
  e.next()
})

onRecordUpdateRequest((e) => {
  var lifecycle = require(`${__hooks}/pipeline/lifecycle.js`)
  lifecycle.runHook(e, "update", "captions")
  e.next()
})
