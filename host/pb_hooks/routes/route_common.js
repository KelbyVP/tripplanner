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

/** Optional `X-TP-Device` header sent by sync push/pull channels. */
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
 * Reject a push or pull carrying a device id that belongs to another user or
 * has been revoked (`revoked_on` non-empty). Unregistered synthetic ids used by
 * token-only callers pass so existing non-device-bound clients keep working.
 */
function assertActiveDevice(app, userId, deviceId) {
  var id = String(deviceId || "").trim()
  if (!id || !app || typeof app.findRecordById !== "function") return null
  var device = null
  try {
    device = app.findRecordById("devices", id)
  } catch (err) {
    return null
  }
  if (!device) return null
  if (scopeLib.asId(device.get("user")) !== String(userId)) {
    throw new ForbiddenError("device revoked or unauthorized")
  }
  if (revokedOnOf(device)) {
    throw new ForbiddenError("device revoked or unauthorized")
  }
  return device
}

module.exports = {
  randomInt: randomInt,
  callerId: callerId,
  bodyOf: bodyOf,
  badRequest: badRequest,
  queryOf: queryOf,
  deviceHeaderOf: deviceHeaderOf,
  revokedOnOf: revokedOnOf,
  assertActiveDevice: assertActiveDevice,
}
