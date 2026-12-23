/// <reference path="../pb_data/types.d.ts" />
/**
 * The wired half of the scope kernel (access-control-contract.md 6,
 * tdd-01-architecture 6.1).
 *
 * Registration only. Every body lives in dispatch/kernel.js, because a
 * `.pb.js` runs in the JSVM and is invisible to the coverage gate - the whole
 * access kernel used to sit here, measured by nothing (TDD step 2.3, gap C9).
 * Read that file for what each level owns and why the two levels are disjoint.
 *
 * The engine applies to any collection that has a `scope` field, discovered at
 * write time and never listed.
 *
 * C1 / C24: enforcement used to sit entirely on the *Request hooks, which fire
 * only for HTTP. A hook-side app.save() (pipeline/enqueue.js,
 * reminders_eval_io.js) or app.delete() walked past scope stamping, scope
 * immutability, the created_by restore and every AFTER_WRITE check. It is on
 * the MODEL hooks now, which fire for both paths. A delete is a write, so it
 * gets one too.
 *
 * Every callback requires the module ITSELF: PocketBase runs each handler in a
 * fresh runtime, so a binding declared at file scope here is simply not
 * defined when the handler executes, and every write in the instance 400s.
 */

onBootstrap((e) => {
  e.next()
  require(`${__hooks}/dispatch/kernel.js`).onBoot(e.app)
})

onRecordCreate((e) => {
  require(`${__hooks}/dispatch/kernel.js`).onCreate(e)
  e.next()
})

onRecordUpdate((e) => {
  require(`${__hooks}/dispatch/kernel.js`).onUpdate(e)
  e.next()
})

onRecordDelete((e) => {
  require(`${__hooks}/dispatch/kernel.js`).onDelete(e)
  e.next()
})

onRecordCreateRequest((e) => {
  require(`${__hooks}/dispatch/kernel.js`).onCreateRequest(e)
  e.next()
})

onRecordUpdateRequest((e) => {
  require(`${__hooks}/dispatch/kernel.js`).onUpdateRequest(e)
  e.next()
})

onRecordDeleteRequest((e) => {
  require(`${__hooks}/dispatch/kernel.js`).onDeleteRequest(e)
  e.next()
})

onRecordsListRequest((e) => {
  require(`${__hooks}/dispatch/kernel.js`).onReadRequest(e)
  e.next()
})

onRecordViewRequest((e) => {
  require(`${__hooks}/dispatch/kernel.js`).onReadRequest(e)
  e.next()
})

onFileDownloadRequest((e) => {
  require(`${__hooks}/dispatch/kernel.js`).onReadRequest(e)
  e.next()
})

onFileTokenRequest((e) => {
  require(`${__hooks}/dispatch/kernel.js`).onReadRequest(e)
  e.next()
})

onRecordAuthRefreshRequest((e) => {
  require(`${__hooks}/dispatch/kernel.js`).onReadRequest(e)
  e.next()
}, "users")

onRealtimeSubscribeRequest((e) => {
  require(`${__hooks}/dispatch/kernel.js`).onReadRequest(e)
  e.next()
})
