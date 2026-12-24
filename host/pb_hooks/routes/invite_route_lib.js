/// <reference path="../../pb_data/types.d.ts" />
var inviteLib = require("./invite_lib.js")
var inviteWords = require("../invite_words.js")
var scopeLib = require("../shared/scope_lib.js")
var common = require("./route_common.js")

var randomInt = common.randomInt
var callerId = common.callerId
var bodyOf = common.bodyOf
var badRequest = common.badRequest
var deviceHeaderOf = common.deviceHeaderOf
var assertActiveDevice = common.assertActiveDevice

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
 * Mint a dedicated personal home scope owned by the invitee at invite time so a
 * partner does not end up writing T4 rows into the inviter's personal scope.
 */
function createPersonalScope(app, inviteeId, labelHint) {
  var record = new Record(app.findCollectionByNameOrId("scopes"))
  var label = String(labelHint || "Personal").trim().slice(0, 120) || "Personal"
  record.set("label", label)
  record.set("owners", [String(inviteeId)])
  record.set("editors", [String(inviteeId)])
  record.set("members", [String(inviteeId)])
  app.save(record)
  return record
}

function postInvite(e) {
  var userId = callerId(e)
  if (!userId) throw new ForbiddenError("authentication required")
  assertActiveDevice(e.app, userId, deviceHeaderOf(e))
  var body = bodyOf(e)
  var errors = inviteLib.decideInvite(body, ownedScopeIds(e.app, userId))
  if (errors.length) badRequest(errors)

  var email = String(body.email).trim()
  var existingInvitee = findUserByEmail(e.app, email)
  var conflict = inviteLib.bindConflict(existingInvitee ? existingInvitee.id : "", userId)
  if (conflict) badRequest([conflict])

  var mintedCode = ""
  var inviteeId = ""
  var homeScope = String(body.home_scope || "").trim()

  e.app.runInTransaction(function (txApp) {
    var invitee = findUserByEmail(txApp, email)
    if (!invitee) invitee = createUser(txApp, email, String(body.name || ""))
    inviteeId = String(invitee.id)

    if (inviteLib.wantsAutoHomeScope(body)) {
      var hint = String(body.home_scope_label || body.name || email.split("@")[0] || "Personal")
      homeScope = String(createPersonalScope(txApp, inviteeId, hint).id)
    }

    var granted = inviteLib.cleanScopeIds(body.granted_scopes)
    var scopes = inviteLib.cleanScopeIds([homeScope].concat(granted))
    for (var i = 0; i < scopes.length; i++) {
      addMember(txApp, scopes[i], inviteeId)
    }
    var editorScopes = inviteLib.editorScopesFor(body)
    for (var j = 0; j < editorScopes.length; j++) {
      addEditor(txApp, editorScopes[j], inviteeId)
    }

    var invite = new Record(txApp.findCollectionByNameOrId("invites"))
    mintedCode = mintUniqueCode(txApp)
    invite.set("code", mintedCode)
    invite.set("user", invitee.id)
    invite.set("home_scope", homeScope)
    invite.set("granted_scopes", granted)
    invite.set("redeemed", false)
    invite.set("created_by", userId)
    txApp.save(invite)
  })

  return e.json(200, {
    code: mintedCode,
    user: inviteeId,
    home_scope: homeScope,
  })
}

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

function findUserByIdOrNull(app, userId) {
  try {
    return app.findRecordById("users", userId)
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

/** Grant editor standing (and membership) on a scope at mint. */
function addEditor(app, scopeId, userId) {
  var scope = app.findRecordById("scopes", scopeId)
  var members = scopeLib.asIdList(scope.get("members"))
  var editors = scopeLib.asIdList(scope.get("editors"))
  var changed = false
  if (members.indexOf(userId) < 0) {
    scope.set("members", members.concat([userId]))
    changed = true
  }
  if (editors.indexOf(userId) < 0) {
    scope.set("editors", editors.concat([userId]))
    changed = true
  }
  if (changed) app.save(scope)
  return changed
}

/**
 * Flip an unredeemed invite to redeemed as one compare-and-set.
 */
function claimInvite(app, inviteId, redeemedOn) {
  var result = app
    .db()
    .newQuery(
      "UPDATE {{invites}} SET [[redeemed]] = TRUE, [[redeemed_on]] = {:on}, " +
        "[[updated]] = {:on} WHERE [[id]] = {:id} AND [[redeemed]] = FALSE"
    )
    .bind({ on: redeemedOn, id: inviteId })
    .execute()
  return Number(result.rowsAffected()) === 1
}

/**
 * POST /api/tp/register - redeem a code, verify optional traveler display_name,
 * create the device, and mint a live PocketBase user auth JWT inside the same
 * transaction so a token-mint failure never burns the single-use invite.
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

  var userId = scopeLib.asId(invite.get("user"))
  var userRec = findUserByIdOrNull(e.app, userId)
  var mismatch = inviteLib.nameMismatch(
    body,
    userRec ? userRec.get("display_name") : ""
  )
  if (mismatch) badRequest([mismatch])

  var homeScope = scopeLib.asId(invite.get("home_scope"))
  var values = inviteLib.deviceBodyFor(body, {
    user: userId,
    home_scope: homeScope,
  })

  var claimed = false
  var deviceId = ""
  var token = ""
  e.app.runInTransaction(function (txApp) {
    var txUser = findUserByIdOrNull(txApp, userId) || userRec
    if (txUser && typeof txUser.newAuthToken === "function") {
      token = String(txUser.newAuthToken() || "")
      if (!token) {
        throw new Error("register: failed to mint auth token")
      }
    }
    claimed = claimInvite(txApp, String(invite.id), new Date().toISOString())
    if (!claimed) return
    var device = new Record(txApp.findCollectionByNameOrId("devices"))
    for (var key in values) device.set(key, values[key])
    txApp.save(device)
    deviceId = String(device.id)
  })
  if (!claimed) badRequest(["register: that code has already been redeemed"])

  return e.json(200, {
    device: deviceId,
    user: userId,
    home_scope: homeScope,
    token: token,
  })
}

module.exports = {
  ownedScopeIds: ownedScopeIds,
  createPersonalScope: createPersonalScope,
  mintUniqueCode: mintUniqueCode,
  findInviteByCode: findInviteByCode,
  findUserByEmail: findUserByEmail,
  createUser: createUser,
  addMember: addMember,
  addEditor: addEditor,
  postInvite: postInvite,
  postRegister: postRegister,
  randomInt: randomInt,
}
