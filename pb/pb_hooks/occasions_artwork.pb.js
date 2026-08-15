/// <reference path="../pb_data/types.d.ts" />
/**
 * After an occasions row is saved, enqueue a postcard unique to that
 * event. After-success so the occasion has an id.
 * Requires libraries inside each callback: JSVM does not close
 * over file-level helpers.
 *
 * The helper reports a failure as { ok: false, error }, not as a raise, so the
 * callback must read the result. Discarding it hid every returned failure
 * (gap C5).
 */

onRecordAfterCreateSuccess((e) => {
  var promptLib = require(`${__hooks}/artwork_prompt_lib.js`)
  var catalog = require(`${__hooks}/catalog.js`)
  var helper = require(`${__hooks}/occasions_artwork_lib.js`)
  try {
    var out = helper.enqueueOccasionPostcard(e.app, e.record, null, promptLib, catalog)
    if (out && out.ok === false) {
      console.log("occasions artwork: enqueue failed: " + out.error)
    }
  } catch (err) {
    console.log("occasions artwork: enqueue failed: " + err)
  }
  e.next()
}, "occasions")

onRecordAfterUpdateSuccess((e) => {
  var promptLib = require(`${__hooks}/artwork_prompt_lib.js`)
  var catalog = require(`${__hooks}/catalog.js`)
  var helper = require(`${__hooks}/occasions_artwork_lib.js`)
  var previous = null
  try {
    previous = e.record.original()
  } catch (err) {
    previous = null
  }
  try {
    var out = helper.enqueueOccasionPostcard(
      e.app,
      e.record,
      previous,
      promptLib,
      catalog
    )
    if (out && out.ok === false) {
      console.log("occasions artwork: enqueue failed: " + out.error)
    }
  } catch (err) {
    console.log("occasions artwork: enqueue failed: " + err)
  }
  e.next()
}, "occasions")
