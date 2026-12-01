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
} from "../../kit/data/trips/reference-trip-data.js"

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

/** Emails that count for one ESCAPE_PARTY_KEYS entry (fixture + aliases). */
export function emailsForPartyKey(key) {
  const out = new Set()
  const fixture = USERS.find((u) => u.key === key)
  if (fixture && fixture.email) out.add(String(fixture.email).toLowerCase())
  const aliases = ESCAPE_PARTY_EMAIL_ALIASES[key] || []
  for (const a of aliases) {
    if (a) out.add(String(a).toLowerCase())
  }
  return [...out]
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

/**
 * Resolve one traveler id per ESCAPE_PARTY_KEY via fixture email + aliases
 * intersecting the active partyEmails set. Live PB users need not have .key —
 * matching is by email only.
 * Returns { kelby: id|null, jill: id|null }.
 */
export function resolveAllowlistByPartyKey(users, travelers, partyEmails, asId) {
  const emailSet = new Set(
    (partyEmails || []).map((e) => String(e).toLowerCase())
  )
  const idFn = typeof asId === "function" ? asId : (x) => (x == null ? "" : String(x))
  const out = {}
  for (const key of ESCAPE_PARTY_KEYS) {
    out[key] = null
    const keyEmails = new Set(emailsForPartyKey(key))
    // Which key emails are in the active party set?
    const active = [...keyEmails].filter((e) => emailSet.has(e))
    if (!active.length) continue
    const activeSet = new Set(active)
    let matchedUserId = ""
    for (const u of users || []) {
      const em = u && u.email != null ? String(u.email).toLowerCase() : ""
      if (em && activeSet.has(em)) {
        matchedUserId = idFn(u.id)
        break
      }
    }
    if (!matchedUserId) continue
    for (const t of travelers || []) {
      if (idFn(t.user || t.user_id) === matchedUserId) {
        out[key] = t.id
        break
      }
    }
  }
  return out
}

/**
 * Abort unless EVERY ESCAPE_PARTY_KEYS entry resolved to a traveler
 * (not merely non-empty). Kelby-only must fail closed.
 */
export function assertEscapeAllowlistComplete(
  users,
  travelers,
  partyEmails,
  asId,
  reservation = ESCAPE_RESERVATION
) {
  const byKey = resolveAllowlistByPartyKey(users, travelers, partyEmails, asId)
  const missing = []
  const ids = []
  const seen = new Set()
  for (const key of ESCAPE_PARTY_KEYS) {
    if (!byKey[key]) missing.push(key)
    else if (!seen.has(byKey[key])) {
      seen.add(byKey[key])
      ids.push(byKey[key])
    }
  }
  if (missing.length) {
    const err = new Error(
      "Escape reservation " +
        reservation +
        " allowlist missing party key(s): " +
        missing.join(", ") +
        " (need all of " +
        ESCAPE_PARTY_KEYS.join("+") +
        "); refusing Kelby-only / incomplete party"
    )
    err.code = "ESCAPE_ALLOWLIST_INCOMPLETE"
    throw err
  }
  if (!ids.length) {
    const err = new Error(
      "Escape reservation " +
        reservation +
        " allowlist resolved empty; refusing membership fail-open"
    )
    err.code = "ESCAPE_ALLOWLIST_EMPTY"
    throw err
  }
  return ids
}

/** Abort helper when Escape allowlist is empty (legacy / empty-array callers). */
/**
 * Assert allowlist covers every ESCAPE_PARTY_KEYS entry.
 * Signature used by seed + tests:
 *   (users, travelers, partyEmails, allowlistTravelerIds, asId, reservation?)
 * Delegates to assertEscapeAllowlistComplete (ids arg ignored for coverage;
 * completeness is derived from users/travelers/emails).
 */
export function assertEscapeAllowlistCoversParty(
  users,
  travelers,
  partyEmails,
  allowlistTravelerIds,
  asId,
  reservation = ESCAPE_RESERVATION
) {
  const ids = assertEscapeAllowlistComplete(
    users,
    travelers,
    partyEmails,
    asId,
    reservation
  )
  // Prefer the precomputed allowlist order when it already covers the party.
  if (Array.isArray(allowlistTravelerIds) && allowlistTravelerIds.length) {
    const idFn = typeof asId === "function" ? asId : (x) => (x == null ? "" : String(x))
    const need = new Set(ids.map((id) => idFn(id)))
    const have = new Set(allowlistTravelerIds.map((id) => idFn(id)))
    for (const n of need) {
      if (!have.has(n)) return ids
    }
    return allowlistTravelerIds
  }
  return ids
}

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

/**
 * Pure dry-run for gate / no-live-PB: resolve emails per party key and
 * verify every ESCAPE_PARTY_KEYS entry has a non-empty alias list + emails.
 * Does not contact PocketBase.
 */
export function dryRunEscapePartyResolution(env = process.env) {
  const emails = resolveEscapePartyEmails(env)
  const perKey = {}
  const missing = []
  const emptyAliasKeys = []
  for (const key of ESCAPE_PARTY_KEYS) {
    const aliases = ESCAPE_PARTY_EMAIL_ALIASES[key]
    if (!Array.isArray(aliases) || !aliases.length) emptyAliasKeys.push(key)
    const keyEmails = emailsForPartyKey(key)
    const hit = keyEmails.filter((e) => emails.includes(e))
    perKey[key] = hit
    if (!hit.length) missing.push(key)
  }
  return {
    ok: missing.length === 0 && emptyAliasKeys.length === 0,
    reservation: ESCAPE_RESERVATION,
    party_keys: [...ESCAPE_PARTY_KEYS],
    party_emails: emails,
    per_key_emails: perKey,
    missing_keys: missing,
    empty_alias_keys: emptyAliasKeys,
    nationality: ESCAPE_PARTY_NATIONALITY,
  }
}

export {
  ESCAPE_PARTY_EMAIL_ALIASES,
  ESCAPE_PARTY_KEYS,
  ESCAPE_PARTY_NATIONALITY,
  ESCAPE_RESERVATION,
}
