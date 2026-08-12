/**
 * Seed Escape absolute calendar deadlines + party-aware relative/passport/entry
 * prompts via the same buildTripPromptBundle path as cron (Brief 03 PR4).
 *
 * Ops note — party selection:
 *   - Cron (reminders_eval_lib) uses membership-only selectTripParty (no allowlist).
 *   - This seed uses Kelby+Jill ESCAPE_PARTY_KEYS allowlist for production Escape parity.
 *
 * Absolute Escape calendar deadlines (2026-05-29 dining/excursions, 2026-07-15 final
 * payment) may already be past relative to "today". Catch-up due upserts are
 * intentional so the Escape sailing checklist is complete after seed.
 *
 * Env: TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD
 */
import PocketBase from "pocketbase"
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import {
  ESCAPE_PARTY_KEYS,
  ESCAPE_RESERVATION,
  USERS,
} from "../tests/fixtures/reference-trip-data.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "..")
const util = require(join(root, "pb/pb_hooks/reminders_util.js"))
const { evaluate, noticeToTaskFields } = require(
  join(root, "pb/pb_hooks/reminders_lib.js")
)
const entry = require(join(root, "pb/pb_hooks/entry_rules_lib.js"))

const URL = process.env.TP_URL || "http://100.102.12.105:8091"
const EMAIL = process.env.TP_ADMIN_EMAIL
const PASS = process.env.TP_ADMIN_PASSWORD
if (!EMAIL || !PASS) {
  console.error("Set TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD")
  process.exit(2)
}

const pb = new PocketBase(URL)
pb.autoCancellation(false)
await pb.collection("_superusers").authWithPassword(EMAIL, PASS)

const trips = await pb.collection("trips").getFullList()
const trip = trips.find((t) => t.reservation === ESCAPE_RESERVATION)
if (!trip) {
  console.error(
    "Escape reservation " +
      ESCAPE_RESERVATION +
      " not found; refusing trips[0] fallback"
  )
  process.exit(1)
}

const createdBy = util.asId(trip.created_by)
const scopeId = util.asId(trip.scope)
const today = util.todayUTC()
if (!createdBy) {
  console.error("trip.created_by missing; cannot create tasks")
  process.exit(1)
}

const pack = entry.loadPack()

const [docs, travelers, scopes, users, dayRows] = await Promise.all([
  pb.collection("documents").getFullList(),
  pb.collection("travelers").getFullList(),
  pb.collection("scopes").getFullList(),
  pb.collection("users").getFullList(),
  pb.collection("days").getFullList({
    filter: pb.filter("trip = {:id}", { id: trip.id }),
  }),
])

const partyEmails = new Set(
  USERS.filter((u) => ESCAPE_PARTY_KEYS.includes(u.key)).map((u) => u.email)
)
const partyUserIds = new Set(
  users.filter((u) => partyEmails.has(u.email)).map((u) => u.id)
)
const allowlistTravelerIds = travelers
  .filter((t) => partyUserIds.has(util.asId(t.user)))
  .map((t) => t.id)

const plainDocs = docs.map((d) => {
  const plain = {
    id: d.id,
    kind: d.kind,
    expires_on: d.expires_on ? String(d.expires_on).slice(0, 10) : "",
    watch_rule: d.watch_rule,
    last_confirmed_on: d.last_confirmed_on
      ? String(d.last_confirmed_on).slice(0, 10)
      : "",
    traveler_id: util.asId(d.traveler),
    scope_id: util.asId(d.scope),
  }
  if (d.issued_on) plain.issued_on = String(d.issued_on).slice(0, 10)
  if (d.issuing_country) plain.issuing_country = d.issuing_country
  return plain
})

const plainTrav = travelers.map((t) => {
  const plain = {
    id: t.id,
    user: util.asId(t.user),
    user_id: util.asId(t.user),
    scope: util.asId(t.scope),
    scope_id: util.asId(t.scope),
  }
  if (t.nationality) plain.nationality = t.nationality
  return plain
})

const plainScopes = scopes.map((sc) => ({
  id: sc.id,
  members: Array.isArray(sc.members) ? sc.members.map((m) => util.asId(m)) : [],
  trip: util.asId(sc.trip),
}))

const days = dayRows
  .map((d) => ({
    date: d.date ? String(d.date).slice(0, 10) : "",
    country: d.country || "",
    kind: d.kind,
  }))
  .sort((a, b) => String(a.date).localeCompare(String(b.date)))

const tripPlain = {
  id: trip.id,
  start: trip.start ? String(trip.start).slice(0, 10) : "",
  end: trip.end ? String(trip.end).slice(0, 10) : "",
  scope: scopeId,
  scope_id: scopeId,
}

// Production Escape party = Kelby + Jill only (allowlist for parity with design).
const party = entry.selectTripParty(tripPlain, plainTrav, plainScopes, {
  allowlistTravelerIds,
})
const partyIds = {}
for (const t of party) {
  const pid = util.asId(t.id)
  if (pid) partyIds[pid] = true
}
const partyDocs = plainDocs.filter((d) => {
  const tid = util.asId(d.traveler_id || d.traveler)
  return tid && partyIds[tid]
})

// Absolute Escape calendar dates (this sailing only) - prepended, not from bundle.
// Past dates still upsert as due (catch-up); intentional for Escape ops checklist.
const absolutePrompts = [
  {
    concern_key: `trip:${trip.id}:final_payment`,
    deadline: "2026-07-15",
    remediation_days: 0,
    buffer_days: 0,
    title: "Final cruise payment (Escape)",
    module: "timeline",
  },
  {
    concern_key: `trip:${trip.id}:dining`,
    deadline: "2026-05-29",
    remediation_days: 0,
    buffer_days: 0,
    title: "Specialty dining reservations (Escape)",
    module: "timeline",
  },
  {
    concern_key: `trip:${trip.id}:excursions`,
    deadline: "2026-05-29",
    remediation_days: 0,
    buffer_days: 0,
    title: "Shore excursion booking (Escape)",
    module: "timeline",
  },
]

const bundle = entry.buildTripPromptBundle(
  tripPlain,
  days,
  party,
  partyDocs,
  pack
)
const prompts = absolutePrompts.concat(bundle)

const notices = evaluate({
  today,
  travelers: party,
  documents: partyDocs,
  trips: [
    {
      id: trip.id,
      scope_id: scopeId,
      prompts,
    },
  ],
})

// Ops: entry meta (incl. pre_departure_verify) keeps trip scope fan-out.
// Non-Kelby push_tokens must stay disabled on :8091 before real FCM.
let n = 0
for (const notice of notices) {
  if (!notice.scope_id && !scopeId) continue
  const fields = noticeToTaskFields(notice)
  const body = {
    scope: notice.scope_id || scopeId,
    created_by: createdBy,
    ...fields,
    trip: notice.trip_id || trip.id,
  }
  // Drop undefined relation fields so PB does not reject
  if (!body.traveler) delete body.traveler
  if (!body.document) delete body.document

  const existing = await pb.collection("tasks").getList(1, 1, {
    filter: pb.filter("concern_key = {:k}", { k: notice.concern_key }),
  })
  if (existing.items.length) {
    const st = existing.items[0].state
    if (st === "confirmed" || st === "dismissed") continue
    await pb.collection("tasks").update(existing.items[0].id, body)
  } else {
    await pb.collection("tasks").create(body)
  }
  n++
}

console.log(
  JSON.stringify(
    {
      ok: true,
      upserted: n,
      today,
      trip: trip.id,
      party_traveler_ids: party.map((t) => t.id),
      bundle_prompts: bundle.length,
      absolute_prompts: absolutePrompts.length,
    },
    null,
    2
  )
)
