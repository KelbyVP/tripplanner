/// <reference path="../../pb_data/types.d.ts" />
/**
 * The write kernel's bodies (tdd-01-architecture 6.1, gaps C1/C24/C9).
 *
 * `denorm.pb.js` is the wired half - six registrations and nothing else. This
 * file is what those registrations call. The split is TDD step 2.3: a `.pb.js`
 * runs in PocketBase's JSVM, where `--experimental-test-coverage` cannot reach
 * it, so 81 executable lines of the access kernel were reported by nothing.
 * Moved here they are measured like every other module.
 *
 * Nothing here decides WHAT a check does. Plane 1 (membership, stamping,
 * immutability, delete admission) is scope_lib.js; Plane 2 (the AFTER_WRITE
 * table) is dispatch/after_write.js; the body guards are
 * dispatch/request_body.js. This file only says which of them runs on which
 * event, and that division is the point of the file.
 *
 * THE TWO LEVELS ARE DISJOINT. A model hook fires for every write path
 * (app.save, app.delete and HTTP alike) and owns scope derivation, author
 * admission, immutability, delete admission and AFTER_WRITE. A request hook
 * fires for HTTP only and owns what needs a requester: the created_by stamp
 * and the caller-membership check. Nothing runs on both - a check on both
 * would fire twice for an HTTP write and once for an app.save(), which is two
 * behaviours, not one.
 *
 * Requires are relative so this module loads from a plain unit test as well as
 * from the JSVM.
 */

var scope = require("../scope_lib.js")
var afterWrite = require("./after_write.js")
var requestBody = require("./request_body.js")

/** Boot-time catalog validation. A typo fails on startup, not on first write. */
function onBoot(app) {
  afterWrite.validateAfterWriteCatalog(app)
  requestBody.validateRequestBodyCatalog()
}

/**
 * Model hook, create: derive and require scope, admit the named author, then
 * run this collection's AFTER_WRITE check.
 */
function onCreate(e) {
  var name = scope.kernelCollection(e.record)
  if (!name) return
  var scopeId = scope.applyCreateScope(e.app, name, e.record)
  scope.assertCreateAuthor(e.app, name, e.record, scopeId)
  afterWrite.runAfterWriteChecks(e.app, name, e.record)
}

/** Model hook, update: scope immutability and the created_by restore, then AFTER_WRITE. */
function onUpdate(e) {
  var name = scope.kernelCollection(e.record)
  if (!name) return
  scope.applyUpdateScope(e.app, name, e.record)
  afterWrite.runAfterWriteChecks(e.app, name, e.record)
}

/** Model hook, delete: a delete is a write, so it is admitted like one. */
function onDelete(e) {
  var name = scope.kernelCollection(e.record)
  if (!name) return
  scope.assertDeleteAdmission(e.app, name, e.record)
}

/**
 * Request hook, create. `requestGate` runs the catalog REQUEST_BODY guards and
 * answers whether the Plane 1 request checks apply at all.
 */
function onCreateRequest(e) {
  if (requestBody.requestGate(e)) return
  scope.applyCreateRequest(e)
}

/** Request hook, update. A PATCH is another chance to send an unknown key. */
function onUpdateRequest(e) {
  if (requestBody.requestGate(e)) return
  scope.applyUpdateRequest(e)
}

module.exports = {
  onBoot: onBoot,
  onCreate: onCreate,
  onUpdate: onUpdate,
  onDelete: onDelete,
  onCreateRequest: onCreateRequest,
  onUpdateRequest: onUpdateRequest,
}
