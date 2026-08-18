/// <reference path="../pb_data/types.d.ts" />
/**
 * Invite mint decisions and writes. The wired hook stays thin.
 */

var WORDS = require(`${__hooks}/invite_words.js`)

var USERNAME_RE = /^[a-z0-9_]{3,32}$/
var ROLES = { member: true, editor: true, owner: true }

function asIdList(val) {
  if (!val) return []
  if (!Array.isArray(val)) {
    if (typeof val === "string") return [val]
    if (val.id) return [String(val.id)]
    return []
  }
  var out = []
  for (var i = 0; i < val.length; i++) {
    var v = val[i]
    if (!v) continue
    if (typeof v === "string") out.push(v)
    else if (v.id) out.push(String(v.id))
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

function addId(list, id) {
  var next = unique(asIdList(list))
  if (next.indexOf(id) < 0) next.push(id)
  return next
}

function parseMintRequest(body) {
  body = body || {}
  var username = String(body.username || "").trim().toLowerCase()
  if (!USERNAME_RE.test(username)) {
    return {
      ok: false,
      error: "username must be 3-32 letters, digits, or underscore",
    }
  }
  var displayName = String(
    body.display_name || body.displayName || username
  ).trim()
  if (!displayName || displayName.length > 120) {
    return { ok: false, error: "display_name is required" }
  }
  var raw = body.grants
  if (raw == null) raw = []
  if (!Array.isArray(raw)) return { ok: false, error: "grants must be a list" }
  var grants = []
  for (var i = 0; i < raw.length; i++) {
    var g = raw[i] || {}
    var scope = g.scope
    if (scope && typeof scope === "object") scope = scope.id
    scope = String(scope || "").trim()
    if (!scope) return { ok: false, error: "grant is missing a scope" }
    var role = String(g.role || "member").trim().toLowerCase()
    if (!ROLES[role]) return { ok: false, error: "unknown grant role" }
    grants.push({ scope: scope, role: role })
  }
  return {
    ok: true,
    username: username,
    displayName: displayName,
    grants: grants,
  }
}

function assertOwnsEveryScope(callerId, scopeIds, scopes) {
  var byId = {}
  for (var i = 0; i < scopes.length; i++) byId[scopes[i].id] = scopes[i]
  for (var j = 0; j < scopeIds.length; j++) {
    var id = scopeIds[j]
    var rec = byId[id]
    if (!rec) return { ok: false, error: "unknown scope" }
    var owners = asIdList(rec.owners)
    if (owners.indexOf(callerId) < 0) {
      return { ok: false, error: "caller must own every named scope" }
    }
  }
  return { ok: true }
}

function applyRoleToSets(sets, userId, role) {
  var members = addId(sets.members, userId)
  var editors = unique(asIdList(sets.editors))
  var owners = unique(asIdList(sets.owners))
  if (role === "editor" || role === "owner") editors = addId(editors, userId)
  if (role === "owner") owners = addId(owners, userId)
  return { members: members, editors: editors, owners: owners }
}

function mintCode(words, pick, taken) {
  var list = words || WORDS
  taken = taken || new Set()
  var attempts = 0
  while (attempts < 64) {
    attempts++
    var parts = []
    for (var i = 0; i < 4; i++) {
      var idx = pick(list.length)
      if (typeof idx !== "number" || !isFinite(idx)) idx = 0
      idx = Math.floor(idx) % list.length
      if (idx < 0) idx += list.length
      parts.push(list[idx])
    }
    var code = parts.join(" ")
    if (!taken.has(code)) return code
  }
  throw new Error("could not mint a unique invite code")
}

function codeIsWellFormed(code, words) {
  if (!code || typeof code !== "string") return false
  var parts = code.trim().split(/\s+/)
  if (parts.length !== 4) return false
  var set = {}
  var list = words || WORDS
  for (var i = 0; i < list.length; i++) set[list[i]] = true
  for (var j = 0; j < parts.length; j++) {
    if (!set[parts[j]]) return false
  }
  return true
}

function readBody(e) {
  try {
    if (e.requestInfo) {
      var info = e.requestInfo()
      if (info && info.body) return info.body
    }
  } catch (err) {}
  return {}
}

function findFirstOrNull(app, col, filter, params) {
  try {
    return app.findFirstRecordByFilter(col, filter, params)
  } catch (err) {
    return null
  }
}

function newRecord(app, name) {
  var col = app.findCollectionByNameOrId(name)
  var RecType = globalThis.Record
  if (typeof RecType !== "function") {
    throw new Error("Record constructor unavailable")
  }
  return new RecType(col)
}

function randomPassword() {
  if (typeof $security !== "undefined" && $security.randomString) {
    return $security.randomString(32)
  }
  var out = ""
  var chars = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
  for (var i = 0; i < 32; i++) {
    out += chars.charAt(Math.floor(Math.random() * chars.length))
  }
  return out
}

function defaultPick(len) {
  if (typeof $security !== "undefined" && $security.randomStringWithAlphabet) {
    var hex = $security.randomStringWithAlphabet(8, "0123456789abcdef")
    return parseInt(hex, 16) % len
  }
  return Math.floor(Math.random() * len)
}

function loadTakenCodes(app) {
  var taken = new Set()
  try {
    var rows = app.findAllRecords("invites")
    for (var i = 0; i < rows.length; i++) {
      var c = rows[i].get("code")
      if (c) taken.add(String(c))
    }
  } catch (err) {}
  return taken
}

function mintUniqueCode(app) {
  var taken = loadTakenCodes(app)
  for (var i = 0; i < 16; i++) {
    var code = mintCode(WORDS, defaultPick, taken)
    var clash = findFirstOrNull(app, "invites", "code = {:c}", { c: code })
    if (!clash) return code
    taken.add(code)
  }
  throw new BadRequestError("could not mint a unique invite code")
}

function relationId(val) {
  if (!val) return ""
  if (typeof val === "string") return val
  if (val.id) return String(val.id)
  return ""
}

function emailLocalPart(email) {
  var s = String(email || "")
  var at = s.indexOf("@")
  if (at < 1) return ""
  return s.slice(0, at).toLowerCase()
}

function loadRecords(app, name) {
  try {
    return app.findAllRecords(name) || []
  } catch (err) {
    return []
  }
}

function authRecordField(auth, name) {
  if (!auth) return ""
  try {
    if (typeof auth.get === "function") {
      var got = auth.get(name)
      if (got != null && got !== "") return got
    }
  } catch (err) {}
  if (auth[name] != null && auth[name] !== "") return auth[name]
  return ""
}

function loadCallerRecord(app, auth) {
  if (!auth || !auth.id) return auth
  try {
    return app.findRecordById("users", auth.id)
  } catch (err) {
    return auth
  }
}

function authMatchesUsername(auth, username) {
  if (!auth || !username) return false
  var uname = String(authRecordField(auth, "username") || "").toLowerCase()
  var local = emailLocalPart(authRecordField(auth, "email"))
  return uname === username || local === username
}

function findAuthByEmail(app, email) {
  try {
    if (typeof app.findAuthRecordByEmail === "function") {
      return app.findAuthRecordByEmail("users", email)
    }
  } catch (err) {}
  return findFirstOrNull(app, "users", "email = {:e}", { e: email })
}

function findExistingUser(app, username) {
  var user = findFirstOrNull(app, "users", "username = {:u}", { u: username })
  if (user) return user
  var emails = [
    username + "@invite.tripplanner.test",
    username + "@tripplanner.test",
  ]
  for (var i = 0; i < emails.length; i++) {
    user = findAuthByEmail(app, emails[i])
    if (user) return user
  }
  var rows = loadRecords(app, "users")
  for (var j = 0; j < rows.length; j++) {
    if (emailLocalPart(rows[j].get("email")) === username) return rows[j]
  }
  return null
}

function isSoleSet(ids, userId) {
  return ids.length === 1 && ids[0] === userId
}

function findOwnedPersonalScope(app, userId, displayName) {
  var rows = loadRecords(app, "scopes")
  var sole = []
  for (var i = 0; i < rows.length; i++) {
    var owners = asIdList(rows[i].get("owners"))
    var editors = asIdList(rows[i].get("editors"))
    var members = asIdList(rows[i].get("members"))
    if (
      isSoleSet(owners, userId) &&
      isSoleSet(editors, userId) &&
      isSoleSet(members, userId)
    ) {
      sole.push(rows[i])
    }
  }
  if (displayName) {
    var want = String(displayName)
    for (var j = 0; j < sole.length; j++) {
      if (String(sole[j].get("label") || "") === want) return sole[j]
    }
  }
  return sole.length ? sole[0] : null
}

function resolveExistingHome(app, user, displayName) {
  if (!user) return null
  var prior = findFirstOrNull(app, "invites", "user = {:u}", { u: user.id })
  if (prior) {
    var hid = relationId(prior.get("home_scope"))
    if (hid) {
      try {
        return app.findRecordById("scopes", hid)
      } catch (err) {}
    }
  }
  return findOwnedPersonalScope(app, user.id, displayName)
}

function writeMint(txApp, parsed, callerId, grants, tracker, existingUser, existingHome) {
  var user = existingUser
  if (!user) {
    user = newRecord(txApp, "users")
    var password = randomPassword()
    user.set("username", parsed.username)
    user.set("email", parsed.username + "@invite.tripplanner.test")
    user.set("display_name", parsed.displayName)
    user.set("password", password)
    user.set("passwordConfirm", password)
    user.set("verified", true)
    user.set("emailVisibility", false)
    tracker.created.push(user)
    txApp.save(user)
  }

  var home = existingHome
  if (!home) {
    home = newRecord(txApp, "scopes")
    home.set("label", parsed.displayName)
    home.set("members", [user.id])
    home.set("editors", [user.id])
    home.set("owners", [user.id])
    tracker.created.push(home)
    txApp.save(home)
  }

  var grantedIds = [home.id]
  for (var g = 0; g < grants.length; g++) {
    var live = txApp.findRecordById("scopes", grants[g].id)
    var before = {
      rec: live,
      members: asIdList(live.get("members")).slice(),
      editors: asIdList(live.get("editors")).slice(),
      owners: asIdList(live.get("owners")).slice(),
    }
    var next = applyRoleToSets(
      {
        members: live.get("members"),
        editors: live.get("editors"),
        owners: live.get("owners"),
      },
      user.id,
      grants[g].role
    )
    live.set("members", next.members)
    live.set("editors", next.editors)
    live.set("owners", next.owners)
    tracker.restores.push(before)
    txApp.save(live)
    if (grantedIds.indexOf(live.id) < 0) grantedIds.push(live.id)
  }

  var code = mintUniqueCode(txApp)
  var invite = newRecord(txApp, "invites")
  invite.set("code", code)
  invite.set("user", user.id)
  invite.set("home_scope", home.id)
  invite.set("granted_scopes", grantedIds)
  invite.set("created_by", callerId)
  tracker.created.push(invite)
  txApp.save(invite)
  return { code: code, username: parsed.username }
}

function rollbackMint(app, tracker) {
  if (!tracker) return
  for (var j = tracker.restores.length - 1; j >= 0; j--) {
    var row = tracker.restores[j]
    try {
      row.rec.set("members", row.members)
      row.rec.set("editors", row.editors)
      row.rec.set("owners", row.owners)
      app.save(row.rec)
    } catch (err) {}
  }
  for (var i = tracker.created.length - 1; i >= 0; i--) {
    try {
      app.delete(tracker.created[i])
    } catch (err) {}
  }
}

function handleMint(e) {
  if (!e || !e.auth || !e.auth.id) {
    throw new UnauthorizedError("authentication required")
  }
  if (e.hasSuperuserAuth && e.hasSuperuserAuth()) {
    throw new ForbiddenError("invite mint requires a user session")
  }
  var parsed = parseMintRequest(readBody(e))
  if (!parsed.ok) throw new BadRequestError(parsed.error)
  var app = e.app
  var callerId = String(e.auth.id)
  var named = []
  var grants = []
  for (var i = 0; i < parsed.grants.length; i++) {
    var gid = parsed.grants[i].scope
    named.push(gid)
    var rec
    try {
      rec = app.findRecordById("scopes", gid)
    } catch (err) {
      throw new BadRequestError("unknown scope")
    }
    grants.push({
      id: rec.id,
      owners: asIdList(rec.get("owners")),
      role: parsed.grants[i].role,
    })
  }
  var owned = assertOwnsEveryScope(callerId, named, grants)
  if (!owned.ok) throw new ForbiddenError(owned.error)

  var caller = loadCallerRecord(app, e.auth)
  var existingUser = authMatchesUsername(caller, parsed.username)
    ? caller
    : findExistingUser(app, parsed.username)
  var existingHome = resolveExistingHome(app, existingUser, parsed.displayName)
  var result
  var tracker = { created: [], restores: [] }
  if (typeof app.runInTransaction === "function") {
    app.runInTransaction(function (txApp) {
      result = writeMint(
        txApp,
        parsed,
        callerId,
        grants,
        tracker,
        existingUser,
        existingHome
      )
    })
  } else {
    try {
      result = writeMint(
        app,
        parsed,
        callerId,
        grants,
        tracker,
        existingUser,
        existingHome
      )
    } catch (err) {
      rollbackMint(app, tracker)
      throw err
    }
  }
  return e.json(200, { code: result.code, username: result.username })
}

module.exports = {
  WORDS: WORDS,
  parseMintRequest: parseMintRequest,
  assertOwnsEveryScope: assertOwnsEveryScope,
  applyRoleToSets: applyRoleToSets,
  mintCode: mintCode,
  codeIsWellFormed: codeIsWellFormed,
  handleMint: handleMint,
  emailLocalPart: emailLocalPart,
  authMatchesUsername: authMatchesUsername,
  relationId: relationId,
  findOwnedPersonalScope: findOwnedPersonalScope,
}
