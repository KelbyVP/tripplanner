/// <reference path="../pb_data/types.d.ts" />
/**
 * Denormalization contract (access-control-contract.md §6).
 *
 * Applies to any collection that has a `scope` field (discovered at request
 * time). No hand-maintained SCOPED name list.
 */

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
    if (e.auth && e.auth.id && !lib.asId(e.record.get("created_by"))) {
      e.record.set("created_by", e.auth.id)
    }
    if (name === "album_media") {
      lib.assertAlbumMediaScope(e.app, e.record)
    }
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

  if (name === "album_media") {
    lib.assertAlbumMediaScope(e.app, e.record)
  }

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

  if (lib.isSuperuser(e)) {
    if (name === "album_media") {
      lib.assertAlbumMediaScope(e.app, e.record)
    }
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

  var oldScope = lib.asId(existing.get("scope"))
  var newScope = lib.asId(e.record.get("scope"))
  if (oldScope && newScope && oldScope !== newScope) {
    throw new BadRequestError("scope cannot be changed after create")
  }
  if (oldScope) {
    e.record.set("scope", oldScope)
  }

  var oldAuthor = lib.asId(existing.get("created_by"))
  if (oldAuthor) {
    e.record.set("created_by", oldAuthor)
  }

  if (name === "album_media") {
    lib.assertAlbumMediaScope(e.app, e.record)
  }

  e.next()
})
