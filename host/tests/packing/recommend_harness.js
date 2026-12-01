/**
 * Shared require + planA for recommendPacking stage tests.
 */
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import { toyInput, TOY_DAYS } from "./toy_fixture.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
export const packing = require(join(root, "host/pb_hooks/packing/packing_lib.js"))
export const stages = require(join(root, "host/pb_hooks/packing/packing_stages.js"))
export const helpers = require(join(root, "host/pb_hooks/packing_helpers.js"))

export function planA(input) {
  return packing.recommendPacking(input).plans[0]
}

export function travelerState(overrides, climate) {
  const input = toyInput(overrides)
  const pack = helpers.loadClimatePack(input.climatePack)
  const nights = helpers.nightsOfTrip(input.trip)
  return stages.prepareTravelerState(
    input,
    "toy-A",
    pack,
    climate || { t_high_c_max: 26, t_low_c_min: 8 },
    nights
  )
}

export const EVENING_GALA = [
  {
    day: "d1",
    kind: "dinner",
    start: "18:30",
    label: "Gala",
    dress_code: "evening",
    exposure: "indoor",
    activity_level: "low",
  },
]

export const NARROW_PACK = {
  pack_version: "x",
  default_band: {
    t_low_c: 18,
    t_high_c: 22,
    precip_likely: false,
    port_tags: [],
  },
  by_date: {
    "2026-09-01": {
      t_low_c: 18,
      t_high_c: 22,
      precip_likely: false,
      port_tags: [],
    },
  },
  by_kind: {},
}

export const WIDE_PACK = {
  pack_version: "x",
  default_band: {
    t_low_c: 5,
    t_high_c: 30,
    precip_likely: false,
    port_tags: [],
  },
  by_date: {
    "2026-09-01": {
      t_low_c: 5,
      t_high_c: 30,
      precip_likely: false,
      port_tags: [],
    },
  },
  by_kind: {},
}

export const JACKET = {
  id: "i-jk",
  traveler: "toy-A",
  category: "jacket",
  name: "Navy blazer",
  state: "owned",
  attributes: { color_family: "navy", formality: 3, layer: "outer", warmth: 3 },
}

export const CASUAL_TEE = {
  id: "i-tee",
  traveler: "toy-A",
  category: "top",
  name: "Casual tee",
  state: "owned",
  attributes: { color_family: "white", formality: 1, layer: "base", warmth: 1 },
}

export function galaKey() {
  return helpers.occasionNaturalKey(EVENING_GALA[0], TOY_DAYS[0])
}
