/**
 * Pure helpers for Escape seed (Brief 03 PR4 QA).
 * Kept separate so tests can cover allowlist / trip resolution without PocketBase.
 */
import {
  ESCAPE_PARTY_EMAIL_ALIASES,
  ESCAPE_PARTY_KEYS,
  ESCAPE_PARTY_NATIONALITY,
  ESCAPE_RESERVATION,
  USERS,
} from "../tests/fixtures/reference-trip-data.js"

/**
 * Resolve Escape party emails from fixture users + prod aliases + env override.
 * ESCAPE_PARTY_EMAILS=a@x.com,b@y.com replaces the whole set when set.
 */
export function resolveEscapePartyEmails(env = process.env) {
  const override = env && env.ESCAPE_PARTY_EMAILS
  if (typeof override === "string" && override.trim()) {
    return [
      ...new Set(
        override
          .split(",")
          .map((s) => s.trim().toLowerCase())
          .filter(Boolean)
      ),
    ]
  }
  const emails = new Set()
  for (const u of USERS) {
    if (!ESCAPE_PARTY_KEYS.includes(u.key)) continue
    if (u.email) emails.add(String(u.email).toLowerCase())
    const aliases = ESCAPE_PARTY_EMAIL_ALIASES[u.key] || []
    for (const a of aliases) {
      if (a) emails.add(String(a).toLowerCase())
    }
  }
  return [...emails]
}

/** Find Escape trip by reservation; throw if missing (no trips[0] fallback). */
export function findEscapeTrip(trips, reservation = ESCAPE_RESERVATION) {
  const list = Array.isArray(trips) ? trips : []
  const trip = list.find((t) => t && t.reservation === reservation)
  if (!trip) {
    const err = new Error(
      "Escape reservation " + reservation + " not found; refusing trips[0] fallback"
    )
    err.code = "ESCAPE_TRIP_MISSING"
    throw err
  }
  return trip
}

/**
 * Map users+travelers to allowlist traveler ids by party email set.
 * Email compare is case-insensitive.
 */
export function resolveAllowlistTravelerIds(users, travelers, partyEmails, asId) {
  const emailSet = new Set(
    (partyEmails || []).map((e) => String(e).toLowerCase())
  )
  const idFn = typeof asId === "function" ? asId : (x) => (x == null ? "" : String(x))
  const partyUserIds = new Set()
  for (const u of users || []) {
    const em = u && u.email != null ? String(u.email).toLowerCase() : ""
    if (em && emailSet.has(em)) partyUserIds.add(idFn(u.id))
  }
  const ids = []
  for (const t of travelers || []) {
    const uid = idFn(t.user || t.user_id)
    if (uid && partyUserIds.has(uid)) ids.push(t.id)
  }
  return ids
}

/** Abort helper when Escape allowlist is empty. */
export function assertEscapeAllowlistNonEmpty(allowlistTravelerIds, reservation = ESCAPE_RESERVATION) {
  if (Array.isArray(allowlistTravelerIds) && allowlistTravelerIds.length > 0) {
    return allowlistTravelerIds
  }
  const err = new Error(
    "Escape reservation " +
      reservation +
      " allowlist resolved empty; refusing membership fail-open"
  )
  err.code = "ESCAPE_ALLOWLIST_EMPTY"
  throw err
}

export {
  ESCAPE_PARTY_KEYS,
  ESCAPE_PARTY_NATIONALITY,
  ESCAPE_RESERVATION,
}
