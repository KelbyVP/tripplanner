/// <reference path="../pb_data/types.d.ts" />
/**
 * Membership I/O and request helpers.
 * Load via require(`${__hooks}/access_membership_lib.js`) inside each callback.
 * Id helpers are re-exported from access_lib.js. hasModifierKey stays private.
 */

var access = require("./access_lib.js")

var asIdList = access.asIdList
var unique = access.unique
var isSubset = access.isSubset
var asId = access.asId

function isSuperuser(e) {
  try {
    return !!(e.hasSuperuserAuth && e.hasSuperuserAuth())
  } catch (err) {
    return false
  }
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
}
