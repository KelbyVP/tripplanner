/**
 * Static data for the reference-trip seed (product-spec.md 9.7).
 * Seed engine: reference-trip.js
 * Brief 05: full Escape calendar 2026-09-26..2026-10-12 (17 days).
 */

export const PASSWORD = "TestPass-Escape-2026!"

/** Tiny 1x1 PNG for media file assertions. */
export const TINY_PNG = Buffer.from(
  "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==",
  "base64"
)

/** Production Escape reservation (Norwegian Escape NY->BCN). */
export const ESCAPE_RESERVATION = "65851725"

/** Production Escape entry party traveler keys (users table keys). Kelby+Jill only. */
export const ESCAPE_PARTY_KEYS = ["kelby", "jill"]

/** Locked nationality for Escape party travelers. */
export const ESCAPE_PARTY_NATIONALITY = "US"

/**
 * Production / alternate emails for Escape party keys.
 * Seed allowlist matches fixture USERS emails OR these aliases OR ESCAPE_PARTY_EMAILS env.
 * Real emails: kelbyvp@gmail.com / jillvp@hotmail.com. PB :8091 user.email should match
 * (do not invent silent alternate aliases — fix PB or set ESCAPE_PARTY_EMAILS).
 */
export const ESCAPE_PARTY_EMAIL_ALIASES = {
  kelby: ["kelbyvp@gmail.com"],
  jill: ["jillvp@hotmail.com"],
}

/**
 * Full Escape day calendar (Brief 05 K6/K7).
 * Port dates preserved from product fixture; sea gaps filled.
 * Do not shift first Schengen (Ponta Delgada 2026-10-04) without Kelby.
 */
export const DAY_DEFS = [
  { date: "2026-09-26", kind: "embark", place_name: "New York", country: "USA", currency: "USD" },
  { date: "2026-09-27", kind: "sea", place_name: "Atlantic", country: "", currency: "" },
  { date: "2026-09-28", kind: "port", place_name: "Halifax", country: "Canada", currency: "CAD" },
  { date: "2026-09-29", kind: "port", place_name: "Sydney NS", country: "Canada", currency: "CAD" },
  { date: "2026-09-30", kind: "sea", place_name: "Atlantic crossing", country: "", currency: "" },
  { date: "2026-10-01", kind: "sea", place_name: "Atlantic crossing", country: "", currency: "" },
  { date: "2026-10-02", kind: "sea", place_name: "Atlantic crossing", country: "", currency: "" },
  { date: "2026-10-03", kind: "sea", place_name: "Atlantic crossing", country: "", currency: "" },
  { date: "2026-10-04", kind: "port", place_name: "Ponta Delgada", country: "Portugal", currency: "EUR" },
  { date: "2026-10-05", kind: "sea", place_name: "", country: "", currency: "" },
  { date: "2026-10-06", kind: "port", place_name: "Madeira", country: "Portugal", currency: "EUR" },
  { date: "2026-10-07", kind: "port", place_name: "Gibraltar", country: "UK territory", currency: "GBP" },
  { date: "2026-10-08", kind: "port", place_name: "Motril", country: "Spain", currency: "EUR" },
  { date: "2026-10-09", kind: "port", place_name: "Melilla", country: "Spain", currency: "EUR" },
  { date: "2026-10-10", kind: "port", place_name: "Ibiza", country: "Spain", currency: "EUR" },
  { date: "2026-10-11", kind: "port", place_name: "Palma de Mallorca", country: "Spain", currency: "EUR" },
  { date: "2026-10-12", kind: "disembark", place_name: "Barcelona", country: "Spain", currency: "EUR" },
]

export const USERS = [
  { key: "kelby", email: "kelby@tripplanner.test", display: "Kelby" },
  { key: "jill", email: "jill@tripplanner.test", display: "Jill" },
  { key: "clint", email: "clint@tripplanner.test", display: "Clint" },
  { key: "dawnell", email: "dawnell@tripplanner.test", display: "Dawnell" },
  { key: "outsider", email: "outsider@tripplanner.test", display: "Outsider" },
]

function attrs(partial) {
  return Object.assign(
    {
      color_family: "navy",
      formality: 1,
      layer: "base",
      warmth: 1,
      waterproof: false,
      wet_ok: false,
      roles: [],
    },
    partial
  )
}

function staples(prefix, category, count, extra) {
  const out = []
  for (let i = 1; i <= count; i++) {
    out.push({
      category,
      name: prefix + " " + i,
      state: "owned",
      attributes: attrs(extra),
    })
  }
  return out
}

/** Canonical Escape wardrobe. ~28 owned items per couple traveler. */
export const ITEM_DEFS = {
  kelby: [
    { category: "top", name: "Navy polo", state: "owned", attributes: attrs({ color_family: "navy", formality: 1, layer: "base", warmth: 1 }) },
    { category: "shirt", name: "White oxford", state: "owned", attributes: attrs({ color_family: "white", formality: 2, layer: "base", warmth: 1 }) },
    { category: "top", name: "Grey henley", state: "owned", attributes: attrs({ color_family: "grey", formality: 1, layer: "base", warmth: 1 }) },
    { category: "shirt", name: "Blue linen shirt", state: "owned", attributes: attrs({ color_family: "blue", formality: 2, layer: "base", warmth: 1 }) },
    { category: "top", name: "White tee", state: "owned", attributes: attrs({ color_family: "white", formality: 1, layer: "base", warmth: 1 }) },
    { category: "top", name: "Navy tee", state: "owned", attributes: attrs({ color_family: "navy", formality: 1, layer: "base", warmth: 1 }) },
    { category: "bottom", name: "Navy trousers", state: "owned", attributes: attrs({ color_family: "navy", formality: 3, layer: "bottom", warmth: 1 }) },
    { category: "bottom", name: "Khaki chinos", state: "owned", attributes: attrs({ color_family: "khaki", formality: 2, layer: "bottom", warmth: 1 }) },
    { category: "bottom", name: "Grey jeans", state: "owned", attributes: attrs({ color_family: "grey", formality: 2, layer: "bottom", warmth: 1 }) },
    { category: "jacket", name: "Navy blazer", state: "owned", attributes: attrs({ color_family: "navy", formality: 3, layer: "outer", warmth: 3, roles: ["evening_anchor"] }) },
    { category: "layer", name: "Merino sweater", state: "owned", attributes: attrs({ color_family: "grey", formality: 2, layer: "mid", warmth: 3, roles: ["ac_layer"] }) },
    { category: "outer", name: "Rain shell", state: "owned", attributes: attrs({ color_family: "grey", formality: 1, layer: "outer", warmth: 2, waterproof: true, roles: ["rain"] }) },
    { category: "shoe", name: "Leather oxfords", state: "owned", attributes: attrs({ color_family: "black", formality: 2, layer: "shoe", warmth: 0, shoe_type: "closed" }) },
    { category: "shoe", name: "Hiking shoes", state: "owned", attributes: attrs({ color_family: "black", formality: 1, layer: "shoe", warmth: 0, shoe_type: "closed", roles: ["hike"] }) },
    { category: "shoe", name: "Water shoes", state: "owned", attributes: attrs({ color_family: "black", formality: 1, layer: "shoe", warmth: 0, shoe_type: "water", wet_ok: true }) },
    { category: "swim", name: "Swim trunks", state: "owned", attributes: attrs({ color_family: "navy", formality: 1, layer: "swim", warmth: 0, roles: ["swim"] }) },
    ...staples("Underwear", "underwear", 10, { color_family: "white", formality: 0, layer: "base", warmth: 0 }),
    { category: "sleep", name: "Sleep tee", state: "owned", attributes: attrs({ color_family: "grey", formality: 0, layer: "base", warmth: 1 }) },
    { category: "sleep", name: "Sleep shorts", state: "owned", attributes: attrs({ color_family: "grey", formality: 0, layer: "base", warmth: 1 }) },
  ],
  jill: [
    { category: "dress", name: "Black evening dress", state: "owned", attributes: attrs({ color_family: "black", formality: 3, layer: "base", warmth: 1, roles: ["evening_anchor"] }) },
    { category: "dress", name: "Navy wrap dress", state: "owned", attributes: attrs({ color_family: "navy", formality: 2, layer: "base", warmth: 1 }) },
    { category: "shirt", name: "White blouse", state: "owned", attributes: attrs({ color_family: "white", formality: 2, layer: "base", warmth: 1 }) },
    { category: "top", name: "Blue knit top", state: "owned", attributes: attrs({ color_family: "blue", formality: 1, layer: "base", warmth: 1 }) },
    { category: "top", name: "Grey tee", state: "owned", attributes: attrs({ color_family: "grey", formality: 1, layer: "base", warmth: 1 }) },
    { category: "top", name: "Navy henley", state: "owned", attributes: attrs({ color_family: "navy", formality: 1, layer: "base", warmth: 1 }) },
    { category: "top", name: "White tank", state: "owned", attributes: attrs({ color_family: "white", formality: 1, layer: "base", warmth: 1 }) },
    { category: "shirt", name: "Linen shirt", state: "owned", attributes: attrs({ color_family: "white", formality: 2, layer: "base", warmth: 1 }) },
    { category: "bottom", name: "Black trousers", state: "owned", attributes: attrs({ color_family: "black", formality: 3, layer: "bottom", warmth: 1 }) },
    { category: "bottom", name: "Khaki chinos", state: "owned", attributes: attrs({ color_family: "khaki", formality: 2, layer: "bottom", warmth: 1 }) },
    { category: "bottom", name: "Navy jeans", state: "owned", attributes: attrs({ color_family: "navy", formality: 2, layer: "bottom", warmth: 1 }) },
    { category: "jacket", name: "Navy blazer", state: "owned", attributes: attrs({ color_family: "navy", formality: 3, layer: "outer", warmth: 3, roles: ["evening_anchor"] }) },
    { category: "layer", name: "Cardigan", state: "owned", attributes: attrs({ color_family: "grey", formality: 2, layer: "mid", warmth: 3, roles: ["ac_layer"] }) },
    { category: "outer", name: "Rain shell", state: "owned", attributes: attrs({ color_family: "grey", formality: 1, layer: "outer", warmth: 2, waterproof: true, roles: ["rain"] }) },
    { category: "shoe", name: "Closed flats", state: "owned", attributes: attrs({ color_family: "black", formality: 2, layer: "shoe", warmth: 0, shoe_type: "closed" }) },
    { category: "shoe", name: "Hiking shoes", state: "owned", attributes: attrs({ color_family: "black", formality: 1, layer: "shoe", warmth: 0, shoe_type: "closed", roles: ["hike"] }) },
    { category: "shoe", name: "Water shoes", state: "owned", attributes: attrs({ color_family: "black", formality: 1, layer: "shoe", warmth: 0, shoe_type: "water", wet_ok: true }) },
    { category: "swim", name: "Swim one-piece", state: "owned", attributes: attrs({ color_family: "black", formality: 1, layer: "swim", warmth: 0, roles: ["swim"] }) },
    ...staples("Underwear", "underwear", 10, { color_family: "white", formality: 0, layer: "base", warmth: 0 }),
    { category: "sleep", name: "Sleep tee", state: "owned", attributes: attrs({ color_family: "grey", formality: 0, layer: "base", warmth: 1 }) },
    { category: "sleep", name: "Sleep shorts", state: "owned", attributes: attrs({ color_family: "grey", formality: 0, layer: "base", warmth: 1 }) },
  ],
}

export const ISOLATION_ITEM_DEFS = [
  { owner: "clint", category: "shirt", name: "Clint polo", state: "owned" },
  { owner: "dawnell", category: "dress", name: "Dawnell sundress", state: "owned" },
]
