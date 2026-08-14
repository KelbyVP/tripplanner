/// <reference path="../pb_data/types.d.ts" />
/**
 * After an occasion is saved or deleted, dirty the parent day's hero caption.
 * Requires libraries inside each callback: JSVM does not close over
 * file-level helpers.
 */

onRecordAfterCreateSuccess((e) => {
  var helper = require(`${__hooks}/days_caption_lib.js`)
  try {
    var day = helper.loadParentDayFromOccasion(e.app, e.record)
    if (day) helper.enqueueHeroCaption(e.app, day)
  } catch (err) {
    console.log("occasions caption: enqueue failed: " + err)
  }
  e.next()
}, "occasions")

onRecordAfterUpdateSuccess((e) => {
  var helper = require(`${__hooks}/days_caption_lib.js`)
  try {
    var day = helper.loadParentDayFromOccasion(e.app, e.record)
    if (day) helper.enqueueHeroCaption(e.app, day)
  } catch (err) {
    console.log("occasions caption: enqueue failed: " + err)
  }
  e.next()
}, "occasions")

onRecordAfterDeleteSuccess((e) => {
  var helper = require(`${__hooks}/days_caption_lib.js`)
  try {
    var day = helper.loadParentDayFromOccasion(e.app, e.record)
    if (day) helper.enqueueHeroCaption(e.app, day)
  } catch (err) {
    console.log("occasions caption: enqueue failed: " + err)
  }
  e.next()
}, "occasions")
