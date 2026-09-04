/// <reference path="../pb_data/types.d.ts" />
/**
 * Plane 1 - the access kernel (tdd-01-architecture 6.1, gap S3).
 *
 * Membership, peer visibility, scope stamping, scope immutability, the
 * created_by restore, and delete admission. Load via
 * require(`${__hooks}/scope_lib.js`) inside each callback.
 *
 * Two halves used to live here as well and no longer do:
 *   - the AFTER_WRITE dispatch engine -> dispatch/after_write.js (Plane 2)
 *   - the Brief 01-05 check bodies     -> after_write_lib.js
 *
 * The kernel is split by what a MODEL hook can see, not by taste.
 * core.RecordEvent carries app, context, record and type - no auth, no
 * hasSuperuserAuth(), no requestInfo(), no collection. So:
 *
 *   applyCreateScope / assertCreateAuthor / applyUpdateScope /
 *   assertDeleteAdmission
 *       auth-INDEPENDENT. Run on the model hook, which app.save() and
 *       app.delete() cannot walk around (C1, C24). assertCreateAuthor is a
 *       predicate over the record and its scope only - created_by non-empty
 *       and in scope.members - so it needs no requester and admits the AUTHOR
 *       the way applyCreateScope admits the row.
 *
 *   isSuperuser / requestBody / resolvedIdList
 *       auth-DEPENDENT. There is no requester on a model hook, so the
 *       created_by stamp and the caller-membership refusal stay on the
 *       request hook. userInMembers itself is auth-independent (it reads only
 *       the scopes table) and serves both planes.
 *
 * Each kernel function has exactly one call site, in denorm.pb.js's model
 * hooks, so nothing runs twice on an HTTP write.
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

/**
 * Skip list shared by the request hooks and the model hooks.
 *
 * scopes has its own invariant hooks (scopes.pb.js), users is the identity
 * spine, and a leading underscore is a PocketBase system collection. None of
 * the three is scope-denormalized.
 */
function kernelSkips(collectionName) {
  return (
    collectionName === "scopes" ||
    collectionName === "users" ||
    collectionName.indexOf("_") === 0
  )
}

/**
 * Name of the collection this kernel owns for the given record, or "" when it
 * owns none. The one entry point for all three model hooks.
 *
 * core.RecordEvent has no *collection* field; record.collection() is the only
 * source. Reading e.collection.name in a model hook would raise on every
 * app.save(), and PocketBase reports that raise as a 400 on whatever row was
 * being written.
 *
 * This lives here rather than as a helper in denorm.pb.js because a PocketBase
 * hook handler runs in its own isolated VM and cannot see the module scope of
 * the .pb.js that registered it.
 */
function kernelCollection(record) {
  var collection = record.collection()
  var name = collection.name
  if (kernelSkips(name)) return ""
  if (!collectionHasScopeField(collection)) return ""
  return name
}

/**
 * Create kernel, auth-independent half: derive the scope, or refuse.
 *
 * PARENT_OF copies the parent scope down; a collection with no parent must
 * carry its own. Membership of that scope is the request hook's job - a model
 * hook has no requester to check it against.
 *
 * @returns {string} the effective scope id
 */
function applyCreateScope(app, collectionName, record) {
  var parent = parentScope(app, collectionName, record)
  if (parent) {
    record.set("scope", parent)
    return parent
  }
  var scopeId = asId(record.get("scope"))
  if (!scopeId) {
    throw new BadRequestError("scope is required")
  }
  return scopeId
}

/**
 * Create kernel, author half: admit the author, not just the row.
 *
 * The row's admission (applyCreateScope) used to be the whole create kernel;
 * nothing checked that created_by named a member of the scope the row landed
 * in. A superuser HTTP create checked presence only, a PARENT_OF child
 * checked nothing, and every hook-side app.save() checked nothing - so
 * reminders_eval had to invent an author downstream. The predicate is
 * auth-independent: created_by non-empty AND in members(effective scope).
 * A missing scope row raises out of userInMembers's findRecordById, which is
 * the fail-closed outcome.
 *
 * Create-only by design: created_by is server-owned after create
 * (applyUpdateScope restores it), so update has nothing left to admit, and a
 * legacy row authored by a non-member keeps updating.
 */
function assertCreateAuthor(app, collectionName, record, scopeId) {
  var author = asId(record.get("created_by"))
  if (!author) {
    throw new BadRequestError("created_by is required on " + collectionName)
  }
  if (!userInMembers(app, scopeId, author)) {
    throw new BadRequestError(
      "created_by must be a member of the row's scope on " + collectionName
    )
  }
}

/**
 * Update kernel, auth-independent half: contract 6.2 and 6.3.
 *
 * Scope is immutable after create for everyone, superuser included, and
 * created_by is server-owned. Both hold on every write path now, not only on
 * an HTTP request.
 *
 * @returns {string} the stored scope id, which is also the committed one
 */
function applyUpdateScope(app, collectionName, record) {
  var existing
  try {
    existing = app.findRecordById(collectionName, record.id)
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
      "denorm: findRecordById failed for " +
        collectionName +
        "/" +
        record.id +
        ": " +
        err
    )
    throw new NotFoundError("record not found")
  }

  var oldScope = asId(existing.get("scope"))
  var newScope = asId(record.get("scope"))
  if (!oldScope) {
    // scope is a required relation, so an empty stored value means the row is
    // corrupt. Refuse rather than accept whatever the client supplied: this
    // path has no membership check, unlike create.
    throw new BadRequestError(
      "stored scope is empty on " + collectionName + "/" + record.id + "; refusing to update"
    )
  }
  if (newScope && newScope !== oldScope) {
    throw new BadRequestError("scope cannot be changed after create")
  }
  record.set("scope", oldScope)

  // created_by is server-owned; never rewritable (superuser included).
  var oldAuthor = asId(existing.get("created_by"))
  if (oldAuthor) {
    record.set("created_by", oldAuthor)
  }
  return oldScope
}

/**
 * Delete kernel (C24). A delete is a write, so it needs a kernel handler that
 * app.delete() cannot walk around.
 *
 * What step 1.1 owes this path is the seam plus fail-closed: read the row and
 * refuse a scoped row whose scope cannot be established. Which parent relation
 * cascades, blocks, or nulls is steps 1.3 and 1.15, and is deliberately not
 * decided here - a guess would have to be unpicked when the outcome table
 * lands.
 *
 * Reading the record is the point of the fail-closed half: if the row cannot
 * be read, the raise propagates and e.next() is never reached, so the delete
 * does not commit.
 *
 * @returns {string} the scope the delete was admitted against
 */
function assertDeleteAdmission(app, collectionName, record) {
  var scopeId = asId(record.get("scope"))
  if (!scopeId) {
    throw new BadRequestError(
      "stored scope is empty on " + collectionName + "/" + record.id + "; refusing to delete"
    )
  }
  return scopeId
}

/**
 * Request half, create, for any collection with a scope field.
 *
 * Moved out of denorm.pb.js by TDD step 2.3 (gap C9): a `.pb.js` runs in the
 * JSVM, so these branches - superuser must name an author, a caller must
 * authenticate, a caller must be a member of the scope they name - were
 * measured by no coverage run at all. The rules are unchanged.
 *
 * No scope stamping and no AFTER_WRITE here: onRecordCreate owns both, and
 * fires inside this same save.
 */
function applyCreateRequest(e) {
  if (isSuperuser(e)) {
    // Do NOT stamp created_by from e.auth (_superusers vs users relation).
    if (!asId(e.record.get("created_by"))) {
      throw new BadRequestError(
        "created_by is required and must be a users id (not a superuser id)"
      )
    }
    return
  }
  if (!e.auth || !e.auth.id) {
    throw new ForbiddenError("authentication required")
  }
  e.record.set("created_by", e.auth.id)
  // A child collection inherits its parent's scope, and membership of that
  // scope was checked when the parent was created. Only a row that names its
  // own scope needs the caller checked against it.
  if (parentScope(e.app, e.collection.name, e.record)) return
  var scopeId = asId(e.record.get("scope"))
  // A row that names NO scope is refused by applyCreateScope, on the model
  // hook, which fires for an app.save() as well as for this request. Throwing
  // the same 400 here too would be a second author of one refusal - and it is
  // scope enforcement on a *Request hook, which Phase 1 exits by not doing.
  // What is left below needs a requester and cannot move: core.RecordEvent
  // carries no auth.
  if (!scopeId) return
  if (!userInMembers(e.app, scopeId, e.auth.id)) {
    throw new ForbiddenError("not a member of the requested scope")
  }
}

/**
 * Request half, update: authentication only. Scope immutability, the
 * created_by restore and AFTER_WRITE belong to onRecordUpdate, which this
 * request's own save runs.
 */
function applyUpdateRequest(e) {
  if (isSuperuser(e)) return
  if (!e.auth || !e.auth.id) {
    throw new ForbiddenError("authentication required")
  }
}

/**
 * Request half, create, on `scopes` itself (contract 3, 7.1).
 *
 * Strict policy: reject invariant breaks. On a non-superuser create, only
 * auto-add the creator to all three sets - not a general membership repair.
 * A superuser must name owners explicitly, because e.auth is a `_superusers`
 * row and `owners` is a relation to `users`.
 */
function applyScopeCreateRequest(e) {
  var owners = asIdList(e.record.get("owners"))
  var editors = asIdList(e.record.get("editors"))
  var members = asIdList(e.record.get("members"))
  if (!isSuperuser(e)) {
    if (!e.auth || !e.auth.id) {
      throw new ForbiddenError("authentication required to create a scope")
    }
    var id = e.auth.id
    owners = unique(owners.concat([id]))
    editors = unique(editors.concat([id]))
    members = unique(members.concat([id]))
  }
  var sets = assertMembershipInvariant(owners, editors, members, "create")
  e.record.set("owners", sets.owners)
  e.record.set("editors", sets.editors)
  e.record.set("members", sets.members)
}

/** Request half, update, on `scopes` itself. */
function applyScopeUpdateRequest(e) {
  var existing
  try {
    existing = e.app.findRecordById("scopes", e.record.id)
  } catch (err) {
    throw new BadRequestError("scope not found")
  }
  var sets = assertMembershipInvariant(
    resolvedIdList(e, existing, "owners"),
    resolvedIdList(e, existing, "editors"),
    resolvedIdList(e, existing, "members"),
    "update"
  )
  e.record.set("owners", sets.owners)
  e.record.set("editors", sets.editors)
  e.record.set("members", sets.members)
}

/**
 * Whose visible_peers a scope update touches: the current members AND the
 * previous ones. A removed member must lose their peers, and they are no
 * longer in the current list.
 */
function membersToRecompute(record) {
  return asIdList(record.get("members")).concat(previousMembers(record))
}

module.exports = {
  applyCreateRequest: applyCreateRequest,
  applyUpdateRequest: applyUpdateRequest,
  applyScopeCreateRequest: applyScopeCreateRequest,
  applyScopeUpdateRequest: applyScopeUpdateRequest,
  membersToRecompute: membersToRecompute,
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
  kernelSkips: kernelSkips,
  kernelCollection: kernelCollection,
  applyCreateScope: applyCreateScope,
  assertCreateAuthor: assertCreateAuthor,
  applyUpdateScope: applyUpdateScope,
  assertDeleteAdmission: assertDeleteAdmission,
}
