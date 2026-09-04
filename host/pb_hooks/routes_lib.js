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
function mayPush(app, userId, collection, record, scopeId, action) {
  var rules = require("./collection_rules.js")
  var conjuncts = syncLib.pushConjuncts(rules.TEMPLATE_OF[collection], action)
  if (!conjuncts) return false
  return syncLib.satisfiedBy(
    conjuncts,
    callerFacts(app, userId, record, scopeId)
  )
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
  if (!mayPush(app, userId, collection, record, scopeId, "update")) {
    return { uuid: id, outcome: "forbidden" }
  }

  var changed = envelope.changed && typeof envelope.changed === "object"
    ? envelope.changed
    : {}
  var serverValues = {}
  for (var field in changed) serverValues[field] = record.get(field)

  var decided = syncLib.decideRow(claimedBy(envelope, userId), {
    rev: record.get("rev"),
    deleted: false,
    values: serverValues,
  })

  if (decided.outcome === syncLib.DELETE) {
    // A delete is its own rule. T6 publishes none, because product-spec 13.2
    // makes a conflict the record that preserves every version.
    if (!mayPush(app, userId, collection, record, scopeId, "delete")) {
      return { uuid: id, outcome: "forbidden" }
    }
    app.delete(record)
    return { uuid: id, outcome: syncLib.DELETE }
  }

  var applied = Object.keys(decided.apply)
  for (var j = 0; j < applied.length; j++) {
    record.set(applied[j], decided.apply[applied[j]])
  }
  if (decided.conflicts.length) {
    record.set(
      "contested_fields",
      syncLib.contestedAfter(record.get("contested_fields"), decided.conflicts)
    )
  }
  app.save(record)

  if (decided.conflicts.length) {
    writeConflicts(app, collection, record, decided)
  }
  return {
    uuid: id,
    outcome: decided.outcome,
    applied: applied,
    contested: decided.conflicts,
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
    row.set("entity_ref", collection + "/" + String(record.id))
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
      value: fact.get("value"),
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
  claimedBy: claimedBy,
  pushOne: pushOne,
  writeConflicts: writeConflicts,
  getReference: getReference,
  loadSource: loadSource,
  queryOf: queryOf,
}
