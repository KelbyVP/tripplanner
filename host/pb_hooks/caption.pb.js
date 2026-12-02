/// <reference path="../pb_data/types.d.ts" />
/**
 * The wired half of the caption lifecycle (Brief 09).
 *
 * Registration only. Both bodies live in caption_lifecycle_lib.js because a
 * `.pb.js` runs in the JSVM and is invisible to the coverage gate (TDD step
 * 2.3, gap C9). `host/tests/schema/hook_entry_shape.test.js` caps this file at
 * 40 executable lines.
 *
 * The library is required INSIDE each callback. The JSVM re-evaluates a handler
 * in a fresh runtime and does not close over file-level bindings.
 */

onRecordCreateRequest((e) => {
  if (e.collection && e.collection.name === "captions") {
    require(`${__hooks}/assets/caption_lifecycle_lib.js`).stampCreate(e)
  }
  e.next()
})

onRecordUpdateRequest((e) => {
  if (e.collection && e.collection.name === "captions") {
    require(`${__hooks}/assets/caption_lifecycle_lib.js`).assertUpdate(e)
  }
  e.next()
})
