/// <reference path="../../pb_data/types.d.ts" />
/**
 * The invite and register routes, pure half (TDD 6.4.14, D13, D25, gap C12).
 *
 * Two routes and one reason for both. `devices` is T7 since migration 020, and
 * T7's `createRule` is `null` - not an oversight: a device that has not
 * registered yet holds no auth token, and every rule form fails closed for a
 * caller with no identity, so no rule can admit the create. A route writes the
 * row with server privilege instead, and contract 7.5 names that bypass here
 * and nowhere else.
 *
 * A REDEEMED INVITE NEVER CHANGES SCOPE MEMBERSHIP. `home_scope` and
 * `granted_scopes` are a record of what the owner already granted on the
 * `scopes` record at mint. `decideRegister` below reads neither, and that is
 * the assertion contract 7.5 makes: two paths to membership would be two places
 * to audit, and the private-module containment argument depends on one.
 *
 * No database, no clock, no network. `randomInt` and the wordlist come in as
 * arguments, so a test mints a code it can predict.
 */

/** Words per code. Four, per D13. */
var CODE_WORDS = 4

/** The separator. A hyphen reads over a phone; a space does not survive a form. */
var CODE_SEPARATOR = "-"

/**
 * The `devices.platform` values, exported so this file is not a second home.
 *
 * `decideRegister` refuses a platform the column would refuse anyway, and it
 * used to do so from a literal typed out beside the migration's own list. That
 * is the S25 shape, one enumeration stated twice; `vocabulary_twin.test.js`
 * now holds this array to the replayed `devices.platform` column.
 */
var DEVICE_PLATFORMS = ["android", "desktop", "camera", "other"]

/** What a device that names no platform is recorded as. One of the above. */
var DEFAULT_PLATFORM = "other"

/**
 * A code, from a wordlist and a random-integer source.
 *
 * @param {string[]} words the wordlist
 * @param {(n:number)=>number} randomInt returns 0 <= i < n
 */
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

/** A submitted code, in the one shape a lookup may use. */
function normalizeCode(value) {
  return String(value == null ? "" : value)
    .trim()
    .toLowerCase()
    .replace(/\s+/g, CODE_SEPARATOR)
}

/**
 * Why this mint request may not be served. Empty is the pass.
 *
 * `ownedScopes` is the set of scope ids the CALLER owns, read by the wired
 * half. The rule is the transactional one from 6.4.14: reject unless the caller
 * owns every named scope. It is checked before anything is created, so a
 * request that names one scope too many creates no user and no invite.
 *
 * @param {object} body
 * @param {string[]} ownedScopes
 * @returns {string[]}
 */
function decideInvite(body, ownedScopes) {
  var v = body && typeof body === "object" && !Array.isArray(body) ? body : {}
  var owned = Array.isArray(ownedScopes) ? ownedScopes : []
  var errors = []
  var email = String(v.email || "").trim()
  if (!email || email.indexOf("@") < 1) {
    errors.push("invite: email is required")
  }
  var home = String(v.home_scope || "").trim()
  if (!home) errors.push("invite: home_scope is required")
  var granted = v.granted_scopes
  if (granted != null && !Array.isArray(granted)) {
    errors.push("invite: granted_scopes must be a list of scope ids")
    granted = []
  }
  granted = Array.isArray(granted) ? granted : []
  var named = []
  var i
  if (home) named.push(home)
  for (i = 0; i < granted.length; i++) {
    var id = String(granted[i] || "").trim()
    if (id && named.indexOf(id) < 0) named.push(id)
  }
  for (i = 0; i < named.length; i++) {
    if (owned.indexOf(named[i]) < 0) {
      errors.push("invite: the caller does not own scope " + named[i])
    }
  }
  return errors
}

/**
 * Why this register request may not be served. Empty is the pass.
 *
 * It checks `redeemed` and nothing else about the invite - no expiry, because
 * D25 removes it, and no scope check, because 7.5 forbids the route from acting
 * on `home_scope` or `granted_scopes`.
 *
 * @param {object} body
 * @param {object|null} invite the invites row the code resolved to, or null
 * @returns {string[]}
 */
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

/** The `devices` row a redeemed invite creates. The route saves it. */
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

module.exports = {
  CODE_WORDS: CODE_WORDS,
  CODE_SEPARATOR: CODE_SEPARATOR,
  DEVICE_PLATFORMS: DEVICE_PLATFORMS,
  DEFAULT_PLATFORM: DEFAULT_PLATFORM,
  mintCode: mintCode,
  normalizeCode: normalizeCode,
  decideInvite: decideInvite,
  decideRegister: decideRegister,
  deviceBodyFor: deviceBodyFor,
}
