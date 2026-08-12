/// <reference path="../pb_data/types.d.ts" />
/**
 * Denormalization contract (access-control-contract.md §6).
 *
 * Applies to any collection that has a `scope` field (discovered at request
 * time). AFTER_WRITE checks come from catalog.js (one call site).
 *
 * Scope is immutable after create for everyone, including superuser.
 * Superuser is break-glass for data seed, not a second access model.
 */

onBootstrap((e) => {
  e.next()
  var lib = require(`${__hooks}/scope_lib.js`)
  lib.validateAfterWriteCatalog()
})

onRecordCreateRequest((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)
  var name = e.collection.name

  if (name === "scopes" || name === "users" || name.indexOf("_") === 0) {
    e.next()
    return
  }
  if (!lib.collectionHasScopeField(e.collection)) {
    e.next()
    return
  }

  if (lib.isSuperuser(e)) {
    // Do NOT stamp created_by from e.auth (_superusers vs users relation).
    if (!lib.asId(e.record.get("created_by"))) {
      throw new BadRequestError(
        "created_by is required and must be a users id (not a superuser id)"
      )
    }
    lib.runAfterWriteChecks(e.app, name, e.record)
    e.next()
    return
  }

  if (!e.auth || !e.auth.id) {
    throw new ForbiddenError("authentication required")
  }

  e.record.set("created_by", e.auth.id)

  var parent = lib.parentScope(e.app, name, e.record)
  if (parent) {
    e.record.set("scope", parent)
  } else {
    var scopeId = lib.asId(e.record.get("scope"))
    if (!scopeId) {
      throw new BadRequestError("scope is required")
    }
    if (!lib.userInMembers(e.app, scopeId, e.auth.id)) {
      throw new ForbiddenError("not a member of the requested scope")
    }
  }

  lib.runAfterWriteChecks(e.app, name, e.record)
  e.next()
})

onRecordUpdateRequest((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)
  var name = e.collection.name

  if (name === "scopes" || name === "users" || name.indexOf("_") === 0) {
    e.next()
    return
  }
  if (!lib.collectionHasScopeField(e.collection)) {
    e.next()
    return
  }

  var existing
  try {
    existing = e.app.findRecordById(name, e.record.id)
  } catch (err) {
    e.next()
    return
  }

  // Contract §6.2: scope immutable after create (superuser included).
  var oldScope = lib.asId(existing.get("scope"))
  var newScope = lib.asId(e.record.get("scope"))
  if (oldScope && newScope && oldScope !== newScope) {
    throw new BadRequestError("scope cannot be changed after create")
  }
  if (oldScope) {
    e.record.set("scope", oldScope)
  }

  // created_by is server-owned; never rewritable (superuser included).
  var oldAuthor = lib.asId(existing.get("created_by"))
  if (oldAuthor) {
    e.record.set("created_by", oldAuthor)
  }

  if (!lib.isSuperuser(e)) {
    if (!e.auth || !e.auth.id) {
      throw new ForbiddenError("authentication required")
    }
  }

  lib.runAfterWriteChecks(e.app, name, e.record)
  e.next()
})
