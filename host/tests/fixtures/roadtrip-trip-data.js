/**
 * The road-trip fixture. TDD Phase G step G.7.
 *
 * The Escape sailing is the build target and stays the build target
 * (product-spec.md 9.7). This calendar exists for one reason: to be a trip the
 * cruise vocabulary cannot describe, so the libraries have to read the packs
 * rather than the words. Every day of it is `drive` or `rest`, it has no port,
 * no ship, no all-aboard and no sea, and until Phase G every one of those days
 * fell through `kind === "port"`, `kind !== "port" && kind !== "disembark"` and
 * `kind === "sea"` in silence (C43).
 *
 * It is deliberately small. Its job is coverage of the SHAPE, not a second
 * seventeen-day itinerary to maintain beside the first: six days, two
 * countries, one country-crossing, one two-day driving run and one rest day,
 * which is the least that exercises the cash map, the country requirement, the
 * passage run and the occasion templates at once.
 *
 * Every field name and every enumeration value here is checked against the
 * replayed migrations by `host/tests/roadtrip/pipeline.test.js`, so a value the
 * schema cannot hold fails rather than passing as a fixture nobody compared.
 */

/** trips.type for this fixture. A row of the `trip_kinds` vocabulary. */
export const ROADTRIP_TYPE = "road"

export const ROADTRIP_START = "2027-05-10"
export const ROADTRIP_END = "2027-05-15"

/**
 * Six days: two driving days into Canada, a rest day, two driving days back,
 * and a last driving day.
 *
 * `place_name` on a moving day is not a port and never was - it is the road you
 * are on, which is what `is_moving` makes the code say out loud. The column is
 * renamed by step G.4; the fixture uses the name the column has.
 */
export const ROADTRIP_DAY_DEFS = [
  { date: "2027-05-10", kind: "drive", place_name: "I-90 west", country: "USA", currency: "USD" },
  { date: "2027-05-11", kind: "drive", place_name: "I-90 west", country: "USA", currency: "USD" },
  { date: "2027-05-12", kind: "rest", place_name: "Bozeman", country: "USA", currency: "USD" },
  { date: "2027-05-13", kind: "drive", place_name: "Highway 3", country: "Canada", currency: "CAD" },
  { date: "2027-05-14", kind: "rest", place_name: "Banff", country: "Canada", currency: "CAD" },
  { date: "2027-05-15", kind: "drive", place_name: "Highway 1", country: "Canada", currency: "CAD" },
]

/**
 * The trip row. No `ship`: the vehicle belongs to the segment (product-spec 3.1)
 * and step G.5 moves it there. A road trip has no reservation either.
 */
export const ROADTRIP_TRIP = {
  type: ROADTRIP_TYPE,
  name: "Two weeks west - Chicago to Banff",
  start: ROADTRIP_START,
  end: ROADTRIP_END,
}

/**
 * One segment, kind `drive`. The cruise fixture's is kind `sail`.
 *
 * It names its vehicle. K-12 made `segments.vehicle_name` the column the
 * journal's vehicle token reads - per day, from the segment that spans the
 * day's date - and this row is the only non-cruise conveyance in the
 * repository. Without a name it resolved to empty on every one of this trip's
 * days, so the one fixture that exists to prove the app is not cruise-only
 * produced the exact blank K-12 exists to close, and said nothing about it
 * because the column is optional.
 *
 * `operator` is not that name and does not stand in for it: the operator is
 * who runs the conveyance, the vehicle name is which one it is (product spec
 * 3.1 - the ship, the flight, or the car). The span covers every day of
 * ROADTRIP_DAY_DEFS, because the covering rule names nothing outside it.
 */
export const ROADTRIP_SEGMENT = {
  kind: "drive",
  start: ROADTRIP_START,
  end: ROADTRIP_END,
  operator: "Own car",
  vehicle_name: "Silver Outback",
}

/**
 * Two places, neither of them a port. `stop` and `city` are `place_kinds` rows
 * that the Escape fixture never uses, so this is the only thing in the suite
 * that proves the column holds more than "port".
 */
export const ROADTRIP_PLACES = [
  { name: "Bozeman", country: "USA", type: "city" },
  { name: "Banff townsite", country: "Canada", type: "stop" },
]
