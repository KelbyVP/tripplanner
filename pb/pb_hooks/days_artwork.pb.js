/// <reference path="../pb_data/types.d.ts" />
/**
 * After a days row is saved, enqueue a postcard if none is live
 * for country + port_name. After-success so the day has an id.
 * Requires libraries inside each callback: JSVM does not close
 * over file-level helpers.
 */

onRecordAfterCreateSuccess((e) => {
  var promptLib = require(`${__hooks}/artwork_prompt_lib.js`)
  var catalog = require(`${__hooks}/catalog.js`)
  var helper = require(`${__hooks}/days_artwork_lib.js`)
  try {
    helper.enqueueDayPostcard(e.app, e.record, null, promptLib, catalog)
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
    helper.enqueueDayPostcard(e.app, e.record, previous, promptLib, catalog)
  } catch (err) {
    console.log("days artwork: enqueue failed: " + err)
  }
  e.next()
}, "days")
