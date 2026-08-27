/// <reference path="../pb_data/types.d.ts" />
/**
 * The scope kernel (access-control-contract.md 6, tdd-01-architecture 6.1).
 *
 * Applies to any collection that has a `scope` field (discovered at write
 * time, never listed).
 *
 * C1 / C24: enforcement used to sit entirely on onRecordCreateRequest and
 * onRecordUpdateRequest, which fire only for an HTTP request. A hook-side
 * app.save() (pipeline/enqueue.js, reminders_eval_io.js) or app.delete()
 * (reminders_eval_io.js) walked past scope stamping, scope immutability, the
 * created_by restore and every catalog AFTER_WRITE check. It is on the MODEL
 * hooks now, which fire for both paths. A delete is a write, so it gets one too.
 *
 * The split between the two levels is forced, not chosen. core.RecordEvent
 * carries app, context, record and type - no auth, no hasSuperuserAuth(), no
 * requestInfo(), no collection - so a model hook has no requester to check
 * membership against and no identity to stamp into created_by.
 *
 *   MODEL hook   (every write path)  scope derivation and "scope is required",
 *                                    author admission (created_by non-empty
 *                                    and in scope.members), scope
 *                                    immutability, the created_by restore,
 *                                    delete admission, AFTER_WRITE.
 *
 *   REQUEST hook (HTTP only)         reject or replace a client-supplied
 *                                    field: stamp created_by from the caller,
 *                                    refuse a scope the caller is not a member
 *                                    of, refuse a superuser create that names
 *                                    no author.
 *
 * The two membership checks are not the same check. The request half asks
 * "may this CALLER write here" and needs e.auth; the model half asks "is the
 * named AUTHOR a member here" and needs only the record - so a superuser
 * seed, a PARENT_OF child, and a hook-side app.save() all pass through the
 * author predicate they used to walk around.
 *
 * NOTHING RUNS ON BOTH. Each half is disjoint, so an HTTP write runs each
 * check exactly once and an app.save() runs the model half exactly once. In
 * particular runAfterWriteChecks has one call site per event type, on the
 * model hook only; leaving a copy on the request hook would fire every
 * integrity check twice for an HTTP write and once for a hook-side write -
 * two behaviours, not one.
 *
 * Scope is immutable after create for everyone, including superuser.
 * Superuser is break-glass for data seed, not a second access model.
 */

onBootstrap((e) => {
  e.next()
  require(`${__hooks}/dispatch/after_write.js`).validateAfterWriteCatalog(e.app)
  require(`${__hooks}/dispatch/request_body.js`).validateRequestBodyCatalog()
})

onRecordCreate((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)
  var name = lib.kernelCollection(e.record)
  if (!name) {
    e.next()
    return
  }
  var scopeId = lib.applyCreateScope(e.app, name, e.record)
  lib.assertCreateAuthor(e.app, name, e.record, scopeId)
  require(`${__hooks}/dispatch/after_write.js`).runAfterWriteChecks(e.app, name, e.record)
  e.next()
})

onRecordUpdate((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)
  var name = lib.kernelCollection(e.record)
  if (!name) {
    e.next()
    return
  }
  lib.applyUpdateScope(e.app, name, e.record)
  require(`${__hooks}/dispatch/after_write.js`).runAfterWriteChecks(e.app, name, e.record)
  e.next()
})

onRecordDelete((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)
  var name = lib.kernelCollection(e.record)
  if (!name) {
    e.next()
    return
  }
  lib.assertDeleteAdmission(e.app, name, e.record)
  e.next()
})

/**
 * Request half, create: the caller's identity. No scope stamping and no
 * AFTER_WRITE here - onRecordCreate owns both, and fires inside this same save.
 *
 * `requestGate` runs the catalog REQUEST_BODY guards and answers whether the
 * Plane 1 request checks apply at all. It lives in dispatch/request_body.js,
 * not as a helper in this file: PocketBase runs each handler in its own
 * runtime, so a function declared at module scope here is simply not defined
 * when the handler executes, and every write in the instance 400s.
 */
onRecordCreateRequest((e) => {
  if (require(`${__hooks}/dispatch/request_body.js`).requestGate(e)) {
    e.next()
    return
  }
  var lib = require(`${__hooks}/scope_lib.js`)

  if (lib.isSuperuser(e)) {
    // Do NOT stamp created_by from e.auth (_superusers vs users relation).
    if (!lib.asId(e.record.get("created_by"))) {
      throw new BadRequestError(
        "created_by is required and must be a users id (not a superuser id)"
      )
    }
    e.next()
    return
  }

  if (!e.auth || !e.auth.id) {
    throw new ForbiddenError("authentication required")
  }

  e.record.set("created_by", e.auth.id)

  // A child collection inherits its parent's scope, and membership of that
  // scope was checked when the parent was created. Only a row that names its
  // own scope needs the caller checked against it.
  if (!lib.parentScope(e.app, e.collection.name, e.record)) {
    var scopeId = lib.asId(e.record.get("scope"))
    if (!scopeId) {
      throw new BadRequestError("scope is required")
    }
    if (!lib.userInMembers(e.app, scopeId, e.auth.id)) {
      throw new ForbiddenError("not a member of the requested scope")
    }
  }

  e.next()
})

/**
 * Request half, update: authentication only. Scope immutability, the
 * created_by restore and AFTER_WRITE belong to onRecordUpdate, which this
 * request's own save runs.
 */
onRecordUpdateRequest((e) => {
  // A PATCH is another chance to send a key the schema has no column for, so
  // the same gate runs here.
  if (require(`${__hooks}/dispatch/request_body.js`).requestGate(e)) {
    e.next()
    return
  }
  var lib = require(`${__hooks}/scope_lib.js`)

  if (!lib.isSuperuser(e)) {
    if (!e.auth || !e.auth.id) {
      throw new ForbiddenError("authentication required")
    }
  }

  e.next()
})
