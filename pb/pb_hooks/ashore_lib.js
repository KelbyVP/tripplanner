/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure ashore-window helpers (Brief 12).
 * No database, no network, no clock, no PocketBase types.
 *
 * K4: one parse. `parseShipTime` is re-exported from timeline_lib by identity,
 * never re-declared here, so the zero-padded HH:MM regex lives in exactly one
 * file. The require is at module top level (the lib-to-lib form of
 * caption_lib.js:7 and artwork_prompt_lib.js:8-9) because a lazy require inside
 * a function body would hand back a different function object.
 *
 * There is deliberately no `hasWindow`. K19 forbids any server path from
 * requiring a pair, so nothing here could ever call it; an export with no
 * reader is the C46 shape, and `tests/ashore/lib.test.js` now fails on one.
 * Both bounds parsing is the client's question (K5/K6), answered there by
 * `AshoreWindow::format` returning empty - which is why that has no `hasWindow`
 * either.
 */

var timeline = require("./timeline_lib.js")

/** Migration 013 field order. Drives the message order in validateDayAshore. */
var ASHORE_TIME_FIELDS = ["arrival", "gangway_open", "all_aboard"]
var ASHORE_MINUTE_FIELDS = [
  "tender_out_min",
  "tender_back_min",
  "gangway_queue_min",
]

/** Absent or empty is never an error (K19). `false` is a value, not a blank. */
function isBlank(v) {
  return v == null || String(v).trim() === ""
}

/** A duration is a finite number >= 0 with no upper bound. A boolean is not one. */
function isNonNegativeNumber(v) {
  if (typeof v === "boolean") return false
  var n = Number(v)
  return isFinite(n) && n >= 0
}

/**
 * Field-shape validation for the seven `days` call-time columns (K19).
 * Never requires a pair: an incomplete port row is legal on the server and the
 * client is what hides it (K5/K6).
 *
 * @param {object} values plain values bag, never a PocketBase record
 * @returns {string[]} messages in migration field order, [] when the row is fine
 */
function validateDayAshore(values) {
  var v = values && typeof values === "object" ? values : {}
  var errors = []
  var i
  for (i = 0; i < ASHORE_TIME_FIELDS.length; i++) {
    var tf = ASHORE_TIME_FIELDS[i]
    if (isBlank(v[tf])) continue
    if (timeline.parseShipTime(v[tf]) === null) {
      errors.push("days." + tf + " must be HH:MM")
    }
  }
  if (!isBlank(v.tender) && typeof v.tender !== "boolean") {
    errors.push("days.tender must be a boolean")
  }
  for (i = 0; i < ASHORE_MINUTE_FIELDS.length; i++) {
    var mf = ASHORE_MINUTE_FIELDS[i]
    if (isBlank(v[mf])) continue
    if (!isNonNegativeNumber(v[mf])) {
      errors.push("days." + mf + " must be a number >= 0")
    }
  }
  return errors
}

/**
 * The canonical STORED form of the three clock columns.
 *
 * Validation trims (parseShipTime, timeline_lib.js:33) and migration 013 puts
 * no pattern on the columns, so a PATCH of `days.all_aboard = " 16:30"` - a
 * paste with a leading space - is a 200, and " 16:30" is what the wire hands
 * back for ever. The client then has two readers of one legal value and they
 * disagree: the diary path trims and paints the gangway-close row red, while
 * TimeDomain::parseShipHhmm is strict and no-trim, so the leave-by chip
 * vanishes on the very day the diary is warning about that deadline.
 *
 * The root cause is here, not there: a value the server accepted after
 * trimming must be the value the server stores. Trimming is not RESCUING -
 * " 8:00 " normalizes to "8:00" and validateDayAshore still answers with the
 * 400, so the padding rule is untouched.
 *
 * Pure: it names what must change and writes nothing. The wired half
 * (after_write_lib.assertDayAshore) does the record.set.
 *
 * @param {object} values plain values bag, never a PocketBase record
 * @returns {object} only the fields whose stored value must change
 */
function normalizeDayAshore(values) {
  var v = values && typeof values === "object" ? values : {}
  var out = {}
  for (var i = 0; i < ASHORE_TIME_FIELDS.length; i++) {
    var f = ASHORE_TIME_FIELDS[i]
    if (isBlank(v[f])) continue // a blank column is a day nobody goes ashore on
    var trimmed = String(v[f]).trim()
    if (trimmed !== v[f]) out[f] = trimmed
  }
  return out
}

module.exports = {
  ASHORE_TIME_FIELDS: ASHORE_TIME_FIELDS,
  ASHORE_MINUTE_FIELDS: ASHORE_MINUTE_FIELDS,
  parseShipTime: timeline.parseShipTime,
  normalizeDayAshore: normalizeDayAshore,
  validateDayAshore: validateDayAshore,
}
