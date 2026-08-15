/// <reference path="../pb_data/types.d.ts" />
/**
 * After a days row is saved, enqueue a postcard if none is live
 * for country + port_name. After-success so the day has an id.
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
  var helper = require(`${__hooks}/days_artwork_lib.js`)
  try {
    var out = helper.enqueueDayPostcard(e.app, e.record, null, promptLib, catalog)
    if (out && out.ok === false) {
      console.log("days artwork: enqueue failed: " + out.error)
    }
  } catch (err) {
    console.log("days artwork: enqueue failed: " + err)
  }
  e.next()
}, "days")

onRecordAfterUpdateSuccess((e) => {
  var promptLib = require(`${__hooks}/artwork_prompt_lib.js`)
  var catalog = require(`${__hooks}/catalog.js`)
  var helper = require(`${__hooks}/days_artwork_lib.js`)
  var previous = null
  try {
    previous = e.record.original()
  } catch (err) {
    previous = null
  }
  try {
    var out = helper.enqueueDayPostcard(e.app, e.record, previous, promptLib, catalog)
    if (out && out.ok === false) {
      console.log("days artwork: enqueue failed: " + out.error)
    }
  } catch (err) {
    console.log("days artwork: enqueue failed: " + err)
  }
  e.next()
}, "days")
