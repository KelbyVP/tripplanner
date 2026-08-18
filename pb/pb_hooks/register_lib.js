/// <reference path="../pb_data/types.d.ts" />
/**
 * Register redeem decisions and writes. The wired hook stays thin.
 */

var MSG_UNKNOWN = "We do not know that code. Check each word."
var MSG_REDEEMED = "That code was already used."
var MSG_USERNAME = "This code is for a different traveler."

var PLATFORMS = { android: true, desktop: true, camera: true, other: true }

// Non-refreshable. 0 means the collection default duration.
var DEVICE_TOKEN_DURATION = 0

function normalizeCode(code) {
  if (code == null || code === "") return ""
  return String(code).trim().toLowerCase().replace(/\s+/g, " ")
}

function compactCode(code) {
  if (code == null || code === "") return ""
  return String(code).toLowerCase().replace(/\s+/g, "")
}

function isRedeemed(val) {
  if (val == null || val === "") return false
  if (typeof val === "object") {
    try {
      if (typeof val.isZero === "function" && val.isZero()) return false
    } catch (err) {}
    try {
      if (typeof val.string === "function") val = val.string()
      else if (val instanceof Date) val = val.toISOString()
    } catch (err2) {
      val = String(val)
    }
  }
  var s = String(val)
  if (!s || s === "null" || s === "undefined") return false
  // Live unset dates arrive as the Go zero time, not null.
  if (s.indexOf("0001-01-01") === 0) return false
  return true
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

function parseRegisterRequest(body) {
  body = body || {}
  var username = String(body.username || "").trim().toLowerCase()
  if (!username) return { ok: false, error: "username is required" }
  var code = normalizeCode(body.code)
  if (!code) return { ok: false, error: "code is required" }
  var label = String(body.label == null ? "" : body.label).trim()
  if (label.length > 120) return { ok: false, error: "label is too long" }
  var platform = String(body.platform || "").trim().toLowerCase()
  if (platform && !PLATFORMS[platform]) {
    return { ok: false, error: "unknown platform" }
  }
  return {
    ok: true,
    username: username,
    code: code,
    compact: compactCode(body.code),
    label: label,
    platform: platform,
  }
}

function recordField(rec, name) {
  if (!rec) return ""
  try {
    if (typeof rec.get === "function") {
      var got = rec.get(name)
      if (got != null && got !== "") return got
    }
  } catch (err) {}
  if (rec[name] != null && rec[name] !== "") return rec[name]
  return ""
}

function usernameMatches(posted, user) {
  var want = String(posted || "").trim().toLowerCase()
  if (!want || !user) return false
  var uname = String(recordField(user, "username") || "").trim().toLowerCase()
  var display = String(recordField(user, "display_name") || "").trim().toLowerCase()
  var local = emailLocalPart(recordField(user, "email"))
  return want === uname || want === display || want === local
}

function readBody(e) {
  try {
    if (e && e.requestInfo) {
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

function loadRecords(app, name) {
  try {
    return app.findAllRecords(name) || []
  } catch (err) {
    return []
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

function findInvite(app, normalized, compact) {
  if (normalized) {
    var exact = findFirstOrNull(app, "invites", "code = {:c}", { c: normalized })
    if (exact) return exact
  }
  if (!compact) return null
  var rows = loadRecords(app, "invites")
  for (var i = 0; i < rows.length; i++) {
    if (compactCode(rows[i].get("code")) === compact) return rows[i]
  }
  return null
}

function loadUser(app, invite) {
  var userId = relationId(invite.get("user"))
  if (!userId) return null
  try {
    return app.findRecordById("users", userId)
  } catch (err) {
    return null
  }
}

function collectionOf(app, user) {
  try {
    if (user && typeof user.collection === "function") {
      var fromUser = user.collection()
      if (fromUser) return fromUser
    }
  } catch (err) {}
  try {
    return app.findCollectionByNameOrId("users")
  } catch (err2) {
    return null
  }
}

function tokenKeyOf(user) {
  if (!user) return ""
  try {
    if (typeof user.tokenKey === "function") {
      var key = user.tokenKey()
      if (key) return String(key)
    }
  } catch (err) {}
  return String(recordField(user, "tokenKey") || "")
}

function issueDeviceToken(app, user, deviceId) {
  // Route-issued static token, not auth-with-password. Device id is the bind key.
  if (user && typeof user.newStaticAuthToken === "function") {
    try {
      return user.newStaticAuthToken(DEVICE_TOKEN_DURATION)
    } catch (err) {}
  }
  if (typeof $tokens !== "undefined" && $tokens.recordAuthToken) {
    try {
      return $tokens.recordAuthToken(app, user)
    } catch (err2) {}
  }
  if (user && typeof user.newAuthToken === "function") {
    try {
      return user.newAuthToken()
    } catch (err3) {}
  }
  var crafted = craftBoundToken(app, user, deviceId)
  if (crafted) return crafted
  throw new Error("cannot issue device token")
}

function craftBoundToken(app, user, deviceId) {
  var col = collectionOf(app, user)
  var tokenKey = tokenKeyOf(user)
  var secret = col && col.authToken && col.authToken.secret
  if (
    typeof $security === "undefined" ||
    !$security.createJWT ||
    !tokenKey ||
    !secret ||
    !user ||
    !user.id
  ) {
    return ""
  }
  try {
    return $security.createJWT(
      {
        id: user.id,
        type: "authRecord",
        collectionId: col.id,
        refreshable: false,
        did: deviceId,
      },
      10 * 365 * 24 * 60 * 60,
      tokenKey + secret
    )
  } catch (err) {
    return ""
  }
}

function writeRegister(txApp, invite, user, parsed) {
  invite.set("redeemed", new Date().toISOString())
  txApp.save(invite)
  var device = newRecord(txApp, "devices")
  device.set("user", user.id)
  device.set("label", parsed.label)
  if (parsed.platform) device.set("platform", parsed.platform)
  var home = relationId(invite.get("home_scope"))
  if (home) device.set("scope", home)
  device.set("created_by", user.id)
  txApp.save(device)
  var token = issueDeviceToken(txApp, user, device.id)
  return { token: token, device: device.id }
}

function rollbackRegister(app, invite, device, priorRedeemed) {
  if (invite) {
    try {
      invite.set("redeemed", priorRedeemed)
      app.save(invite)
    } catch (err) {}
  }
  if (device) {
    try {
      app.delete(device)
    } catch (err2) {}
  }
}

function handleRegister(e) {
  if (!e || !e.app) throw new BadRequestError("request is required")
  var parsed = parseRegisterRequest(readBody(e))
  if (!parsed.ok) throw new BadRequestError(parsed.error)
  var app = e.app
  var invite = findInvite(app, parsed.code, parsed.compact)
  if (!invite) throw new BadRequestError(MSG_UNKNOWN)
  if (isRedeemed(invite.get("redeemed"))) {
    throw new BadRequestError(MSG_REDEEMED)
  }
  var user = loadUser(app, invite)
  if (!user || !usernameMatches(parsed.username, user)) {
    throw new BadRequestError(MSG_USERNAME)
  }
  var priorRedeemed = invite.get("redeemed")
  var result
  if (typeof app.runInTransaction === "function") {
    app.runInTransaction(function (txApp) {
      result = writeRegister(txApp, invite, user, parsed)
    })
  } else {
    var created = null
    try {
      result = writeRegister(app, invite, user, parsed)
    } catch (err) {
      var devices = loadRecords(app, "devices")
      if (devices.length) created = devices[devices.length - 1]
      rollbackRegister(app, invite, created, priorRedeemed)
      throw err
    }
  }
  return e.json(200, { token: result.token, device: result.device })
}

module.exports = {
  MSG_UNKNOWN: MSG_UNKNOWN,
  MSG_REDEEMED: MSG_REDEEMED,
  MSG_USERNAME: MSG_USERNAME,
  normalizeCode: normalizeCode,
  compactCode: compactCode,
  isRedeemed: isRedeemed,
  parseRegisterRequest: parseRegisterRequest,
  usernameMatches: usernameMatches,
  findInvite: findInvite,
  issueDeviceToken: issueDeviceToken,
  handleRegister: handleRegister,
  relationId: relationId,
  emailLocalPart: emailLocalPart,
}
