/// <reference path="../pb_data/types.d.ts" />
/**
 * Shared helpers for scope membership + denormalization hooks.
 * Load via require(`${__hooks}/scope_lib.js`) inside each callback.
 */

function asIdList(val) {
  if (!val) return []
  // PocketBase accepts a bare id for a multi-relation field. Treat a string, or
  // a record-like object, as a one-element list; returning [] here previously
  // read "owners":"u1" as empty and rejected the write as removing the last
  // owner. Anything else stays [] rather than becoming "[object Object]", which
  // would pass the non-empty owners check and fail later as a relation error.
  if (!Array.isArray(val)) {
    if (typeof val === "string") val = [val]
    else if (val.id) val = [val]
    else return []
  }
  var out = []
  for (var i = 0; i < val.length; i++) {
    var v = val[i]
    if (!v) continue
    if (typeof v === "string") out.push(v)
    else if (v.id) out.push(String(v.id))
    // Never String(v): that becomes "[object Object]" and looks like an id.
  }
  return out
}

function unique(ids) {
  var seen = {}
  var out = []
  for (var i = 0; i < ids.length; i++) {
    var id = ids[i]
    if (!id || seen[id]) continue
    seen[id] = true
    out.push(id)
  }
  return out
}

function isSubset(sub, sup) {
  var set = {}
  for (var i = 0; i < sup.length; i++) set[sup[i]] = true
  for (var j = 0; j < sub.length; j++) {
    if (!set[sub[j]]) return false
  }
  return true
}

function isSuperuser(e) {
  try {
    return !!(e.hasSuperuserAuth && e.hasSuperuserAuth())
  } catch (err) {
    return false
  }
}

function asId(val) {
  if (!val) return ""
  if (typeof val === "string") return val
  if (val.id) return String(val.id)
  return String(val)
}

/**
 * Request body when present (create/update request hooks).
 */
function requestBody(e) {
  try {
    if (e.requestInfo) {
      var info = e.requestInfo()
      if (info && info.body) return info.body
    }
  } catch (err) {}
  return null
}

/**
 * Resolve a multi-relation list for this write.
 *
 * Three cases, in order:
 *  1. Plain key present ("members") - it wins, including an explicit [].
 *  2. A modifier key present ("members+", "+members", "members-") - PocketBase
 *     has already applied it to e.record, so trust the record. Reading the
 *     stored list here would write the old membership back over the change and
 *     return 200, silently discarding a removal.
 *  3. Neither - keep the stored list.
 */
function hasModifierKey(body, field) {
  var keys = [field + "+", "+" + field, field + "-"]
  for (var i = 0; i < keys.length; i++) {
    if (Object.prototype.hasOwnProperty.call(body, keys[i])) return true
  }
  return false
}

function resolvedIdList(e, existing, field) {
  var body = requestBody(e)
  if (body && Object.prototype.hasOwnProperty.call(body, field)) {
    return asIdList(body[field])
  }
  if (body && hasModifierKey(body, field)) {
    return asIdList(e.record.get(field))
  }
  if (existing) return asIdList(existing.get(field))
  // Create with no body key: use whatever is already on the record.
  return asIdList(e.record.get(field))
}

/**
 * Enforce owners ⊆ editors ⊆ members. Does not rewrite sets.
 * @param {string} op - "create" or "update", so the empty-owners error names
 *                      the actual problem instead of describing a removal.
 * @returns {{ owners, editors, members }}
 */
function assertMembershipInvariant(owners, editors, members, op) {
  if (!owners.length) {
    throw new BadRequestError(
      op === "create"
        ? "a scope requires at least one owner"
        : "cannot remove the last owner from a scope"
    )
  }
  if (!isSubset(owners, editors) || !isSubset(editors, members)) {
    throw new BadRequestError(
      "scope membership invariant violated: owners ⊆ editors ⊆ members required"
    )
  }
  return {
    owners: unique(owners),
    editors: unique(editors),
    members: unique(members),
  }
}

/**
 * Members as they were before this write, read from the record itself.
 *
 * Do NOT carry this between hooks in a module-level variable. PocketBase runs
 * each hook callback on a runtime borrowed from a pool, and every runtime has
 * its own require cache, so state written in one hook is often missing in the
 * next. Concurrent writes to the same scope also overwrite each other.
 * record.original() is per-record and has neither failure mode.
 */
function previousMembers(record) {
  // Fail closed: if we cannot read prior members, do not let the write look
  // successful while leaving visible_peers stale for removed users.
  var original
  try {
    original = record.original()
  } catch (err) {
    throw new BadRequestError(
      "cannot recompute peer visibility: record.original() failed: " + err
    )
  }
  if (!original) {
    throw new BadRequestError(
      "cannot recompute peer visibility: record.original() empty"
    )
  }
  return asIdList(original.get("members"))
}

function recomputeVisiblePeers(app, userIds) {
  var ids = unique(userIds)
  if (!ids.length) return

  var allScopes = app.findAllRecords("scopes")

  for (var u = 0; u < ids.length; u++) {
    var userId = ids[u]
    var user = app.findRecordById("users", userId)

    var peerSet = {}
    for (var s = 0; s < allScopes.length; s++) {
      var members = asIdList(allScopes[s].get("members"))
      var inScope = false
      for (var m = 0; m < members.length; m++) {
        if (members[m] === userId) {
          inScope = true
          break
        }
      }
      if (!inScope) continue
      for (var n = 0; n < members.length; n++) {
        if (members[n] !== userId) peerSet[members[n]] = true
      }
    }

    var peers = []
    for (var p in peerSet) {
      if (Object.prototype.hasOwnProperty.call(peerSet, p)) peers.push(p)
    }
    peers.sort()
    user.set("visible_peers", peers)
    try {
      app.saveNoValidate(user)
    } catch (err) {
      app.save(user)
    }
  }
}

function userInMembers(app, scopeId, userId) {
  if (!scopeId || !userId) return false
  var scope = app.findRecordById("scopes", scopeId)
  var members = asIdList(scope.get("members"))
  for (var i = 0; i < members.length; i++) {
    if (members[i] === userId) return true
  }
  return false
}

function parentScope(app, collectionName, record) {
  var catalog = require(`${__hooks}/catalog.js`)
  var meta = catalog.PARENT_OF[collectionName]
  if (!meta) return null
  var parentId = asId(record.get(meta.field))
  if (!parentId) return null
  var parent = app.findRecordById(meta.collection, parentId)
  return asId(parent.get("scope"))
}

function collectionHasScopeField(collection) {
  try {
    return !!collection.fields.getByName("scope")
  } catch (err) {
    return false
  }
}

function assertAlbumMediaScope(app, record) {
  var albumId = asId(record.get("album"))
  var memoryId = asId(record.get("memory"))
  if (!albumId || !memoryId) return
  var album = app.findRecordById("albums", albumId)
  var memory = app.findRecordById("memories", memoryId)
  var albumScope = asId(album.get("scope"))
  var memoryScope = asId(memory.get("scope"))
  if (albumScope && memoryScope && albumScope !== memoryScope) {
    throw new BadRequestError(
      "album_media memory must share the album scope (promote/copy first)"
    )
  }
}

/**
 * Implementations of the catalog AFTER_WRITE checks, by name.
 * A name in catalog.js that is missing here is a bug, not a no-op.
 */
var AFTER_WRITE_IMPL = {
  assertAlbumMediaScope: assertAlbumMediaScope,
}

function resolveAfterWriteCheck(fnName) {
  var fn = AFTER_WRITE_IMPL[fnName]
  if (typeof fn !== "function") {
    // Fail loudly. Skipping silently disables an integrity guard - a typo in
    // catalog.js would let cross-scope media into an album with no error.
    throw new Error(
      "catalog AFTER_WRITE names unknown check '" +
        fnName +
        "'; known checks: " +
        Object.keys(AFTER_WRITE_IMPL).join(", ")
    )
  }
  return fn
}

/** Run catalog AFTER_WRITE check for this collection, if any. */
function runAfterWriteChecks(app, collectionName, record) {
  var catalog = require(`${__hooks}/catalog.js`)
  var map = catalog.AFTER_WRITE || {}
  var fnName = map[collectionName]
  if (!fnName) return
  resolveAfterWriteCheck(fnName)(app, record)
}

/**
 * Verify every catalog AFTER_WRITE entry resolves. Called at boot so a typo
 * fails on startup rather than on the first write that needed the guard.
 */
function validateAfterWriteCatalog() {
  var catalog = require(`${__hooks}/catalog.js`)
  var map = catalog.AFTER_WRITE || {}
  for (var collectionName in map) {
    if (!Object.prototype.hasOwnProperty.call(map, collectionName)) continue
    resolveAfterWriteCheck(map[collectionName])
  }
}

module.exports = {
  asIdList: asIdList,
  unique: unique,
  isSubset: isSubset,
  isSuperuser: isSuperuser,
  asId: asId,
  requestBody: requestBody,
  resolvedIdList: resolvedIdList,
  assertMembershipInvariant: assertMembershipInvariant,
  previousMembers: previousMembers,
  recomputeVisiblePeers: recomputeVisiblePeers,
  userInMembers: userInMembers,
  parentScope: parentScope,
  collectionHasScopeField: collectionHasScopeField,
  assertAlbumMediaScope: assertAlbumMediaScope,
  runAfterWriteChecks: runAfterWriteChecks,
  validateAfterWriteCatalog: validateAfterWriteCatalog,
}
