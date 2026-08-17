/// <reference path="../pb_data/types.d.ts" />
/**
 * Thin artwork lifecycle hook (Brief 08).
 * Loads the library inside each callback. No file-level helpers:
 * the JSVM does not reliably close over them.
 */

onRecordCreateRequest((e) => {
  var lifecycle = require(`${__hooks}/pipeline/lifecycle.js`)
  lifecycle.runHook(e, "create", "artworks")
  e.next()
})

onRecordUpdateRequest((e) => {
  var lifecycle = require(`${__hooks}/pipeline/lifecycle.js`)
  lifecycle.runHook(e, "update", "artworks")
  e.next()
})
