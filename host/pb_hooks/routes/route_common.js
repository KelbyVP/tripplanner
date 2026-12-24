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
 * True when `userId` onboarded via a redeemed single-use invite, meaning every
 * authenticated request from that traveler must present a live, unrevoked
 * `devices` row owned by `userId`. Guarded safely when unit-test stand-ins omit
 * `findFirstRecordByFilter` or throw on absent rows.
 */
function userHasRedeemedInvite(app, userId) {
  var uid = String(userId || "").trim()
  if (!uid || !app || typeof app.findFirstRecordByFilter !== "function") {
    return false
  }
  try {
    var inv = app.findFirstRecordByFilter(
      "invites",
      "user = {:u} && redeemed = true",
      { u: uid }
    )
    return !!(inv && typeof inv.get === "function" && inv.get("redeemed") === true)
  } catch (err) {
    var message = String(err && err.message ? err.message : err)
    // PocketBase throws this when the filter matches nothing. The test double
    // says "no redeemed invite" for the same miss. Any other throw is a store
    // failure, and a store failure must not look like "this traveler has no invite".
    if (message.indexOf("no rows in result set") !== -1 || message.indexOf("no redeemed invite") !== -1)
      return false
    throw new ForbiddenError("device revoked or unauthorized")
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
}
