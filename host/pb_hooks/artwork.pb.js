/// <reference path="../pb_data/types.d.ts" />
/**
 * The wired half of the artwork lifecycle (Brief 08).
 *
 * Registration only. Both bodies live in artwork_lifecycle_lib.js because a
 * `.pb.js` runs in the JSVM and is invisible to the coverage gate (TDD step
 * 2.3, gap C9): 172 executable lines of lifecycle rules used to sit here,
 * measured by nothing. `host/tests/schema/hook_entry_shape.test.js` caps this
 * file at 40 executable lines so the body cannot creep back.
 *
 * The library is required INSIDE each callback. The JSVM re-evaluates a handler
 * in a fresh runtime and does not close over file-level bindings.
 */

onRecordCreateRequest((e) => {
  if (e.collection && e.collection.name === "artworks") {
    require(`${__hooks}/assets/artwork_lifecycle_lib.js`).stampCreate(e)
  }
  e.next()
})

onRecordUpdateRequest((e) => {
  if (e.collection && e.collection.name === "artworks") {
    require(`${__hooks}/assets/artwork_lifecycle_lib.js`).assertUpdate(e)
  }
  e.next()
})
