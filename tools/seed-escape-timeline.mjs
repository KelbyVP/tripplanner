/**
 * Production Escape timeline upsert (Brief 05 PR4).
 * Days + occasions + thin activities on Scope A. Idempotent natural keys.
 *
 * Env: TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD
 * Optional: ESCAPE_TIMELINE_SCOPE_ID (trip Scope A); else trip.scope for reservation.
 */
import PocketBase from "pocketbase"
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import {
  DAY_DEFS,
  ESCAPE_RESERVATION,
} from "../tests/fixtures/reference-trip-data.js"
import { findEscapeTrip } from "./seed-escape-helpers.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "..")
const util = require(join(root, "pb/pb_hooks/reminders_util.js"))
const timeline = require(join(root, "pb/pb_hooks/timeline_lib.js"))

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
let trip
try {
  trip = findEscapeTrip(trips, ESCAPE_RESERVATION)
} catch (err) {
  console.error(err.message || String(err))
  process.exit(1)
}

const createdBy = util.asId(trip.created_by)
const scopeA =
  process.env.ESCAPE_TIMELINE_SCOPE_ID || util.asId(trip.scope)
if (!createdBy || !scopeA) {
  console.error("trip.created_by and scope required")
  process.exit(1)
}

const start = String(trip.start).slice(0, 10)
const end = String(trip.end).slice(0, 10)
const expanded = timeline.expandCalendar(start, end, DAY_DEFS)

const existingDays = await pb.collection("days").getFullList({
  filter: pb.filter("trip = {:id}", { id: trip.id }),
})
const dayByDateKey = {}
for (const d of existingDays) {
  dayByDateKey[String(d.date).slice(0, 10)] = d
}

let daysCreated = 0
let daysUpdated = 0
const dayRecords = []
for (const def of expanded) {
  const body = {
    scope: scopeA,
    created_by: createdBy,
    trip: trip.id,
    date: def.date,
    kind: def.kind,
    port_name: def.port_name || "",
    country: def.country || "",
    currency: def.currency || "",
    ship_time_offset_min: 0,
  }
  const prev = dayByDateKey[def.date]
  let saved
  if (prev) {
    saved = await pb.collection("days").update(prev.id, body)
    daysUpdated++
  } else {
    saved = await pb.collection("days").create(body)
    daysCreated++
  }
  dayRecords.push(saved)
  dayByDateKey[def.date] = saved
}

const existingOcc = await pb.collection("occasions").getFullList({
  filter: pb.filter("scope = {:s}", { s: scopeA }),
})
function occKey(dayId, kind, startT, label) {
  return [dayId, kind, startT || "", label || ""].join("|")
}
const occIndex = {}
for (const o of existingOcc) {
  occIndex[occKey(o.day, o.kind, o.start, o.label)] = o
}

let occCreated = 0
let occUpdated = 0
const occasionRecords = []
for (const day of dayRecords) {
  const drafts = timeline.materializeOccasionsForDay({
    date: String(day.date).slice(0, 10),
    kind: day.kind,
  })
  for (const draft of drafts) {
    const key = occKey(day.id, draft.kind, draft.start, draft.label)
    const body = {
      scope: scopeA,
      created_by: createdBy,
      day: day.id,
      kind: draft.kind,
      label: draft.label,
      start: draft.start,
      end: draft.end,
      dress_code: draft.dress_code,
      exposure: draft.exposure,
      activity_level: draft.activity_level,
    }
    const prev = occIndex[key]
    let saved
    if (prev) {
      saved = await pb.collection("occasions").update(prev.id, body)
      occUpdated++
    } else {
      saved = await pb.collection("occasions").create(body)
      occCreated++
      occIndex[key] = saved
    }
    occasionRecords.push(saved)
  }
}

// Thin cash-required activities (curated shells only)
function findOcc(date, kind, labelPart) {
  const day = dayByDateKey[date]
  if (!day) return null
  return occasionRecords.find(
    (o) =>
      o.day === day.id &&
      o.kind === kind &&
      (!labelPart || String(o.label || "").includes(labelPart))
  )
}

const activitySpecs = [
  {
    date: "2026-10-04",
    kind: "lunch",
    name: "Café / market",
    cash_required: true,
    cost: 25,
  },
  {
    date: "2026-10-07",
    kind: "transit",
    labelPart: "Ashore",
    name: "Taxi / cable cash buffer",
    cash_required: true,
    cost: 30,
  },
  {
    date: "2026-10-10",
    kind: "lunch",
    name: "Shore cash buffer",
    cash_required: true,
    cost: 40,
  },
]

const existingActs = await pb.collection("activities").getFullList({
  filter: pb.filter("scope = {:s}", { s: scopeA }),
})
function actKey(occId, name) {
  return occId + "|" + (name || "")
}
const actIndex = {}
for (const a of existingActs) {
  actIndex[actKey(a.occasion, a.name)] = a
}

let actCreated = 0
let actUpdated = 0
for (const spec of activitySpecs) {
  const occ = findOcc(spec.date, spec.kind, spec.labelPart)
  if (!occ) continue
  const key = actKey(occ.id, spec.name)
  const body = {
    scope: scopeA,
    created_by: createdBy,
    occasion: occ.id,
    name: spec.name,
    cost: spec.cost,
    cash_required: !!spec.cash_required,
    status: "planned",
  }
  const prev = actIndex[key]
  if (prev) {
    await pb.collection("activities").update(prev.id, body)
    actUpdated++
  } else {
    await pb.collection("activities").create(body)
    actCreated++
  }
}

console.log(
  JSON.stringify(
    {
      ok: true,
      trip: trip.id,
      scope: scopeA,
      days: {
        total: dayRecords.length,
        created: daysCreated,
        updated: daysUpdated,
      },
      occasions: {
        total: occasionRecords.length,
        created: occCreated,
        updated: occUpdated,
      },
      activities: { created: actCreated, updated: actUpdated },
    },
    null,
    2
  )
)
