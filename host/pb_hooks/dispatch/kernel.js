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
 * PLANE 2 IS NOT GATED ON PLANE 1. `kernelCollection` answers "does the scope
 * kernel own this row", and the AFTER_WRITE run used to sit behind that answer,
 * so an unscoped T5 collection could carry a catalog entry that nothing ever
 * called. `sources` needs one (step 1.18), so the two questions are asked
 * separately now: the scope half runs for a collection with a `scope` field,
 * and the dispatch half runs for every collection that is not a system one.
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

var scope = require("../shared/scope_lib.js")
var afterWrite = require("./after_write.js")
var requestBody = require("./request_body.js")
var sync = require("../shared/sync_lib.js")
var deleteOutcomes = require("../delete_outcomes.js")
var routeCommon = require("../routes/route_common.js")

function checkCallerDevice(e) {
  if (scope.isSuperuser(e)) return
  var uid = routeCommon.callerId(e)
  if (!uid) return
  routeCommon.assertActiveDevice(e.app, uid, routeCommon.deviceHeaderOf(e))
}

/** Boot-time catalog validation. A typo fails on startup, not on first write. */
function onBoot(app) {
  afterWrite.validateAfterWriteCatalog(app)
  requestBody.validateRequestBodyCatalog()
  // The delete outcome table (C6) is validated here and not only by the
  // migration that applies it: a migration runs once, and a table edited
  // afterwards would otherwise reach production unchecked.
  deleteOutcomes.assertTable()
}

/**
 * Model hook, create: derive and require scope, admit the named author, then
 * run this collection's AFTER_WRITE check.
 */
function onCreate(e) {
  var collection = e.record.collection()
  var name = String(collection.name)
  if (scope.kernelSkips(name)) return
  if (scope.collectionHasScopeField(collection)) {
    var scopeId = scope.applyCreateScope(e.app, name, e.record)
    scope.assertCreateAuthor(e.app, name, e.record, scopeId)
    // 6.9: `rev` is server-incremented, and it lives on exactly the scoped
    // collections - the synced set migration 020 discovers the same way.
    sync.applyRev(e.record)
  }
  afterWrite.runAfterWriteChecks(e.app, name, e.record)
}

/** Model hook, update: scope immutability and the created_by restore, then AFTER_WRITE. */
function onUpdate(e) {
  var collection = e.record.collection()
  var name = String(collection.name)
  if (scope.kernelSkips(name)) return
  if (scope.collectionHasScopeField(collection)) {
    scope.applyUpdateScope(e.app, name, e.record)
    sync.applyRev(e.record)
  }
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
  checkCallerDevice(e)
  if (requestBody.requestGate(e, "create")) return
  scope.applyCreateRequest(e)
}

/** Request hook, update. A PATCH is another chance to send an unknown key. */
function onUpdateRequest(e) {
  checkCallerDevice(e)
  routeCommon.assertRevokedOnImmutable(e)
  if (requestBody.requestGate(e, "update")) return
  scope.applyUpdateRequest(e)
}

/** Request hook, delete. Enforces active device standing for users callers. */
function onDeleteRequest(e) {
  checkCallerDevice(e)
}

/**
 * Read, file, realtime, and auth-refresh requests. A revoked device must not
 * keep reading or mint a fresh token. `auth-refresh` puts the user on
 * `e.record` when `e.auth` is still empty, so the same check covers it.
 */
function onReadRequest(e) {
  if (e && !routeCommon.callerId(e) && e.record && typeof e.record.collection === "function") {
    var col = e.record.collection()
    if (col && String(col.name) === "users") e.auth = e.record
  }
  checkCallerDevice(e)
}

module.exports = {
  onBoot: onBoot,
  onCreate: onCreate,
  onUpdate: onUpdate,
  onDelete: onDelete,
  onCreateRequest: onCreateRequest,
  onUpdateRequest: onUpdateRequest,
  onDeleteRequest: onDeleteRequest,
  onReadRequest: onReadRequest,
}
