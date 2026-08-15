/// <reference path="../pb_data/types.d.ts" />
/**
 * After a days row is saved, coalesce a hero caption request.
 *
 * The helper reports a failure as { ok: false, error }, not as a raise, so the
 * callback must read the result. Discarding it hid every returned failure
 * (gap C5).
 */

onRecordAfterCreateSuccess((e) => {
  var helper = require(`${__hooks}/days_caption_lib.js`)
  try {
    var out = helper.enqueueHeroCaption(e.app, e.record)
    if (out && out.ok === false) {
      console.log("days caption: enqueue failed: " + out.error)
    }
  } catch (err) {
    console.log("days caption: enqueue failed: " + err)
  }
  e.next()
}, "days")

onRecordAfterUpdateSuccess((e) => {
  var helper = require(`${__hooks}/days_caption_lib.js`)
  try {
    var out = helper.enqueueHeroCaption(e.app, e.record)
    if (out && out.ok === false) {
      console.log("days caption: enqueue failed: " + out.error)
    }
  } catch (err) {
    console.log("days caption: enqueue failed: " + err)
  }
  e.next()
}, "days")
