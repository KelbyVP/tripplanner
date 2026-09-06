/**
 * Shared live-PocketBase helpers so each suite does not copy auth and creates.
 */
import PocketBase from "pocketbase"
import { assertRowShape } from "../schema/row_shape.js"

export const URL = process.env.TP_URL
export const ADMIN_EMAIL = process.env.TP_ADMIN_EMAIL
export const ADMIN_PASSWORD = process.env.TP_ADMIN_PASSWORD
export const hasPb = Boolean(URL && ADMIN_EMAIL && ADMIN_PASSWORD)

export const DEFAULT_PASSWORD = "TestPass-TripPlanner-01!"

export function errStatus(e) {
  return e?.status || e?.response?.status || 0
}

export function errText(e) {
  return (e?.message || "") + " " + JSON.stringify(e?.response ?? {})
}

export function makeStamp() {
  let s = ""
  while (s.length < 8) s += Math.random().toString(36).slice(2)
  return s.slice(0, 8)
}

export function client(url = URL) {
  if (!url) throw new Error("TP_URL is missing")
  const pb = new PocketBase(url)
  pb.autoCancellation(false)
  return pb
}

export async function authAdmin(opts = {}) {
  const url = opts.url ?? URL
  const email = opts.email ?? ADMIN_EMAIL
  const password = opts.password ?? ADMIN_PASSWORD
  if (!url) throw new Error("TP_URL is missing")
  if (!email || !password) {
    throw new Error("TP_ADMIN_EMAIL / TP_ADMIN_PASSWORD are missing")
  }
  const pb = client(url)
  await pb.collection("_superusers").authWithPassword(email, password)
  return pb
}

export async function createUser(pb, spec) {
  const password = spec.password ?? DEFAULT_PASSWORD
  return pb.collection("users").create({
    email: spec.email,
    password,
    passwordConfirm: password,
    emailVisibility: true,
    verified: true,
    display_name: spec.displayName ?? spec.display_name ?? spec.key,
  })
}

export async function authUser(email, password = DEFAULT_PASSWORD, url = URL) {
  const pb = client(url)
  await pb.collection("users").authWithPassword(email, password)
  return pb
}

export async function createScope(pb, body) {
  return pb.collection("scopes").create(body)
}

/**
 * A `trips` row.
 *
 * The body is checked against the schema the migrations derive before it is
 * sent. PocketBase drops an unknown field on a create in silence, so a suite
 * that kept writing `ship:` after 021 moved the vehicle onto the segment went
 * on passing while storing nothing - the schema sweep in
 * `host/tests/schema/schema_vocabulary.test.js` reads the COLUMNS and could
 * never see it. This is the write side of that rule, at the seam every live
 * suite already comes through, so the next retired column fails by name on the
 * first body that names it instead of being dropped.
 */
export async function createTrip(pb, body) {
  assertRowShape("trips", body)
  return pb.collection("trips").create(body)
}

/**
 * A `days` row.
 *
 * `segment_time_offset_min` is defaulted here when the caller does not name it,
 * because the C13 guard (step 1.16, `catalog.REQUEST_BODY.days`) refuses a
 * create that leaves the offset unsaid - the column cannot tell an absent
 * offset from offset 0, so the REQUEST has to say which one it means. A test
 * that cares about the offset passes its own; the rest say -240, the Escape's
 * embarkation offset, so the fixture reads like a real day rather than UTC.
 */
export async function createDay(pb, body) {
  // Shape-checked before the default is applied, for the reason `createTrip`
  // gives: `days.ship_time_offset_min` is one of the columns 021 retired, and
  // a body still spelling it would otherwise be dropped without a word.
  assertRowShape("days", body)
  const values = { ...body }
  if (!("segment_time_offset_min" in values)) values.segment_time_offset_min = -240
  return pb.collection("days").create(values)
}

export async function bootstrap(opts = {}) {
  const prefix = opts.prefix
  if (!prefix) throw new Error("bootstrap requires prefix")
  const password = opts.password ?? DEFAULT_PASSWORD
  const stamp = opts.stamp ?? makeStamp()
  const admin = await authAdmin()
  const userSpecs = normalizeUsers(opts.users ?? ["kelby"], prefix, stamp, password)
  const users = {}
  for (const spec of userSpecs) {
    users[spec.key] = await createUser(admin, spec)
  }
  const owner = users[userSpecs[0].key]
  const memberIds = userSpecs.map((s) => users[s.key].id)
  let scope = null
  let trip = null
  if (opts.scope !== false) {
    scope = await createScope(admin, {
      label: opts.scopeLabel ?? `${prefix}-${stamp}`,
      members: memberIds,
      editors: opts.editors ? opts.editors.map((k) => users[k].id) : memberIds,
      owners: opts.owners ? opts.owners.map((k) => users[k].id) : [owner.id],
      enabled_modules: opts.modules ?? ["timeline"],
    })
  }
  if (opts.trip) {
    const tripSpec = typeof opts.trip === "object" ? opts.trip : {}
    const body = {
      scope: scope.id,
      created_by: owner.id,
      type: tripSpec.type ?? "cruise",
      name: tripSpec.name ?? `${prefix} Escape ${stamp}`,
      start: tripSpec.start ?? "2026-09-26",
      end: tripSpec.end ?? "2026-10-12",
    }
    if (tripSpec.reservation) body.reservation = tripSpec.reservation
    trip = await createTrip(admin, body)
    await admin.collection("scopes").update(scope.id, { trip: trip.id })
    scope = await admin.collection("scopes").getOne(scope.id)
  }
  const sessions = {}
  if (opts.sessions) {
    for (const key of Object.keys(users)) {
      sessions[key] = await authUser(users[key].email, password)
    }
  }
  return { admin, stamp, password, url: URL, users, scope, trip, sessions }
}

function normalizeUsers(users, prefix, stamp, password) {
  return users.map((u) => {
    if (typeof u === "string") {
      return {
        key: u,
        email: `${prefix}-${u}-${stamp}@tripplanner.test`,
        displayName: `${prefix} ${u}`,
        password,
      }
    }
    return {
      key: u.key,
      email: u.email ?? `${prefix}-${u.key}-${stamp}@tripplanner.test`,
      displayName: u.displayName ?? u.display_name ?? `${prefix} ${u.key}`,
      password: u.password ?? password,
    }
  })
}
