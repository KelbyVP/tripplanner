/**
 * Seed Escape-only absolute calendar deadlines as data (not hook constants).
 * Relative prompts come from the engine via start/end.
 * Passport trip concerns reuse standing-watch keys via evaluate + passport expand.
 *
 * Env: TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD
 */
import PocketBase from "pocketbase"
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "..")
const util = require(join(root, "pb/pb_hooks/reminders_util.js"))
const {
  evaluate,
  noticeToTaskFields,
  buildRelativeTripPrompts,
  buildPassportTripPrompts,
} = require(join(root, "pb/pb_hooks/reminders_lib.js"))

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
const trip = trips.find((t) => t.reservation === "65851725") || trips[0]
if (!trip) {
  console.error("no trips; seed reference trip first")
  process.exit(1)
}

const createdBy = util.asId(trip.created_by)
const scopeId = util.asId(trip.scope)
const today = util.todayUTC()
if (!createdBy) {
  console.error("trip.created_by missing; cannot create tasks")
  process.exit(1)
}

const docs = await pb.collection("documents").getFullList()
const plainDocs = docs.map((d) => ({
  id: d.id,
  kind: d.kind,
  expires_on: d.expires_on ? String(d.expires_on).slice(0, 10) : "",
  watch_rule: d.watch_rule,
  last_confirmed_on: d.last_confirmed_on
    ? String(d.last_confirmed_on).slice(0, 10)
    : "",
  traveler_id: util.asId(d.traveler),
  scope_id: util.asId(d.scope),
}))

const tripPlain = {
  id: trip.id,
  start: trip.start ? String(trip.start).slice(0, 10) : "",
  end: trip.end ? String(trip.end).slice(0, 10) : "",
  scope_id: scopeId,
}

// Absolute Escape calendar dates (this sailing only).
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

const relative = buildRelativeTripPrompts(tripPlain)
const passport = buildPassportTripPrompts(tripPlain, plainDocs)

const notices = evaluate({
  today,
  travelers: [],
  documents: plainDocs,
  trips: [
    {
      id: trip.id,
      scope_id: scopeId,
      prompts: absolutePrompts.concat(relative).concat(passport),
    },
  ],
})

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
    filter: `concern_key = "${notice.concern_key}"`,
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

console.log(JSON.stringify({ ok: true, upserted: n, today, trip: trip.id }, null, 2))
