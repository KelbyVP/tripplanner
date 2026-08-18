/// <reference path="../pb_data/types.d.ts" />
/**
 * Denormalization contract (access-control-contract.md §6).
 *
 * Applies to any collection that has a `scope` field (discovered at request
 * time). Catalog AFTER_WRITE checks run on the request, before e.next(),
 * and must not need the new row id (one call site). AFTER_WRITE also runs
 * on an unscoped collection the catalog names.
 *
 * Scope is immutable after create for everyone, including superuser.
 * Superuser is break-glass for data seed, not a second access model.
 */

onBootstrap((e) => {
  e.next()
  var dispatch = require(`${__hooks}/dispatch_lib.js`)
  dispatch.validateAfterWriteCatalog(e.app)
})

onRecordCreateRequest((e) => {
  var membership = require(`${__hooks}/access_membership_lib.js`)
  var dispatch = require(`${__hooks}/dispatch_lib.js`)
  var name = e.collection.name

  if (name === "scopes" || name === "users" || name.indexOf("_") === 0) {
    e.next()
    return
  }
  if (!dispatch.collectionHasScopeField(e.collection)) {
    dispatch.runAfterWriteChecks(e.app, name, e.record, e)
    e.next()
    return
  }

  if (membership.isSuperuser(e)) {
    // Do NOT stamp created_by from e.auth (_superusers vs users relation).
    if (!membership.asId(e.record.get("created_by"))) {
      throw new BadRequestError(
        "created_by is required and must be a users id (not a superuser id)"
      )
    }
    dispatch.runAfterWriteChecks(e.app, name, e.record, e)
    e.next()
    return
  }

  if (!e.auth || !e.auth.id) {
    throw new ForbiddenError("authentication required")
  }

  e.record.set("created_by", e.auth.id)

  var parent = dispatch.parentScope(e.app, name, e.record)
  if (parent) {
    e.record.set("scope", parent)
  } else {
    var scopeId = membership.asId(e.record.get("scope"))
    if (!scopeId) {
      throw new BadRequestError("scope is required")
    }
    if (!membership.userInMembers(e.app, scopeId, e.auth.id)) {
      throw new ForbiddenError("not a member of the requested scope")
    }
  }

  dispatch.runAfterWriteChecks(e.app, name, e.record, e)
  e.next()
})

onRecordUpdateRequest((e) => {
  var membership = require(`${__hooks}/access_membership_lib.js`)
  var dispatch = require(`${__hooks}/dispatch_lib.js`)
  var name = e.collection.name

  if (name === "scopes" || name === "users" || name.indexOf("_") === 0) {
    e.next()
    return
  }
  if (!dispatch.collectionHasScopeField(e.collection)) {
    dispatch.runAfterWriteChecks(e.app, name, e.record, e)
    e.next()
    return
  }

  var existing
  try {
    existing = e.app.findRecordById(name, e.record.id)
  } catch (err) {
    // Fail closed. Swallowing this skipped the scope-immutability check, the
    // created_by restore, and the integrity checks, for any lookup failure -
    // a database error as much as a missing row.
    //
    // Log the real cause, then raise a typed API error so the caller gets a
    // meaningful status instead of a raw internal error string. The lookup is
    // by primary key, so a missing row is by far the likeliest cause; the log
    // line carries the truth when it is not.
    console.log(
      "denorm: findRecordById failed for " + name + "/" + e.record.id + ": " + err
    )
    throw new NotFoundError("record not found")
  }

  // Contract §6.2: scope immutable after create (superuser included).
  var oldScope = membership.asId(existing.get("scope"))
  var newScope = membership.asId(e.record.get("scope"))
  if (!oldScope) {
    // scope is a required relation, so an empty stored value means the row is
    // corrupt. Refuse rather than accept whatever the client supplied: this
    // path has no membership check, unlike create.
    throw new BadRequestError(
      "stored scope is empty on " + name + "/" + e.record.id + "; refusing to update"
    )
  }
  if (newScope && newScope !== oldScope) {
    throw new BadRequestError("scope cannot be changed after create")
  }
  e.record.set("scope", oldScope)

  // created_by is server-owned; never rewritable (superuser included).
  var oldAuthor = membership.asId(existing.get("created_by"))
  if (oldAuthor) {
    e.record.set("created_by", oldAuthor)
  }

  if (!membership.isSuperuser(e)) {
    if (!e.auth || !e.auth.id) {
      throw new ForbiddenError("authentication required")
    }
  }

  dispatch.runAfterWriteChecks(e.app, name, e.record, e)
  e.next()
})
