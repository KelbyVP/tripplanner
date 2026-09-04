/**
 * The pier-to-town derivation: geometry, not language.
 *
 * WHY THIS IS NOT A MODEL
 * -----------------------
 * The first nine walk rows came from a local language model. The same Halifax
 * question at another seed answered 67 walk / 15 taxi against 25/10, six of
 * nine taxi answers were exactly 5, and the `basis` sentences named streets
 * rather than routes. A 2.7x swing from the seed alone is text generation, not
 * distance estimation, and a basis written after the number is narration.
 *
 * Walking time from a berth to a town centre is two coordinates, a detour
 * factor and a pace. That is arithmetic, so it is done here, once, in the open,
 * and the answer carries its own derivation in `basis`.
 *
 * WHY THERE IS NO NUMBER IN THIS FILE
 * -----------------------------------
 * Every constant - the earth's radius, the walking pace, the route factor, the
 * taxi speed, the rank overhead, the tender policy - and every coordinate lives
 * in kit/data/walk_methods/packs/<version>.json, twinned into
 * host/pb_hooks/walk_method_pack.js and gated by Assert-PackTwin. A number in a
 * provider body is a number nobody reviewed; a number in the pack is versioned,
 * hashed, and stamped onto the row as `method_version`.
 *
 * This module is pure: no pack loading, no network, no clock, no randomness. It
 * is handed a pack and answers `{ok: true, ...}` or `{ok: false, error}`. It
 * never falls back to a guessed distance, because a plausible wrong number is
 * the failure mode this whole method exists to remove.
 */

/** Degrees to radians. The one conversion the great-circle formula needs. */
export function toRadians(degrees) {
  return (Number(degrees) * Math.PI) / 180
}

/**
 * Great-circle kilometres between two `{lat, lon}` points on a sphere of
 * `radiusKm`.
 *
 * Haversine rather than the spherical law of cosines: these are sub-kilometre
 * separations, where the cosine form loses precision to floating point. The
 * radius is an argument because it is pack data (WGS-84 mean radius), not a
 * constant this file gets to choose.
 */
export function haversineKm(from, to, radiusKm) {
  const a = from || {}
  const b = to || {}
  const lat1 = toRadians(a.lat)
  const lat2 = toRadians(b.lat)
  const dLat = toRadians(Number(b.lat) - Number(a.lat))
  const dLon = toRadians(Number(b.lon) - Number(a.lon))
  const h =
    Math.sin(dLat / 2) * Math.sin(dLat / 2) +
    Math.cos(lat1) * Math.cos(lat2) * Math.sin(dLon / 2) * Math.sin(dLon / 2)
  return 2 * Number(radiusKm) * Math.asin(Math.min(1, Math.sqrt(h)))
}

/**
 * Whole minutes to cover `km` at `kmh`, rounded the way the pack says: up.
 *
 * Ceil, never nearest. A traveler cannot arrive at 24.4 minutes, and the leg
 * this number feeds is a leave-by time - rounding down would hand back minutes
 * the walk actually takes.
 */
export function minutesFor(km, kmh) {
  return Math.ceil((Number(km) / Number(kmh)) * 60)
}

/** `value` rounded to `places`, as a number rather than a string. */
export function roundTo(value, places) {
  return Number(Number(value).toFixed(places))
}

/**
 * The berth row for one port, matched on BOTH halves of the key, verbatim.
 *
 * The subject key is country-then-port (catalog.js WALK_OF.days), and the seed
 * writes `place_name` and `country` as literal strings, so the table is keyed on
 * exactly those two strings with no normalizing, no case folding and no
 * trimming. A near match is not a match: "halifax" resolving to Halifax would
 * be the same guess-a-plausible-answer behaviour in a different coat.
 */
export function findBerth(berths, country, portName) {
  const ports = (berths && berths.ports) || []
  for (let i = 0; i < ports.length; i++) {
    const row = ports[i]
    if (row.country === String(country) && row.place_name === String(portName)) {
      return row
    }
  }
  return null
}

/**
 * The derivation as a sentence a reviewer can check without reading any code.
 *
 * Both ends named, the great-circle distance, the route factor that turns it
 * into a walked distance, the pace, and the two minute counts that fall out.
 * Every number a reviewer would need to redo the arithmetic is in it.
 *
 * IT MUST RECONCILE, LEG BY LEG
 * -----------------------------
 * `walk_min` and `taxi_min` here are the PACE minutes - what the distance and
 * the speed alone give. The tender allowance is stated as its own addition,
 * with the totals it produces, rather than folded into the two numbers the
 * sentence attributes to the pace. Folding it in made the sentence unredoable:
 * a stored "walk at 4.5 km/h = 32 min" over 1.45 km recomputes to 20, so a
 * reviewer could not tell whether the allowance was already counted or still
 * owed. The totals are computed here, from the same two numbers the sentence
 * prints, so the sentence and the stored minutes cannot disagree.
 *
 * The distances are printed at `constants.km_decimals` places because that is
 * the precision `deriveWalk` CARRIES, not because the sentence rounds them. It
 * used to round them: the great circle and the route distance were two
 * independently rounded views of one full-precision product, and four of the
 * nine Escape ports printed a pair that does not multiply out - Ponta Delgada
 * "0.60 km x route factor 1.3 = 0.79 km", Madeira the same 0.60 to 0.77, Ibiza
 * 1.54 to 2.01, Palma 2.19 to 2.84. Every minute count was still right, which
 * is what made it worth fixing at the source: a reviewer who redoes the
 * multiply and gets a number the sentence does not contain has to decide
 * whether to trust the sentence or their own arithmetic, and this method exists
 * so that question never comes up.
 *
 * `confidence` is the berth row's, and it is appended whenever it is anything
 * but high. `basis` is the only field the review CLI prints
 * (walk-review-lib.mjs formatWalkRow), so a confidence that stayed in the pack
 * or in params_json would never reach the person approving the number - and
 * where along an 860 m quay a ship lies is worth a +/-15 minute swing on a
 * long walk, with contingency.walk at 0 to cushion it.
 */
export function formatBasis(input) {
  const i = input || {}
  const c = i.constants || {}
  const tenderMin = Number(i.tender_min) || 0
  const tender =
    tenderMin > 0
      ? "; tender allowance +" +
        tenderMin +
        " min on both legs = " +
        (i.walk_min + tenderMin) +
        " min walk / " +
        (i.taxi_min + tenderMin) +
        " min taxi"
      : ""
  const confidence =
    i.confidence && i.confidence !== "high"
      ? "; berth position confidence: " + i.confidence
      : ""
  return (
    i.berth_label +
    " -> " +
    i.centre_label +
    ": great-circle " +
    Number(i.km).toFixed(c.km_decimals) +
    " km x route factor " +
    c.route_factor +
    " = " +
    Number(i.route_km).toFixed(c.km_decimals) +
    " km; walk at " +
    c.walk_speed_kmh +
    " km/h = " +
    i.walk_min +
    " min; taxi at " +
    c.taxi_speed_kmh +
    " km/h plus " +
    c.taxi_overhead_min +
    " min at the rank = " +
    i.taxi_min +
    " min" +
    tender +
    confidence +
    "."
  )
}

function failed(error) {
  return { ok: false, error: error }
}

/**
 * The tender decision is the pack's, not this file's.
 *
 * A tender call adds queue time that is a ship-operations number - how many
 * tenders are in the water, how many passengers are ashore, what hour it is -
 * none of which geometry holds. So the pack either curates an allowance, and it
 * is added to both legs, or it does not, and the port fails closed. Defaulting
 * to a made-up allowance would put back the unsourced minute count this method
 * replaces.
 */
function tenderMinutes(row, constants, packVersion) {
  if (!row.tender) return { ok: true, minutes: 0 }
  const allowance = constants.tender_allowance_min
  // At least one minute, never zero. A zero allowance would derive a tender
  // port whose basis reads exactly like a docked pier's - the crossing counted
  // as taking no time - which is the same unsourced minute count in reverse.
  if (
    constants.tender_policy === "allowance" &&
    typeof allowance === "number" &&
    isFinite(allowance) &&
    allowance >= 1
  ) {
    return { ok: true, minutes: allowance }
  }
  return failed(
    'port "' +
      row.place_name +
      '" is a tender port and walk pack ' +
      packVersion +
      " curates no tender allowance (tender_policy " +
      JSON.stringify(constants.tender_policy) +
      "); it is excluded rather than guessed"
  )
}

/**
 * Minutes for one port, or a named error.
 *
 * @param {object} input pack, method_name, country, place_name
 * @returns {object} {ok:true, walk_min, taxi_min, basis, km, route_km,
 *                    tender_min, berth} | {ok:false, error}
 */
export function deriveWalk(input) {
  const i = input || {}
  const pack = i.pack
  if (!pack || typeof pack !== "object" || !pack.methods) {
    return failed("walk method pack is missing")
  }
  const methodName = String(i.method_name)
  const method = pack.methods[methodName]
  if (!method) return failed("unknown walk method: " + methodName)
  const constants = method.constants
  if (!constants || typeof constants !== "object") {
    return failed("walk method " + methodName + " carries no constants block")
  }
  const country = i.country == null ? "" : String(i.country)
  const portName = i.place_name == null ? "" : String(i.place_name)
  if (country === "" || portName === "") {
    return failed("walk geodesic needs a place_name and a country, and was given neither")
  }
  const row = findBerth(pack.berths, country, portName)
  if (!row) {
    return failed(
      'no berth coordinates for port "' +
        portName +
        '" in country "' +
        country +
        '" (walk pack ' +
        pack.pack_version +
        ")"
    )
  }
  const tender = tenderMinutes(row, constants, pack.pack_version)
  if (!tender.ok) return tender

  // Rounded ONCE, here, where the great circle stops being a float and becomes
  // the number a person reviews. Everything downstream - the route distance,
  // both minute counts, the basis sentence, params_json - is derived from this
  // value, so the sentence a reviewer redoes is the arithmetic that ran.
  const km = roundTo(
    haversineKm(
      { lat: row.berth_lat, lon: row.berth_lon },
      { lat: row.centre_lat, lon: row.centre_lon },
      constants.earth_radius_km
    ),
    constants.km_decimals
  )
  const routeKm = roundTo(km * constants.route_factor, constants.km_decimals)
  // The PACE legs, before any allowance. formatBasis prints these and states
  // the allowance as its own addition, so the sentence redoes to itself.
  const paceWalkMin = minutesFor(routeKm, constants.walk_speed_kmh)
  const paceTaxiMin = minutesFor(routeKm, constants.taxi_speed_kmh) + constants.taxi_overhead_min
  const walkMin = paceWalkMin + tender.minutes
  const taxiMin = paceTaxiMin + tender.minutes
  return {
    ok: true,
    walk_min: walkMin,
    taxi_min: taxiMin,
    km: km,
    route_km: routeKm,
    tender_min: tender.minutes,
    berth: row,
    constants: constants,
    basis: formatBasis({
      berth_label: row.berth_label,
      centre_label: row.centre_label,
      km: km,
      route_km: routeKm,
      walk_min: paceWalkMin,
      taxi_min: paceTaxiMin,
      constants: constants,
      tender_min: tender.minutes,
      confidence: row.confidence,
    }),
  }
}
