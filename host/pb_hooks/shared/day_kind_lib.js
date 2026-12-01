/**
 * What a day kind MEANS. TDD Phase G steps G.1, G.2 and G.6; gap C43.
 *
 * Six hook libraries hard-coded cruise vocabulary - `kind === "port"`,
 * `kind !== "port" && kind !== "disembark"`, `kind === "sea"` - so a road trip
 * whose days are `drive` and `rest` fell through every one of them silently: no
 * cash plan, no country requirement, no place line. The name of a kind is not a
 * behavior, and `product-spec.md` 3.1 says so as a corollary to I3: a new trip
 * kind is a pack row, never a new branch.
 *
 * The three flags on a `day_kind_flags` row are the whole vocabulary a feature
 * may read:
 *
 *   is_moving                the day is spent in the conveyance, so it gets
 *                            travel-time treatment rather than a place plan.
 *                            A sea day and a driving day are moving; a port
 *                            call, a rest day, embarkation and disembarkation
 *                            are not.
 *   has_departure_deadline   the day runs a countdown back to the conveyance
 *                            (product-spec 6.4). All-aboard on a cruise.
 *   spends_local_cash        the day enters the cash plan (6.3).
 *
 * An undeclared kind reads as no flags at all. That is not a fallback anyone
 * relies on: `host/tests/schema/vocabulary_twin.test.js` holds `day_kinds`
 * equal to the `days.kind` column in BOTH directions and `day_kind_flags` total
 * over `day_kinds`, so a kind a row can actually hold always has a row here.
 * The zero answer exists so a malformed row cannot invent a deadline.
 */
var vocab = require("../vocabulary_pack.js")

function pack() {
  return vocab
}

/** Every day kind the vocabulary declares. */
function dayKinds() {
  return pack().day_kinds.slice()
}

/**
 * The flag row for one kind, or null.
 * @param {string} kind days.kind
 */
function flagsFor(kind) {
  var key = String(kind == null ? "" : kind)
  var table = pack().day_kind_flags || {}
  return Object.prototype.hasOwnProperty.call(table, key) ? table[key] : null
}

function flag(kind, name) {
  var row = flagsFor(kind)
  return !!(row && row[name] === true)
}

/** The day is spent in the conveyance. */
function isMoving(kind) {
  return flag(kind, "is_moving")
}

/** The day runs a countdown back to the conveyance. */
function hasDepartureDeadline(kind) {
  return flag(kind, "has_departure_deadline")
}

/** The day enters the cash plan. */
function spendsLocalCash(kind) {
  return flag(kind, "spends_local_cash")
}

/**
 * The day sits at a named place, so a country belongs on it.
 *
 * The complement of `is_moving` rather than a fourth flag: a day is either in
 * the conveyance or at a place, and two flags for one either/or would be two
 * authors of one fact and could disagree.
 */
function staysAtAPlace(kind) {
  var row = flagsFor(kind)
  return !!row && row.is_moving !== true
}

/**
 * The day kind that fills a hole in a trip's calendar.
 *
 * `expandCalendar` wrote `kind: "sea"` for every trip there could ever be
 * (C43), so a road trip with a missing date grew a sea day inland. Which kind
 * fills a gap is a property of the TRIP kind, so it is a `trip_kind_defaults`
 * row; an unrecognised trip type reads the pack's `default_trip_kind` rather
 * than inventing one.
 *
 * @param {string} tripType trips.type
 */
function gapKindFor(tripType) {
  var vocab = pack()
  var table = vocab.trip_kind_defaults || {}
  var key = String(tripType == null ? "" : tripType)
  var row = Object.prototype.hasOwnProperty.call(table, key)
    ? table[key]
    : table[vocab.default_trip_kind]
  return row.gap_day_kind
}

/** Display label for a kind, or "" when the vocabulary does not declare it. */
function labelOf(kind) {
  var row = flagsFor(kind)
  return row && typeof row.label === "string" ? row.label : ""
}

module.exports = {
  dayKinds: dayKinds,
  flagsFor: flagsFor,
  gapKindFor: gapKindFor,
  isMoving: isMoving,
  hasDepartureDeadline: hasDepartureDeadline,
  spendsLocalCash: spendsLocalCash,
  staysAtAPlace: staysAtAPlace,
  labelOf: labelOf,
}
