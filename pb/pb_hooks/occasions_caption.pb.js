/// <reference path="../pb_data/types.d.ts" />
/**
 * After an occasion is saved or deleted, dirty the parent day's hero caption.
 * Requires libraries inside each callback: JSVM does not close over
 * file-level helpers.
 *
 * The helper reports a failure as { ok: false, error }, not as a raise, so each
 * callback must read the result. Discarding it hid every returned failure
 * (gap C5).
 */

onRecordAfterCreateSuccess((e) => {
  var helper = require(`${__hooks}/days_caption_lib.js`)
  try {
    var day = helper.loadParentDayFromOccasion(e.app, e.record)
    if (day) {
      var out = helper.enqueueHeroCaption(e.app, day)
      if (out && out.ok === false) {
        console.log("occasions caption: enqueue failed: " + out.error)
      }
    }
  } catch (err) {
    console.log("occasions caption: enqueue failed: " + err)
  }
  e.next()
}, "occasions")

onRecordAfterUpdateSuccess((e) => {
  var helper = require(`${__hooks}/days_caption_lib.js`)
  try {
    var day = helper.loadParentDayFromOccasion(e.app, e.record)
    if (day) {
      var out = helper.enqueueHeroCaption(e.app, day)
      if (out && out.ok === false) {
        console.log("occasions caption: enqueue failed: " + out.error)
      }
    }
  } catch (err) {
    console.log("occasions caption: enqueue failed: " + err)
  }
  e.next()
}, "occasions")

onRecordAfterDeleteSuccess((e) => {
  var helper = require(`${__hooks}/days_caption_lib.js`)
  try {
    var day = helper.loadParentDayFromOccasion(e.app, e.record)
    if (day) {
      var out = helper.enqueueHeroCaption(e.app, day)
      if (out && out.ok === false) {
        console.log("occasions caption: enqueue failed: " + out.error)
      }
    }
  } catch (err) {
    console.log("occasions caption: enqueue failed: " + err)
  }
  e.next()
}, "occasions")
