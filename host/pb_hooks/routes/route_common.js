/// <reference path="../../pb_data/types.d.ts" />
var scopeLib = require("../shared/scope_lib.js")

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

/** The query bag of a GET event. */
function queryOf(e) {
  var info = typeof e.requestInfo === "function" ? e.requestInfo() : null
  return (info && info.query) || {}
}

/** Optional `X-TP-Device` header sent by client channels. */
function deviceHeaderOf(e) {
  var info = e && typeof e.requestInfo === "function" ? e.requestInfo() : null
  var headers = (info && info.headers) || {}
  var fromInfo =
    headers["x_tp_device"] ||
    headers["X-TP-Device"] ||
    headers["x-tp-device"] ||
    ""
  if (fromInfo) return String(fromInfo).trim()
  var req = e && e.request
  if (req && req.header && typeof req.header.get === "function") {
    return String(req.header.get("X-TP-Device") || "").trim()
  }
  return ""
}

function revokedOnOf(device) {
  if (!device || typeof device.get !== "function") return ""
  return String(device.get("revoked_on") || "").trim()
}

/**
 * True when `userId` was provisioned through an invite - redeemed or still
 * pending - meaning every authenticated request from that traveler must present
 * a live, unrevoked `devices` row owned by `userId`. A pending invite user is a
 * scope member before redeem, so this must not wait for `redeemed = true`.
 * Guarded safely when unit-test stand-ins omit `findFirstRecordByFilter` or
 * throw on absent rows.
 */
function userHasRedeemedInvite(app, userId) {
  var uid = String(userId || "").trim()
  if (!uid || !app || typeof app.findFirstRecordByFilter !== "function") {
    return false
  }
  try {
    var inv = app.findFirstRecordByFilter("invites", "user = {:u}", { u: uid })
    return !!(inv && typeof inv.get === "function")
  } catch (err) {
    var message = String(err && err.message ? err.message : err)
    // PocketBase throws "sql: no rows in result set" when the filter matches
    // nothing. Unit doubles say "none" / "no redeemed invite" for the same miss.
    // Any other throw is a store failure, and a store failure must not look like
    // "this traveler has no invite".
    if (
      message.indexOf("no rows in result set") !== -1 ||
      message.indexOf("no redeemed invite") !== -1 ||
      message.trim() === "none"
    ) {
      return false
    }
    throw new ForbiddenError("device revoked or unauthorized")
  }
}


function isAdminRequest(e) {
  if (scopeLib.isSuperuser(e)) return true
  var auth = e && e.auth
  if (auth && typeof auth.collection === "function") {
    try {
      var col = auth.collection()
      if (col && String(col.name) === "_superusers") return true
    } catch (err) {}
  }
  return false
}

function collectionNameOfEvent(e) {
  if (!e) return ""
  if (e.collection && e.collection.name != null) return String(e.collection.name)
  if (e.record && typeof e.record.collection === "function") {
    try {
      var col = e.record.collection()
      if (col && col.name != null) return String(col.name)
    } catch (err) {}
  }
  return ""
}

function normalizeRevokedOn(value) {
  if (value == null) return ""
  return String(value).trim()
}

function hasOwn(obj, key) {
  return !!obj && Object.prototype.hasOwnProperty.call(obj, key)
}

/**
 * Once `revoked_on` is set on a device it is immutable for non-admin callers:
 * an update/PATCH may set it from empty to a timestamp, but it cannot change
 * or clear an existing revocation. Superusers keep administrative control.
 * Model hooks run path-independent checks; this is the HTTP request gate that
 * has access to both the stored row and the incoming request body.
 */
function assertRevokedOnImmutable(e) {
  if (!e || isAdminRequest(e)) return
  if (collectionNameOfEvent(e) !== "devices") return
  var record = e.record
  var recordId = record && record.id
    ? String(record.id)
    : (record && typeof record.get === "function" ? String(record.get("id") || "") : "")
  if (!recordId) return
  var stored = null
  try {
    stored = e.app.findRecordById("devices", recordId)
  } catch (err) {
    throw new ForbiddenError("revoked_on cannot be verified for device " + recordId)
  }
  if (!stored) throw new ForbiddenError("revoked_on cannot be verified for device " + recordId)
  var storedRevoked = revokedOnOf(stored)
  if (!storedRevoked) return

  var body = bodyOf(e)
  var incoming
  if (hasOwn(body, "revoked_on")) {
    incoming = normalizeRevokedOn(body.revoked_on)
  } else if (!body || Object.keys(body).length === 0) {
    // An update event without an HTTP body carries the mutation on e.record.
    incoming = record && typeof record.get === "function"
      ? revokedOnOf(record)
      : storedRevoked
  } else {
    // A partial PATCH that does not mention revoked_on leaves it untouched.
    incoming = storedRevoked
  }
  if (incoming !== storedRevoked) {
    throw new ForbiddenError("revoked_on cannot be modified or cleared once set")
  }
}

/**
 * Reject requests carrying a device id that belongs to another user or has been
 * revoked (`revoked_on` non-empty), AND fail closed when `X-TP-Device` is empty
 * or its `devices` row was deleted (`app-spec.md` §3.5) for any traveler who
 * onboarded through a redeemed invite. Password-only legacy/test users with no
 * redeemed invite return `null`.
 */
function assertActiveDevice(app, userId, deviceId) {
  var uid = String(userId || "").trim()
  if (!uid || !app) return null
  var id = String(deviceId || "").trim()
  var device = null
  if (id && typeof app.findRecordById === "function") {
    try {
      device = app.findRecordById("devices", id)
    } catch (err) {
      device = null
    }
  }
  if (device) {
    if (scopeLib.asId(device.get("user")) !== uid || revokedOnOf(device)) {
      throw new ForbiddenError("device revoked or unauthorized")
    }
    return device
  }
  if (userHasRedeemedInvite(app, uid)) {
    throw new ForbiddenError("device revoked or unauthorized")
  }
  return null
}

module.exports = {
  randomInt: randomInt,
  callerId: callerId,
  bodyOf: bodyOf,
  badRequest: badRequest,
  queryOf: queryOf,
  deviceHeaderOf: deviceHeaderOf,
  revokedOnOf: revokedOnOf,
  userHasRedeemedInvite: userHasRedeemedInvite,
  assertActiveDevice: assertActiveDevice,
  assertRevokedOnImmutable: assertRevokedOnImmutable,
}
