/// <reference path="../../pb_data/types.d.ts" />
/**
 * The invite and register routes, pure half (TDD 6.4.14, D13, D25, gap C12).
 *
 * A REDEEMED INVITE NEVER CHANGES SCOPE MEMBERSHIP. `home_scope` and
 * `granted_scopes` are a record of what the owner already granted on the
 * `scopes` record at mint. `decideRegister` below reads neither, and that is
 * the assertion contract 7.5 makes: two paths to membership would be two places
 * to audit, and the private-module containment argument depends on one.
 */

var CODE_WORDS = 4
var CODE_SEPARATOR = "-"
var DEVICE_PLATFORMS = ["android", "desktop", "camera", "other"]
var DEFAULT_PLATFORM = "other"

function mintCode(words, randomInt) {
  if (!Array.isArray(words) || words.length < 16) {
    throw new Error("mintCode: the wordlist is too short to draw a code from")
  }
  if (typeof randomInt !== "function") {
    throw new Error("mintCode: no random-integer source")
  }
  var picked = []
  for (var i = 0; i < CODE_WORDS; i++) {
    var at = randomInt(words.length)
    if (!(at >= 0 && at < words.length)) {
      throw new Error("mintCode: randomInt returned " + at + " outside the list")
    }
    picked.push(String(words[Math.floor(at)]))
  }
  return picked.join(CODE_SEPARATOR)
}

function normalizeCode(value) {
  return String(value == null ? "" : value)
    .trim()
    .toLowerCase()
    .replace(/\s+/g, CODE_SEPARATOR)
}

function wantsAutoHomeScope(body) {
  var v = body && typeof body === "object" && !Array.isArray(body) ? body : {}
  var home = String(v.home_scope || "").trim()
  if (v.auto_home_scope === true && (!home || home === "auto")) return true
  if (home === "auto" && v.auto_home_scope !== false) return true
  return false
}

function cleanScopeIds(list) {
  if (!Array.isArray(list)) return []
  var out = []
  for (var i = 0; i < list.length; i++) {
    var id = String(list[i] || "").trim()
    if (id && out.indexOf(id) < 0) out.push(id)
  }
  return out
}

function editorScopesFor(body) {
  var v = body && typeof body === "object" && !Array.isArray(body) ? body : {}
  var explicit = cleanScopeIds(v.editor_scopes)
  var granted = v.grant_editor === true ? cleanScopeIds(v.granted_scopes) : []
  return cleanScopeIds(explicit.concat(granted))
}

/**
 * Why an invite may not bind to an account the email already names.
 *
 * Minting an invite for someone else's existing account is the first half of a
 * token exchange: `postRegister` is unauthenticated and answers with
 * `newAuthToken()` for the invite's user, so binding to an account the caller
 * does not own would let the caller mint that account's token. A brand-new
 * email (no user yet) and the caller's own account are both fine.
 *
 * @param {string} existingUserId the id the email already resolves to, or ""
 * @param {string} callerId the authenticated caller
 * @returns {string} "" when the bind is allowed
 */
function bindConflict(existingUserId, callerId) {
  var existing = String(existingUserId || "").trim()
  if (!existing) return ""
  if (existing === String(callerId || "").trim()) return ""
  return "invite: that email already belongs to another user"
}

function decideInvite(body, ownedScopes) {
  var v = body && typeof body === "object" && !Array.isArray(body) ? body : {}
  var owned = Array.isArray(ownedScopes) ? ownedScopes : []
  var errors = []
  var email = String(v.email || "").trim()
  if (!email || email.indexOf("@") < 1) {
    errors.push("invite: email is required")
  }
  var autoHome = wantsAutoHomeScope(v)
  var home = String(v.home_scope || "").trim()
  if (!autoHome && !home) errors.push("invite: home_scope is required")
  var granted = v.granted_scopes
  if (granted != null && !Array.isArray(granted)) {
    errors.push("invite: granted_scopes must be a list of scope ids")
    granted = []
  }
  var editors = v.editor_scopes
  if (editors != null && !Array.isArray(editors)) {
    errors.push("invite: editor_scopes must be a list of scope ids")
    editors = []
  }
  granted = cleanScopeIds(granted)
  editors = cleanScopeIds(editors)
  var named = []
  var i
  if (!autoHome && home) named.push(home)
  var extras = granted.concat(editors)
  for (i = 0; i < extras.length; i++) {
    if (named.indexOf(extras[i]) < 0) named.push(extras[i])
  }
  for (i = 0; i < named.length; i++) {
    if (owned.indexOf(named[i]) < 0) {
      errors.push("invite: the caller does not own scope " + named[i])
    }
  }
  return errors
}

function decideRegister(body, invite) {
  var v = body && typeof body === "object" && !Array.isArray(body) ? body : {}
  var errors = []
  if (!normalizeCode(v.code)) {
    errors.push("register: code is required")
    return errors
  }
  if (!invite) {
    errors.push("register: no invite carries that code")
    return errors
  }
  if (invite.redeemed) {
    errors.push("register: that code has already been redeemed")
  }
  var platform = String(v.platform || "").trim()
  if (platform && DEVICE_PLATFORMS.indexOf(platform) < 0) {
    errors.push("register: platform '" + platform + "' is not a devices platform")
  }
  return errors
}

function deviceBodyFor(body, invite) {
  var v = body && typeof body === "object" ? body : {}
  return {
    user: String(invite.user || ""),
    scope: String(invite.home_scope || ""),
    created_by: String(invite.user || ""),
    label: String(v.label || "").slice(0, 120),
    platform: String(v.platform || DEFAULT_PLATFORM),
  }
}

function requestedTravelerName(body) {
  var v = body && typeof body === "object" && !Array.isArray(body) ? body : {}
  var raw = v.name != null && String(v.name).trim() !== "" ? v.name : v.username
  return String(raw == null ? "" : raw).trim()
}

function nameMismatch(body, expectedDisplayName) {
  var claimed = requestedTravelerName(body)
  var expected = String(expectedDisplayName == null ? "" : expectedDisplayName).trim()
  if (!claimed || !expected) return ""
  if (claimed.toLowerCase() === expected.toLowerCase()) return ""
  return "register: this code is for a different traveler"
}

module.exports = {
  CODE_WORDS: CODE_WORDS,
  CODE_SEPARATOR: CODE_SEPARATOR,
  DEVICE_PLATFORMS: DEVICE_PLATFORMS,
  DEFAULT_PLATFORM: DEFAULT_PLATFORM,
  mintCode: mintCode,
  normalizeCode: normalizeCode,
  wantsAutoHomeScope: wantsAutoHomeScope,
  cleanScopeIds: cleanScopeIds,
  editorScopesFor: editorScopesFor,
  bindConflict: bindConflict,
  decideInvite: decideInvite,
  decideRegister: decideRegister,
  deviceBodyFor: deviceBodyFor,
  requestedTravelerName: requestedTravelerName,
  nameMismatch: nameMismatch,
}
