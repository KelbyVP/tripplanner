/// <reference path="../../pb_data/types.d.ts" />
/**
 * Pure check-in decisions (Brief 14).
 * No database, no network, no clock, no PocketBase types, no `app`.
 *
 * Brief 14 K3 splits the `checkins` check in two, because the two halves need
 * two different events:
 *
 *   Half A  decideCheckinRefs   the SECURITY half. Trip, scope, day, traveler,
 *                               email and status. Its wired body is
 *                               after_write_lib.assertCheckinRefs, routed from
 *                               catalog.AFTER_WRITE by dispatch/after_write.js,
 *                               so it runs on the MODEL hook and an app.save()
 *                               from a tool or another hook is checked too
 *                               (C1/C24).
 *
 *   Half B  decideCheckinBody   the body-key guard. It reads the raw request
 *                               body, which a model hook does not have:
 *                               core.RecordEvent carries app, context, record
 *                               and type and nothing else. Its wired body is
 *                               dispatch/request_body.js, called from the
 *                               request half of denorm.pb.js.
 *
 * Half B is a GUARD, not the defence. The defence is K5: migration 016 gives
 * `checkins` no coordinate, line, name or ship-time column, so there is nothing
 * for a position-shaped key to land in even when the guard is bypassed. The
 * guard exists so a client that tries fails loudly instead of silently having
 * its key dropped.
 */

/** K7. The whole enum, in the order the vocabulary pack declares it. */
var CHECKIN_STATUSES = require("../vocabulary_pack.js").checkin_statuses

/**
 * The artwork/caption render account (tools/seed-artwork-client-lib.mjs
 * DEFAULT_ARTWORK_EMAIL). It is a member and an editor of Scope A, so T2's
 * create rule admits it and nothing but this test keeps a service login out of
 * the group card. Duplicated as a literal because a hook cannot import an .mjs;
 * tests/checkin/lib.test.js pins the two together.
 */
var SERVICE_ACCOUNT_EMAIL = "artwork-client@tripplanner.local"

/**
 * Body keys that describe a position. Exact names, never a substring test: a
 * substring rule turns `slack_minutes`-adjacent words such as `later`,
 * `collation` and `pointer` into 400s, and a rule that fires on innocent keys
 * gets relaxed rather than fixed.
 */
var POSITION_BODY_KEYS = [
  "lat",
  "latitude",
  "lon",
  "lng",
  "long",
  "longitude",
  "coord",
  "coords",
  "coordinate",
  "coordinates",
  "geo",
  "geopoint",
  "geolocation",
  "gps",
  "location",
  "position",
  "point",
  "altitude",
  "accuracy",
  "heading",
  "bearing",
]

function text(v) {
  if (v == null) return ""
  return String(v).trim()
}

/**
 * Half A. Everything this needs has already been read off the database by the
 * caller, so the rule table itself touches nothing.
 *
 * @param {object} facts
 *   status               the select value as written
 *   tripId               checkins.trip
 *   scopeTripId          scopes.trip of checkins.scope
 *   hasDay               whether checkins.day is set
 *   dayTripId            days.trip of checkins.day
 *   authorEmail          users.email of checkins.created_by
 *   authorHasTravelerRow whether a travelers row names that user
 *   authorIsScopeMember  whether that user is in scopes.members
 * @returns {string[]} messages in field order; [] when the row is legal
 */
function decideCheckinRefs(facts) {
  var f = facts && typeof facts === "object" ? facts : {}
  var errors = []

  if (CHECKIN_STATUSES.indexOf(text(f.status)) < 0) {
    errors.push("checkins.status must be one of " + CHECKIN_STATUSES.join(", "))
  }

  var tripId = text(f.tripId)
  if (!tripId) {
    // With no trip there is nothing to compare a scope or a day against, so
    // the two rules below would report a mismatch that is really this one.
    errors.push("checkins.trip is required")
  } else {
    if (text(f.scopeTripId) !== tripId) {
      errors.push("checkins.trip must be the trip its scope belongs to")
    }
    if (f.hasDay && text(f.dayTripId) !== tripId) {
      errors.push("checkins.day must belong to checkins.trip")
    }
  }

  if (!f.authorIsScopeMember) {
    errors.push("checkins author must be a member of the check-in scope")
  }
  if (text(f.authorEmail).toLowerCase() === SERVICE_ACCOUNT_EMAIL) {
    errors.push("checkins may not be written by the artwork-client service account")
  }
  if (!f.authorHasTravelerRow) {
    errors.push("checkins author must have a travelers row")
  }

  return errors
}

/**
 * Half B. Refuse a position-shaped key in the raw request body.
 *
 * @param {object} body the parsed request body, or anything else
 * @returns {string[]} one message per offending key, in body order
 */
function decideCheckinBody(body) {
  if (!body || typeof body !== "object" || Array.isArray(body)) return []
  var errors = []
  var keys = Object.keys(body)
  for (var i = 0; i < keys.length; i++) {
    if (POSITION_BODY_KEYS.indexOf(String(keys[i]).toLowerCase()) >= 0) {
      errors.push("checkins rejects position-shaped body key '" + keys[i] + "'")
    }
  }
  return errors
}

module.exports = {
  CHECKIN_STATUSES: CHECKIN_STATUSES,
  SERVICE_ACCOUNT_EMAIL: SERVICE_ACCOUNT_EMAIL,
  POSITION_BODY_KEYS: POSITION_BODY_KEYS,
  decideCheckinRefs: decideCheckinRefs,
  decideCheckinBody: decideCheckinBody,
}
