/// <reference path="../pb_data/types.d.ts" />
/**
 * Shared helpers for scope membership + denormalization hooks.
 * Loaded via require(`${__hooks}/scope_lib.js`) inside hook callbacks.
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

function recomputeVisiblePeers(app, userIds) {
  var ids = unique(userIds)
  if (!ids.length) return

  var allScopes = []
  try {
    allScopes = app.findAllRecords("scopes")
  } catch (err) {
    allScopes = []
  }

  for (var u = 0; u < ids.length; u++) {
    var userId = ids[u]
    var user
    try {
      user = app.findRecordById("users", userId)
    } catch (err) {
      continue
    }

    var peerSet = {}
    for (var s = 0; s < allScopes.length; s++) {
      var scope = allScopes[s]
      var members = asIdList(scope.get("members"))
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
      try {
        app.save(user)
      } catch (err2) {}
    }
  }
}

function userInMembers(app, scopeId, userId) {
  if (!scopeId || !userId) return false
  try {
    var scope = app.findRecordById("scopes", scopeId)
    var members = asIdList(scope.get("members"))
    for (var i = 0; i < members.length; i++) {
      if (members[i] === userId) return true
    }
    return false
  } catch (err) {
    return false
  }
}

function parentScope(app, collectionName, record) {
  var parents = {
    segments: { field: "trip", collection: "trips" },
    days: { field: "trip", collection: "trips" },
    occasions: { field: "day", collection: "days" },
    activities: { field: "occasion", collection: "occasions" },
    outfits: { field: "occasion", collection: "occasions" },
    album_media: { field: "album", collection: "albums" },
    quota_targets: { field: "pack", collection: "attribute_packs" },
    device_clocks: { field: "device", collection: "devices" },
    med_plans: { field: "traveler", collection: "travelers" },
  }
  var meta = parents[collectionName]
  if (!meta) return null
  var parentId = asId(record.get(meta.field))
  if (!parentId) return null
  try {
    var parent = app.findRecordById(meta.collection, parentId)
    return asId(parent.get("scope"))
  } catch (err) {
    return null
  }
}

module.exports = {
  asIdList: asIdList,
  unique: unique,
  isSubset: isSubset,
  isSuperuser: isSuperuser,
  asId: asId,
  recomputeVisiblePeers: recomputeVisiblePeers,
  userInMembers: userInMembers,
  parentScope: parentScope,
}
