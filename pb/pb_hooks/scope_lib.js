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
  // Never String(val): that becomes "[object Object]".
  return ""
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
 * Members as they were before this write.
 *
 * record.original() holds the state loaded from the database and is NOT
 * refreshed by a save, so inside an after-update hook it still reports the
 * pre-update membership. Verified against PocketBase 0.39.5.
 *
 * Fail closed: a removed member who keeps stale visible_peers keeps read
 * access to those user rows, so an unreadable prior state must fail the
 * request rather than quietly skip revocation. Thrown from an after-success
 * hook this reaches the client as a 400 (measured), which is the loudest
 * signal available once the row is committed.
 */
function previousMembers(record) {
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

/**
 * Rebuild visible_peers for the given user ids.
 *
 * One pass over scopes: for each scope, every member who is in the id set
 * receives the other members as peers. Avoids O(users x scopes x members)
 * nested scans when many users share few scopes.
 */
function recomputeVisiblePeers(app, userIds) {
  var ids = unique(userIds)
  if (!ids.length) return

  var idSet = {}
  for (var i = 0; i < ids.length; i++) idSet[ids[i]] = true

  var peerSets = {}
  for (var j = 0; j < ids.length; j++) peerSets[ids[j]] = {}

  var allScopes = app.findAllRecords("scopes")
  for (var s = 0; s < allScopes.length; s++) {
    var members = asIdList(allScopes[s].get("members"))
    for (var m = 0; m < members.length; m++) {
      var uid = members[m]
      if (!idSet[uid]) continue
      for (var n = 0; n < members.length; n++) {
        var other = members[n]
        if (other && other !== uid) peerSets[uid][other] = true
      }
    }
  }

  for (var u = 0; u < ids.length; u++) {
    var userId = ids[u]
    var user
    try {
      user = app.findRecordById("users", userId)
    } catch (err) {
      // The id no longer resolves. The usual cause is this recompute running
      // inside PocketBase's user-delete cascade: deleting a user strips their
      // id from every scope relation, which fires the scope update hooks while
      // the user row is on its way out. A deleted user needs no peer list.
      //
      // Skip and carry on. Throwing here would abandon the pass part-written,
      // leaving some users updated and the rest stale - the half-revoked state
      // the rest of this design exists to prevent - and it made every deletion
      // of a scope member fail outright.
      continue
    }
    var peers = []
    var set = peerSets[userId] || {}
    for (var p in set) {
      if (Object.prototype.hasOwnProperty.call(set, p)) peers.push(p)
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
 * Fail-closed: parent exists; child and parent scopes both required and equal.
 * Brief 05 K18 occasion/activity path.
 */
function assertChildParentScopeEqual(
  app,
  record,
  parentField,
  parentCollection,
  childLabel
) {
  var parentId = asId(record.get(parentField))
  if (!parentId) {
    throw new BadRequestError(childLabel + "." + parentField + " is required")
  }
  var parent
  try {
    parent = app.findRecordById(parentCollection, parentId)
  } catch (err) {
    throw new BadRequestError(childLabel + "." + parentField + " not found")
  }
  var parentScope = asId(parent.get("scope"))
  var childScope = asId(record.get("scope"))
  if (!parentScope || !childScope) {
    throw new BadRequestError(
      childLabel + " and parent must both have a non-empty scope"
    )
  }
  if (parentScope !== childScope) {
    throw new BadRequestError(
      childLabel + " scope must match parent scope (cannot re-parent across scopes)"
    )
  }
}

function assertOccasionDayScope(app, record) {
  assertChildParentScopeEqual(app, record, "day", "days", "occasion")
}

function assertActivityOccasionScope(app, record) {
  assertChildParentScopeEqual(app, record, "occasion", "occasions", "activity")
}

/**
 * Brief 05 K4/K18: outfit.occasion must exist; scopes may differ
 * (private wardrobe on shared trip occasion).
 */
function assertOutfitOccasionExists(app, record) {
  var occId = asId(record.get("occasion"))
  if (!occId) {
    throw new BadRequestError("outfit.occasion is required")
  }
  try {
    app.findRecordById("occasions", occId)
  } catch (err) {
    throw new BadRequestError("outfit.occasion not found")
  }
}

function assertPackingPlanRefsExist(app, record) {
  return require(`${__hooks}/after_write_lib.js`).assertPackingPlanRefsExist(
    app,
    record
  )
}

function assertPackingItemStateRefsExist(app, record) {
  return require(`${__hooks}/after_write_lib.js`).assertPackingItemStateRefsExist(
    app,
    record
  )
}

function assertArtworkSubjectScope(app, record) {
  return require(`${__hooks}/after_write_lib.js`).assertArtworkSubjectScope(
    app,
    record
  )
}

function assertCaptionSubjectScope(app, record) {
  return require(`${__hooks}/after_write_lib.js`).assertCaptionSubjectScope(
    app,
    record
  )
}

function assertQuotaTargetExpression(app, record) {
  return require(`${__hooks}/after_write_lib.js`).assertQuotaTargetExpression(
    app,
    record
  )
}

function maintainConflictParticipants(app, record) {
  return require(`${__hooks}/after_write_lib.js`).maintainConflictParticipants(
    app,
    record
  )
}

function assertDayShipTimeOffset(app, record, e) {
  return require(`${__hooks}/after_write_lib.js`).assertDayShipTimeOffset(
    app,
    record,
    e
  )
}

function assertSourceLicenseFields(app, record, e) {
  return require(`${__hooks}/after_write_lib.js`).assertSourceLicenseFields(
    app,
    record,
    e
  )
}

function assertFactSourceAttribution(app, record, e) {
  return require(`${__hooks}/after_write_lib.js`).assertFactSourceAttribution(
    app,
    record,
    e
  )
}

/**
 * Implementations of the catalog AFTER_WRITE checks, by name.
 * A name in catalog.js that is missing here is a bug, not a no-op.
 */
var AFTER_WRITE_IMPL = {
  assertAlbumMediaScope: assertAlbumMediaScope,
  assertOccasionDayScope: assertOccasionDayScope,
  assertActivityOccasionScope: assertActivityOccasionScope,
  assertOutfitOccasionExists: assertOutfitOccasionExists,
  assertPackingPlanRefsExist: assertPackingPlanRefsExist,
  assertPackingItemStateRefsExist: assertPackingItemStateRefsExist,
  assertArtworkSubjectScope: assertArtworkSubjectScope,
  assertCaptionSubjectScope: assertCaptionSubjectScope,
  assertQuotaTargetExpression: assertQuotaTargetExpression,
  maintainConflictParticipants: maintainConflictParticipants,
  assertDayShipTimeOffset: assertDayShipTimeOffset,
  assertSourceLicenseFields: assertSourceLicenseFields,
  assertFactSourceAttribution: assertFactSourceAttribution,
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
function runAfterWriteChecks(app, collectionName, record, e) {
  require(`${__hooks}/after_write_lib.js`).ensureCatalog(app)
  var catalog = require(`${__hooks}/catalog.js`)
  var map = catalog.AFTER_WRITE || {}
  var fnName = map[collectionName]
  if (!fnName) return
  resolveAfterWriteCheck(fnName)(app, record, e)
}

/**
 * Verify every catalog AFTER_WRITE entry resolves. Called at boot so a typo
 * fails on startup rather than on the first write that needed the guard.
 * When app is passed, also checks PARENT_OF fields and ARTWORK_OF against
 * the live schema and style pack.
 */
function validateAfterWriteCatalog(app) {
  var catalog = require(`${__hooks}/catalog.js`)
  var map = catalog.AFTER_WRITE || {}
  for (var collectionName in map) {
    if (!Object.prototype.hasOwnProperty.call(map, collectionName)) continue
    resolveAfterWriteCheck(map[collectionName])
  }
  if (app) {
    require(`${__hooks}/after_write_lib.js`).validateCatalog(app)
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
  assertChildParentScopeEqual: assertChildParentScopeEqual,
  assertOccasionDayScope: assertOccasionDayScope,
  assertActivityOccasionScope: assertActivityOccasionScope,
  assertOutfitOccasionExists: assertOutfitOccasionExists,
  assertPackingPlanRefsExist: assertPackingPlanRefsExist,
  assertPackingItemStateRefsExist: assertPackingItemStateRefsExist,
  assertArtworkSubjectScope: assertArtworkSubjectScope,
  assertCaptionSubjectScope: assertCaptionSubjectScope,
  assertQuotaTargetExpression: assertQuotaTargetExpression,
  maintainConflictParticipants: maintainConflictParticipants,
  assertDayShipTimeOffset: assertDayShipTimeOffset,
  assertSourceLicenseFields: assertSourceLicenseFields,
  assertFactSourceAttribution: assertFactSourceAttribution,
  runAfterWriteChecks: runAfterWriteChecks,
  validateAfterWriteCatalog: validateAfterWriteCatalog,
  AFTER_WRITE_IMPL: AFTER_WRITE_IMPL,
}
