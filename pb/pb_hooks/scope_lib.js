/// <reference path="../pb_data/types.d.ts" />
/**
 * Shared helpers for scope membership + denormalization hooks.
 * Load via require(`${__hooks}/scope_lib.js`) inside each callback.
 */

function asIdList(val) {
  if (!val) return []
  if (!Array.isArray(val)) return []
  var out = []
  for (var i = 0; i < val.length; i++) {
    var v = val[i]
    if (!v) continue
    if (typeof v === "string") out.push(v)
    else if (v.id) out.push(String(v.id))
    else out.push(String(v))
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
 * Merge request membership with stored values for partial updates.
 * If the request omits a field, keep the existing list.
 */
function mergeIdList(record, existing, field) {
  // PocketBase may leave omitted multi-relations empty on the inbound record.
  // Prefer explicit non-empty request; else fall back to stored.
  var incoming = asIdList(record.get(field))
  if (incoming.length) return incoming
  if (existing) return asIdList(existing.get(field))
  return incoming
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
    // Fail loud — silent peer drift breaks users.viewRule isolation.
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

/**
 * album_media: memory must live in the same scope as the album (or the row).
 */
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

module.exports = {
  asIdList: asIdList,
  unique: unique,
  isSubset: isSubset,
  isSuperuser: isSuperuser,
  asId: asId,
  mergeIdList: mergeIdList,
  recomputeVisiblePeers: recomputeVisiblePeers,
  userInMembers: userInMembers,
  parentScope: parentScope,
  collectionHasScopeField: collectionHasScopeField,
  assertAlbumMediaScope: assertAlbumMediaScope,
}
