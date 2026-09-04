/**
 * The deterministic walk provider: an adapter over host/tools/walk-geo-lib.mjs.
 *
 * It answers the same five fields every walk provider answers, and it holds no
 * arithmetic and no constants of its own - the derivation is in walk-geo-lib,
 * the numbers and the coordinates are in the curated method pack. What is here
 * is the binding: which curated method this provider speaks for, and how a
 * derivation becomes a provider answer.
 *
 * IT IGNORES `prompt` AND `seed`, DELIBERATELY
 * --------------------------------------------
 * `prompt` is a question written for a language model; parsing a port back out
 * of that sentence would make the answer depend on prose. The port arrives as
 * data instead: the worker merges the row's own `place_name` and `country`
 * columns into the params bag it already passes, so the contract
 * `generate({prompt, seed, params})` does not widen.
 *
 * `seed` has no part in a derivation. tests/walk/geodesic.test.js drives the
 * same port at two seeds and requires the identical object back - a
 * deterministic provider whose answer moved with the seed would be lying about
 * what it is, which is exactly the defect that retired the model.
 *
 * `model_id` records the METHOD, not a model: "geodesic/<method name>". A later
 * reader has to be able to tell what produced a number, and no model produced
 * this one.
 */
import { methodPack } from "../walk-hooks.mjs"
import { deriveWalk } from "../walk-geo-lib.mjs"

export const PROVIDER_ID = "geodesic"

/** The curated method this provider speaks for. `params.method` overrides it. */
export const METHOD_NAME = "pier-to-centre-geo-2026.08"

export function modelIdOf(methodName) {
  return PROVIDER_ID + "/" + methodName
}

/**
 * @param {object} input {prompt, seed, params} - prompt and seed are ignored
 * @param {object} pack the method pack, injected by tests; the shipped twin otherwise
 */
export async function generate(input, pack) {
  const opts = input || {}
  const params = opts.params || {}
  const usedPack = pack || methodPack
  const methodName = params.method || METHOD_NAME
  const derived = deriveWalk({
    pack: usedPack,
    method_name: methodName,
    country: params.country,
    place_name: params.place_name,
  })
  // A named error, never a default and never a guessed distance: the worker
  // writes it to the row's `error` column and the port stays unanswered.
  if (!derived.ok) return { error: derived.error }
  const berth = derived.berth
  const c = derived.constants
  return {
    walk_min: derived.walk_min,
    taxi_min: derived.taxi_min,
    basis: derived.basis,
    model_id: modelIdOf(methodName),
    // Everything the number was derived from, so params_json is enough to redo
    // the arithmetic without the pack in hand.
    params: {
      method: methodName,
      pack_version: usedPack.pack_version,
      place_name: berth.place_name,
      country: berth.country,
      berth_label: berth.berth_label,
      berth_lat: berth.berth_lat,
      berth_lon: berth.berth_lon,
      centre_label: berth.centre_label,
      centre_lat: berth.centre_lat,
      centre_lon: berth.centre_lon,
      // The curator's judgement about the berth position itself, carried onto
      // the row rather than left in the pack. It is in the basis too, because
      // that is the field the review CLI prints.
      confidence: berth.confidence,
      // Echoed as derived, at the pack's own km_decimals. The `3` that used to
      // sit here was a second precision, chosen in a provider body, disagreeing
      // with the two places the basis sentence prints - so params_json and the
      // basis could state two different distances for one walk.
      great_circle_km: derived.km,
      route_km: derived.route_km,
      route_factor: c.route_factor,
      walk_speed_kmh: c.walk_speed_kmh,
      taxi_speed_kmh: c.taxi_speed_kmh,
      taxi_overhead_min: c.taxi_overhead_min,
      tender_min: derived.tender_min,
    },
  }
}
