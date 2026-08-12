/**
 * Seed Escape-only absolute calendar deadlines as trip.extra_prompts is not
 * in schema; write task rows directly with concern_keys for Escape dates.
 *
 * Relative prompts (check-in, cash, card, passport buffer) come from the
 * engine via start/end. Absolute Escape dates (final payment, dining window)
 * are data for this sailing only — not hard-coded in the hook.
 *
 * Env: TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD
 */
import PocketBase from "pocketbase"
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const util = require(
  join(dirname(fileURLToPath(import.meta.url)), "../pb/pb_hooks/reminders_util.js")
)
const { evaluate } = require(
  join(dirname(fileURLToPath(import.meta.url)), "../pb/pb_hooks/reminders_lib.js")
)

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

const relative = util.buildRelativeTripPrompts({
  id: trip.id,
  start: trip.start,
  end: trip.end,
  scope_id: scopeId,
})

const notices = evaluate({
  today,
  travelers: [],
  documents: [],
  trips: [
    {
      id: trip.id,
      scope_id: scopeId,
      prompts: absolutePrompts.concat(relative),
    },
  ],
})

let n = 0
for (const notice of notices) {
  if (!createdBy) {
    console.error("trip.created_by missing; cannot create tasks")
    process.exit(1)
  }
  const body = {
    scope: scopeId,
    created_by: createdBy,
    title: notice.title,
    module: notice.module || "timeline",
    source: "trip",
    concern_key: notice.concern_key,
    fire_date: notice.fire_date,
    deadline: notice.deadline,
    remediation_days: notice.remediation_days || 0,
    buffer_days: notice.buffer_days || 0,
    state: "due",
    status: util.statusFromState("due"),
    trip: trip.id,
  }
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
