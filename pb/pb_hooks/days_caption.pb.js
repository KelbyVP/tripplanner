/// <reference path="../pb_data/types.d.ts" />
/**
 * After a days row is saved, coalesce a hero caption request.
 */

onRecordAfterCreateSuccess((e) => {
  var helper = require(`${__hooks}/days_caption_lib.js`)
  try {
    helper.enqueueHeroCaption(e.app, e.record)
  } catch (err) {
    console.log("days caption: enqueue failed: " + err)
  }
  e.next()
}, "days")

onRecordAfterUpdateSuccess((e) => {
  var helper = require(`${__hooks}/days_caption_lib.js`)
  try {
    helper.enqueueHeroCaption(e.app, e.record)
  } catch (err) {
    console.log("days caption: enqueue failed: " + err)
  }
  e.next()
}, "days")
