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
  { date: "2026-09-26", kind: "embark", port_name: "New York", country: "USA", currency: "USD" },
  { date: "2026-09-27", kind: "sea", port_name: "Atlantic", country: "", currency: "" },
  { date: "2026-09-28", kind: "port", port_name: "Halifax", country: "Canada", currency: "CAD" },
  { date: "2026-09-29", kind: "port", port_name: "Sydney NS", country: "Canada", currency: "CAD" },
  { date: "2026-09-30", kind: "sea", port_name: "Atlantic crossing", country: "", currency: "" },
  { date: "2026-10-01", kind: "sea", port_name: "Atlantic crossing", country: "", currency: "" },
  { date: "2026-10-02", kind: "sea", port_name: "Atlantic crossing", country: "", currency: "" },
  { date: "2026-10-03", kind: "sea", port_name: "Atlantic crossing", country: "", currency: "" },
  { date: "2026-10-04", kind: "port", port_name: "Ponta Delgada", country: "Portugal", currency: "EUR" },
  { date: "2026-10-05", kind: "sea", port_name: "", country: "", currency: "" },
  { date: "2026-10-06", kind: "port", port_name: "Madeira", country: "Portugal", currency: "EUR" },
  { date: "2026-10-07", kind: "port", port_name: "Gibraltar", country: "UK territory", currency: "GBP" },
  { date: "2026-10-08", kind: "port", port_name: "Motril", country: "Spain", currency: "EUR" },
  { date: "2026-10-09", kind: "port", port_name: "Melilla", country: "Spain", currency: "EUR" },
  { date: "2026-10-10", kind: "port", port_name: "Ibiza", country: "Spain", currency: "EUR" },
  { date: "2026-10-11", kind: "port", port_name: "Palma de Mallorca", country: "Spain", currency: "EUR" },
  { date: "2026-10-12", kind: "disembark", port_name: "Barcelona", country: "Spain", currency: "EUR" },
]

export const USERS = [
  { key: "kelby", email: "kelby@tripplanner.test", display: "Kelby" },
  { key: "jill", email: "jill@tripplanner.test", display: "Jill" },
  { key: "clint", email: "clint@tripplanner.test", display: "Clint" },
  { key: "dawnell", email: "dawnell@tripplanner.test", display: "Dawnell" },
  { key: "outsider", email: "outsider@tripplanner.test", display: "Outsider" },
]
