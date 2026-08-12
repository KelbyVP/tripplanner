/**
 * Seed Escape sailing deadlines into tasks via evaluator upserts on the live API.
 * Run against a superuser session after migrations.
 *
 * Usage:
 *   set TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD
 *   node tools/seed-escape-deadlines.mjs
 */
import PocketBase from "pocketbase"
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const { evaluate } = require(
  join(dirname(fileURLToPath(import.meta.url)), "../pb/pb_hooks/reminders_lib.cjs")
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
const docs = await pb.collection("documents").getFullList()
const travelers = await pb.collection("travelers").getFullList()

const trip = trips[0]
if (!trip) {
  console.error("no trips; seed reference trip first")
  process.exit(1)
}

const today = new Date().toISOString().slice(0, 10)
const notices = evaluate({
  today,
  travelers: travelers.map((t) => ({ id: t.id, scope: t.scope })),
  documents: docs.map((d) => ({
    id: d.id,
    kind: d.kind,
    expires_on: d.expires_on,
    watch_rule: d.watch_rule,
    last_confirmed_on: d.last_confirmed_on,
    traveler: d.traveler,
    traveler_id: d.traveler,
    scope: d.scope,
    scope_id: d.scope,
  })),
  trips: [
    {
      id: trip.id,
      scope: trip.scope,
      scope_id: trip.scope,
      prompts: [
        {
          concern_key: `trip:${trip.id}:final_payment`,
          deadline: "2026-07-15",
          remediation_days: 0,
          buffer_days: 0,
          title: "Final cruise payment (Escape)",
        },
        {
          concern_key: `trip:${trip.id}:checkin`,
          deadline: "2026-09-25",
          remediation_days: 0,
          buffer_days: 0,
          title: "Online check-in opens",
        },
        {
          concern_key: `trip:${trip.id}:card_notice`,
          deadline: "2026-09-26",
          remediation_days: 0,
          buffer_days: 7,
          title: "Card travel notice",
        },
        {
          concern_key: `trip:${trip.id}:cash_order`,
          deadline: "2026-09-26",
          remediation_days: 14,
          buffer_days: 3,
          title: "Order foreign cash",
        },
        {
          concern_key: `trip:${trip.id}:dining`,
          deadline: "2026-05-29",
          remediation_days: 0,
          buffer_days: 0,
          title: "Specialty dining reservations",
        },
        {
          concern_key: `trip:${trip.id}:excursions`,
          deadline: "2026-05-29",
          remediation_days: 0,
          buffer_days: 0,
          title: "Shore excursion booking",
        },
      ],
    },
  ],
})

// Superuser must set created_by to a real user - use trip created_by
const createdBy = trip.created_by
let n = 0
for (const notice of notices) {
  if (!notice.scope_id && trip.scope) notice.scope_id = trip.scope
  if (!notice.scope_id) continue
  const body = {
    scope: notice.scope_id,
    created_by: createdBy,
    title: notice.title,
    module: notice.module || "timeline",
    source: notice.source,
    concern_key: notice.concern_key,
    fire_date: notice.fire_date,
    deadline: notice.deadline,
    remediation_days: notice.remediation_days || 0,
    buffer_days: notice.buffer_days || 0,
    state: "due",
    status: "open",
    trip: trip.id,
  }
  if (notice.traveler_id) body.traveler = notice.traveler_id
  if (notice.document_id) body.document = notice.document_id

  const existing = await pb.collection("tasks").getList(1, 1, {
    filter: `concern_key = "${notice.concern_key}"`,
  })
  if (existing.items.length) {
    await pb.collection("tasks").update(existing.items[0].id, body)
  } else {
    await pb.collection("tasks").create(body)
  }
  n++
}

console.log(JSON.stringify({ ok: true, notices: notices.length, upserted: n, today }, null, 2))
