/// <reference path="../../pb_data/types.d.ts" />
var inviteLib = require("./invite_lib.js")
var inviteWords = require("../invite_words.js")
var scopeLib = require("../shared/scope_lib.js")
var common = require("./route_common.js")

var randomInt = common.randomInt
var callerId = common.callerId
var bodyOf = common.bodyOf
var badRequest = common.badRequest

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

module.exports = {
  ownedScopeIds: ownedScopeIds,
  mintUniqueCode: mintUniqueCode,
  findInviteByCode: findInviteByCode,
  findUserByEmail: findUserByEmail,
  createUser: createUser,
  addMember: addMember,
  postInvite: postInvite,
  postRegister: postRegister,
  randomInt: randomInt,
}
