/// <reference path="../pb_data/types.d.ts" />
/**
 * The four Phase 1 routes, wired half (TDD steps 1.7, 1.8, 1.14, 1.17).
 *
 * `routes.pb.js` is registration only - PocketBase runs each handler in its own
 * runtime, so a body declared at a `.pb.js` module's top level is not defined
 * when the handler executes, and `hook_entry_shape.test.js` caps every `.pb.js`
 * at 40 executable lines for the coverage reason (C9, step 2.3). Every decision
 * these bodies take is delegated to a pure lib - `invite_lib`, `sync_lib`,
 * `reference_lib` - so what is left here is reads, writes and status codes.
 *
 * WHY ROUTES AT ALL. A rule template answers one question: how does this row
 * reach a scope the caller belongs to? A caller with no token has no scope, so
 * no template can answer it for a device that has not registered yet. A route
 * answers it instead, and access-control-contract.md 7.5 names every such
 * bypass in one place. The other two routes exist because T5 has no client
 * read at all (7.2) and because a three-way merge needs a request body that a
 * model hook does not have (6.9).
 *
 * Requires are relative so this module loads from a plain unit test too.
 */

var inviteLib = require("./invite_lib.js")
var inviteWords = require("./invite_words.js")
var referenceLib = require("./reference_lib.js")
var syncLib = require("./sync_lib.js")
var scopeLib = require("./scope_lib.js")
var packLib = require("./pack_lib.js")

/** A random integer in [0, n). Replaced in tests so a code is predictable. */
function randomInt(n) {
  return Math.floor(Math.random() * n)
}

/** The authenticated user id, or "" for an anonymous or superuser caller. */
function callerId(e) {
  var auth = e && e.auth
  if (!auth || !auth.id) return ""
  var collection = typeof auth.collection === "function" ? auth.collection() : null
  var name = collection ? String(collection.name) : "users"
  return name === "users" ? String(auth.id) : ""
}

/** The parsed request body, whatever shape the event offers it in. */
function bodyOf(e) {
  return scopeLib.requestBody(e) || {}
}

function badRequest(messages) {
  throw new BadRequestError(messages.join("; "))
}

/** Scope ids this user owns. The mint rule is stated against exactly this set. */
function ownedScopeIds(app, userId) {
  var rows = app.findRecordsByFilter(
    "scopes",
    "owners.id ?= {:u}",
    "id",
    500,
    0,
    { u: userId }
  )
  var out = []
  for (var i = 0; i < rows.length; i++) out.push(String(rows[i].id))
  return out
}

/**
 * POST /api/tp/invite - mint an invite (step 1.7).
 *
 * Transactional in the sense 6.4.14 asks for: the ownership check runs over
 * every named scope BEFORE anything is created, so a request naming one scope
 * the caller does not own creates no user, no membership and no invite.
 */
function postInvite(e) {
  var userId = callerId(e)
  if (!userId) throw new ForbiddenError("authentication required")
  var body = bodyOf(e)
  var errors = inviteLib.decideInvite(body, ownedScopeIds(e.app, userId))
  if (errors.length) badRequest(errors)

  var email = String(body.email).trim()
  var invitee = findUserByEmail(e.app, email)
  if (!invitee) invitee = createUser(e.app, email, String(body.name || ""))

  var scopes = [String(body.home_scope)].concat(
    Array.isArray(body.granted_scopes) ? body.granted_scopes : []
  )
  for (var i = 0; i < scopes.length; i++) {
    addMember(e.app, String(scopes[i]), String(invitee.id))
  }

  var invite = new Record(e.app.findCollectionByNameOrId("invites"))
  invite.set("code", mintUniqueCode(e.app))
  invite.set("user", invitee.id)
  invite.set("home_scope", String(body.home_scope))
  invite.set("granted_scopes", body.granted_scopes || [])
  invite.set("redeemed", false)
  invite.set("created_by", userId)
  e.app.save(invite)

  return e.json(200, {
    code: invite.get("code"),
    user: String(invitee.id),
    home_scope: String(body.home_scope),
  })
}

/**
 * A code no invite already carries. The unique index is the real guard.
 *
 * `rand` is an argument rather than a module binding a test can swap: a
 * CommonJS export reassigned from outside does not change the call inside this
 * function, so a stubbed `routes.randomInt` would have looked stubbed and run
 * the real one.
 */
function mintUniqueCode(app, rand) {
  var draw = typeof rand === "function" ? rand : randomInt
  for (var attempt = 0; attempt < 8; attempt++) {
    var code = inviteLib.mintCode(inviteWords.INVITE_WORDS, draw)
    if (!findInviteByCode(app, code)) return code
  }
  throw new Error("invite: eight codes in a row were already taken")
}

function findInviteByCode(app, code) {
  try {
    return app.findFirstRecordByFilter("invites", "code = {:c}", { c: code })
  } catch (err) {
    return null
  }
}

function findUserByEmail(app, email) {
  try {
    return app.findFirstRecordByFilter("users", "email = {:e}", { e: email })
  } catch (err) {
    return null
  }
}

function createUser(app, email, name) {
  var record = new Record(app.findCollectionByNameOrId("users"))
  record.set("email", email)
  record.setRandomPassword()
  if (name) record.set("display_name", name)
  app.save(record)
  return record
}

/** Put a user in a scope's members. Membership is granted at mint (7.5). */
function addMember(app, scopeId, userId) {
  var scope = app.findRecordById("scopes", scopeId)
  var members = scopeLib.asIdList(scope.get("members"))
  if (members.indexOf(userId) >= 0) return false
  scope.set("members", members.concat([userId]))
  app.save(scope)
  return true
}

/**
 * POST /api/tp/register - redeem a code and create the device (step 1.8).
 *
 * The one path that creates a `devices` row. It checks `redeemed` and nothing
 * else: no expiry (D25), and no membership work at all, because 7.5 forbids the
 * route from acting on `home_scope` or `granted_scopes`.
 */
function postRegister(e) {
  var body = bodyOf(e)
  var code = inviteLib.normalizeCode(body.code)
  var invite = code ? findInviteByCode(e.app, code) : null
  var errors = inviteLib.decideRegister(
    body,
    invite ? { redeemed: !!invite.get("redeemed") } : null
  )
  if (errors.length) badRequest(errors)

  var values = inviteLib.deviceBodyFor(body, {
    user: invite.get("user"),
    home_scope: invite.get("home_scope"),
  })
  var device = new Record(e.app.findCollectionByNameOrId("devices"))
  for (var key in values) device.set(key, values[key])
  e.app.save(device)

  invite.set("redeemed", true)
  invite.set("redeemed_on", new Date().toISOString())
  e.app.save(invite)

  return e.json(200, { device: String(device.id), user: String(invite.get("user")) })
}

/**
 * POST /api/tp/sync/push - the merge route (step 1.14).
 *
 * 6.9: merge runs only here, because model hooks have no request body and a
 * three-way merge needs the value the writer started from. The route checks
 * membership itself - the model kernel enforces scope derivation and
 * immutability on the save it makes, but membership needs a requester and is a
 * request-level question.
 */
function postSyncPush(e) {
  var userId = callerId(e)
  if (!userId) throw new ForbiddenError("authentication required")
  var body = bodyOf(e)
  var collection = String(body.collection || "").trim()
  if (!collection) badRequest(["push: collection is required"])
  // D-4. The prior question to the per-row template gate: does this collection
  // sync at all? A name the pack holds back has no declared row identity, so
  // there is nothing for a three-way merge to be a merge ON, and `devices` in
  // particular is written by POST /api/tp/register alone.
  if (!syncLib.isPushable(collection)) {
    badRequest([
      "push: " +
        collection +
        " does not sync (host/pb_hooks/synced_collections_pack.js)",
    ])
  }
  var rows = Array.isArray(body.rows) ? body.rows : []
  var results = []
  for (var i = 0; i < rows.length; i++) {
    results.push(pushOne(e.app, userId, collection, rows[i] || {}))
  }
  return e.json(200, { collection: collection, results: results })
}

/**
 * The caller's standing against one row, keyed by the atom names the push gate
 * asks about. A scope that cannot be read leaves every list empty, so the gate
 * refuses rather than opening on a lookup that failed.
 */
function callerFacts(app, userId, record, scopeId) {
  var scope = null
  if (scopeId) {
    try {
      scope = app.findRecordById("scopes", scopeId)
    } catch (err) {
      scope = null
    }
  }
  function inList(field) {
    if (!scope) return false
    return scopeLib.asIdList(scope.get(field)).indexOf(userId) >= 0
  }
  return {
    members: inList("members"),
    editors: inList("editors"),
    owners: inList("owners"),
    created_by: scopeLib.asId(record.get("created_by")) === userId,
    user: scopeLib.asId(record.get("user")) === userId,
    participants:
      scopeLib.asIdList(record.get("participants")).indexOf(userId) >= 0,
  }
}

/**
 * May this caller take this action on this row?
 *
 * The answer is the row's own template rule, parsed by `sync_lib.pushConjuncts`
 * out of RULES. A collection TEMPLATE_OF does not name, or a template that
 * publishes no rule for the action, refuses.
 */
function mayPush(collection, action, facts) {
  var rules = require("./collection_rules.js")
  var conjuncts = syncLib.pushConjuncts(rules.TEMPLATE_OF[collection], action)
  if (!conjuncts) return false
  return syncLib.satisfiedBy(conjuncts, facts)
}

/**
 * May this caller READ this row, on the pull route?
 *
 * The same shape as `mayPush`, against the template's list rule: a route that
 * lists with server privilege is the only read gate there is, and the read a
 * template publishes is its list rule - not membership, which would hand a
 * plain member every T4 author's rows. A collection TEMPLATE_OF does not name,
 * or a template that publishes no list rule (T5), refuses.
 */
function mayPull(collection, facts) {
  var rules = require("./collection_rules.js")
  var conjuncts = syncLib.pullConjuncts(rules.TEMPLATE_OF[collection])
  if (!conjuncts) return false
  return syncLib.satisfiedBy(conjuncts, facts)
}

/**
 * The envelope with its author set to the token's user.
 *
 * `user_id` arrives in the request body, so it is a claim and not evidence: a
 * client that names somebody else would put that name in `versions[].by`, and
 * `assertConflictParticipants` derives `participants` from exactly that field.
 */
function claimedBy(envelope, userId) {
  var out = {}
  for (var key in envelope) out[key] = envelope[key]
  out.user_id = userId
  return out
}

/**
 * The value of one field of a live record, as a VALUE (I-2).
 *
 * `sync_lib` compares by `stableStringify`, so it needs the plain value of a
 * field. PocketBase hands a json column back as `types.JSONRaw` - raw bytes -
 * and the JSVM sees an array of numbers, which equals no object a client ever
 * sent. So INDEPENDENT and CONVERGENT were unreachable for every json column,
 * and the two that matter are `packing_plans.item_states`, the one field a
 * client screen writes (Brief 17 K9), and `contested_fields`. A tick made one
 * rev behind came back as a conflict and left the row's state alone: the box
 * un-ticked itself and a `conflicts` row was written for a contest nobody had.
 *
 * `pack_lib.recordValue` is the tree's ONE reader of a live record's field, and
 * this is a name for it rather than a second copy - the first cut of this file
 * held the copy, `settleProposed` did not get it, and no contest on a json
 * column could be settled by agreement.
 */
function serverValueOf(record, field) {
  return packLib.recordValue(record, field)
}

/** One envelope. Returns the line the caller gets back for it. */
function pushOne(app, userId, collection, envelope) {
  var id = String(envelope.uuid || "")
  var record = null
  try {
    record = app.findRecordById(collection, id)
  } catch (err) {
    record = null
  }
  if (!record) return { uuid: id, outcome: "missing" }

  var scopeId = scopeLib.asId(record.get("scope"))
  // Read once. The gate asks about members, editors, authorship and the device
  // owner; 6.9's conflict override asks the same lookup about owners.
  var facts = callerFacts(app, userId, record, scopeId)
  if (!mayPush(collection, "update", facts)) {
    return { uuid: id, outcome: "forbidden" }
  }

  var changed = envelope.changed && typeof envelope.changed === "object"
    ? envelope.changed
    : {}
  var serverValues = {}
  for (var field in changed) serverValues[field] = serverValueOf(record, field)

  var decided = syncLib.decideRow(claimedBy(envelope, userId), {
    rev: record.get("rev"),
    deleted: false,
    values: serverValues,
  })

  var who = {
    by: userId,
    at: String(envelope.updated_at || ""),
    // The rev the writer saw and decided against, read before the save that
    // bumps it. `base_rev` equals it on every push that can settle anything.
    rev: record.get("rev"),
    owner: !!facts.owners,
  }

  if (decided.outcome === syncLib.DELETE) {
    // A delete is its own rule. T6 publishes none, because product-spec 13.2
    // makes a conflict the record that preserves every version.
    if (!mayPush(collection, "delete", facts)) {
      return { uuid: id, outcome: "forbidden" }
    }
    // Close first: after the delete the row is gone, and a conflict row left
    // open would point at nothing and could never be answered by any later
    // write, since every proposal is a write to the row that no longer exists.
    // That is the D-3 defect in its permanent form.
    closeAllConflicts(app, entityRef(collection, record), who)
    app.delete(record)
    return { uuid: id, outcome: syncLib.DELETE }
  }

  var applied = Object.keys(decided.apply)
  for (var j = 0; j < applied.length; j++) {
    record.set(applied[j], decided.apply[applied[j]])
  }
  // Settle before the save, not after: the conflict rows are separate records,
  // and a second save of this one would be a second server-incremented rev for
  // one push.
  var settled = settleProposed(app, entityRef(collection, record), decided, who, record)
  // Union in what this push contests, subtract what it settled. The union
  // shipped without the subtraction (D-3), so one conflict flagged a row for
  // the life of the trip and the warning could not be dismissed.
  record.set(
    "contested_fields",
    syncLib.contestedWithout(
      syncLib.contestedAfter(
        packLib.recordValue(record, "contested_fields"),
        decided.conflicts
      ),
      settled
    )
  )
  app.save(record)

  if (decided.conflicts.length) {
    writeConflicts(app, collection, record, decided)
  }
  return {
    uuid: id,
    outcome: decided.outcome,
    applied: applied,
    contested: decided.conflicts,
    proposed: decided.proposed,
    settled: settled,
  }
}

/** The `conflicts.entity_ref` of one row, written in exactly one place. */
function entityRef(collection, record) {
  return collection + "/" + String(record.id)
}

/**
 * The conflict rows on one entity that nobody has settled yet.
 *
 * The filter asks by `entity_ref` alone and narrows in JS, because a
 * hand-built multi-clause filter string would be a second place for the shape
 * of a conflict row to live.
 */
function openConflicts(app, ref) {
  var rows = app.findRecordsByFilter(
    "conflicts",
    "entity_ref = {:r}",
    "field",
    500,
    0,
    { r: ref }
  )
  var out = []
  for (var i = 0; i < rows.length; i++) {
    if (String(rows[i].get("resolution") || "").trim()) continue
    out.push(rows[i])
  }
  return out
}

/**
 * Record this push's proposals, and answer which fields are no longer
 * contested.
 *
 * 6.9 pass 1: a write with knowledge is a PROPOSAL, and the contest ends on
 * agreement of all participants or on a scope owner's override.
 * `sync_lib.decideConflictClose` is the only author of that rule; this function
 * finds the rows it applies to and writes its answer.
 *
 * A proposed field with no open conflict row left is settled by definition -
 * there is nothing contesting it - which is also what clears a flag whose rows
 * somebody else already resolved.
 */
function settleProposed(app, ref, decided, who, record) {
  if (!decided.proposed.length) return []
  var note = syncLib.resolutionNote({ by: who.by, rev: who.rev })
  var wanted = {}
  for (var i = 0; i < decided.proposed.length; i++) wanted[decided.proposed[i]] = true
  var rows = openConflicts(app, ref)
  var stillOpen = {}
  for (var j = 0; j < rows.length; j++) {
    var row = rows[j]
    var field = String(row.get("field") || "")
    if (!wanted[field]) continue
    var close = syncLib.decideConflictClose({
      versions: packLib.recordValue(row, "versions"),
      field: field,
      by: who.by,
      at: who.at,
      // The row is not deleted on this path, so the standing answer to the
      // delete question is "no", and every other field's is the value the
      // record now carries - read through `serverValueOf`, the one reader,
      // because a json column comes back as bytes on both paths and a bare
      // `record.get` here compared bytes against the maps `versions` holds.
      // No contest on a json column could then end, and the proposal this
      // writes stored a byte array where a map belongs.
      serverValue:
        field === syncLib.DELETED_FIELD ? false : serverValueOf(record, field),
      ownerOverride: who.owner,
    })
    row.set("versions", close.versions)
    if (close.settled && note) row.set("resolution", note)
    else stillOpen[field] = true
    app.save(row)
  }
  var settled = []
  for (var k = 0; k < decided.proposed.length; k++) {
    if (!stillOpen[decided.proposed[k]]) settled.push(decided.proposed[k])
  }
  return settled
}

/**
 * Close every open conflict on an entity that is about to stop existing.
 *
 * No proposal is recorded, because there is nothing left to propose about.
 */
function closeAllConflicts(app, ref, who) {
  var note = syncLib.resolutionNote({ by: who.by, rev: who.rev })
  if (!note) return
  var rows = openConflicts(app, ref)
  for (var i = 0; i < rows.length; i++) {
    rows[i].set("resolution", note)
    app.save(rows[i])
  }
}

/**
 * One `conflicts` row per contested field.
 *
 * `participants` is not set here on purpose: `assertConflictParticipants` owns
 * that field, and setting it in two places is exactly the drift the AFTER_WRITE
 * table exists to prevent.
 */
function writeConflicts(app, collection, record, decided) {
  var conflictsCollection = app.findCollectionByNameOrId("conflicts")
  for (var i = 0; i < decided.conflicts.length; i++) {
    var field = decided.conflicts[i]
    var row = new Record(conflictsCollection)
    row.set("scope", scopeLib.asId(record.get("scope")))
    row.set("created_by", decided.versions[i].by)
    row.set("entity_ref", entityRef(collection, record))
    row.set("field", field)
    row.set("versions", decided.versions.filter(byField(field)))
    app.save(row)
  }
}

function byField(field) {
  return function (version) {
    return version.field === field
  }
}

/**
 * GET /api/tp/sync/pull - the synced set, read back (step 3.6 remainder).
 *
 * The read the push route answers to, for the same twinned set the client's
 * registry reads: one GET carries every collection the pack declares, each row
 * gated on its own template's list rule, not on membership alone and not on
 * the packing collection alone. There is no query to narrow it: a pull is
 * everything the caller may read, and the client keeps only the rows it knows.
 * The list is bounded the way the other route lists are (500), and a row whose
 * scope cannot be read is omitted - `callerFacts` answers an empty standing,
 * which no list rule satisfies.
 */
function getSyncPull(e) {
  var userId = callerId(e)
  if (!userId) throw new ForbiddenError("authentication required")
  var names = syncLib.syncedCollections()
  var out = []
  for (var i = 0; i < names.length; i++) {
    out.push(pullCollection(e.app, userId, names[i]))
  }
  return e.json(200, { collections: out })
}

/** One collection's readable rows, in the route's answer shape. */
function pullCollection(app, userId, collection) {
  var rows = app.findRecordsByFilter(collection, "", "", 500, 0, {})
  var out = []
  for (var i = 0; i < rows.length; i++) {
    var record = rows[i]
    var scopeId = scopeLib.asId(record.get("scope"))
    if (!mayPull(collection, callerFacts(app, userId, record, scopeId))) continue
    out.push(pullRow(app, collection, record))
  }
  return { collection: collection, rows: out }
}

/**
 * One wire row: the merge keys at the top, the server's current values under
 * them. `pack_lib.recordValue` is the ONE reader of a live field, so a json
 * column arrives as the value a client sent rather than as the bytes a json
 * column is stored as - the defect that made every contest on
 * `packing_plans.item_states` unsettleable.
 */
function pullRow(app, collection, record) {
  var names = packLib.collectionFieldNames(app.findCollectionByNameOrId(collection))
  var values = {}
  for (var i = 0; i < names.length; i++) {
    values[names[i]] = packLib.recordValue(record, names[i])
  }
  return {
    uuid: String(record.id),
    rev: record.get("rev"),
    values: values,
  }
}

/**
 * GET /api/tp/reference - the T5 read route (step 1.17, gap C11).
 *
 * The subject comes from the caller's scope, never from the query alone: the
 * route reads the named row, checks the caller is a member of ITS scope, and
 * only then answers with the facts whose `subject_ref` matches. That ordering
 * is the whole point of 7.2 - an open list on `facts` leaks scoped subjects
 * through `subject_ref`.
 */
function getReference(e) {
  var userId = callerId(e)
  if (!userId) throw new ForbiddenError("authentication required")
  var asked = referenceLib.decideReferenceRequest(queryOf(e))
  if (asked.errors.length) badRequest(asked.errors)

  var subject
  try {
    subject = e.app.findRecordById(asked.collection, asked.id)
  } catch (err) {
    throw new ForbiddenError("reference: no such subject in a scope you read")
  }
  var scopeId = scopeLib.asId(subject.get("scope"))
  if (!scopeLib.userInMembers(e.app, scopeId, userId)) {
    throw new ForbiddenError("reference: no such subject in a scope you read")
  }

  var ref = referenceLib.subjectRef(asked.collection, asked.id)
  var facts = e.app.findRecordsByFilter(
    "facts",
    "subject_ref = {:r}",
    "key",
    200,
    0,
    { r: ref }
  )
  var plain = []
  var sourceById = {}
  for (var i = 0; i < facts.length; i++) {
    var fact = facts[i]
    var ids = scopeLib.asIdList(fact.get("source"))
    for (var j = 0; j < ids.length; j++) {
      if (!sourceById[ids[j]]) sourceById[ids[j]] = loadSource(e.app, ids[j])
    }
    plain.push({
      key: fact.get("key"),
      value: packLib.recordValue(fact, "value"),
      observed_on: fact.get("observed_on"),
      confidence: fact.get("confidence"),
      source: ids,
    })
  }
  return e.json(200, {
    subject_ref: ref,
    facts: referenceLib.projectFacts(plain, sourceById),
  })
}

function loadSource(app, id) {
  try {
    var row = app.findRecordById("sources", id)
    return {
      name: row.get("name"),
      url: row.get("url"),
      license: row.get("license"),
      license_url: row.get("license_url"),
      attribution: row.get("attribution"),
    }
  } catch (err) {
    return null
  }
}

/** The query bag of a GET event. */
function queryOf(e) {
  var info = typeof e.requestInfo === "function" ? e.requestInfo() : null
  return (info && info.query) || {}
}

module.exports = {
  randomInt: randomInt,
  callerId: callerId,
  bodyOf: bodyOf,
  ownedScopeIds: ownedScopeIds,
  mintUniqueCode: mintUniqueCode,
  findInviteByCode: findInviteByCode,
  findUserByEmail: findUserByEmail,
  createUser: createUser,
  addMember: addMember,
  postInvite: postInvite,
  postRegister: postRegister,
  postSyncPush: postSyncPush,
  callerFacts: callerFacts,
  mayPush: mayPush,
  mayPull: mayPull,
  claimedBy: claimedBy,
  pushOne: pushOne,
  writeConflicts: writeConflicts,
  getSyncPull: getSyncPull,
  pullCollection: pullCollection,
  pullRow: pullRow,
  getReference: getReference,
  loadSource: loadSource,
  queryOf: queryOf,
}
