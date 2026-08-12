/**
 * Production Escape timeline upsert (Brief 05).
 * Days + occasions + thin activities on Scope A via shared drafts + upsertByKey.
 *
 * Env: TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD
 * Optional: ESCAPE_TIMELINE_SCOPE_ID (trip Scope A); else trip.scope.
 *
 * Partial failure: re-run is safe (idempotent natural keys). No multi-writer.
 */
import PocketBase from "pocketbase"
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import { findEscapeTrip } from "./seed-escape-helpers.mjs"
import {
  ESCAPE_RESERVATION,
  buildEscapeDayDrafts,
  buildEscapeOccasionDrafts,
  ESCAPE_ACTIVITY_SPECS,
} from "./escape-timeline-drafts.mjs"
import { upsertByKey, indexByKey } from "./pb-upsert.mjs"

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

const dayDrafts = buildEscapeDayDrafts()
const occasionDrafts = buildEscapeOccasionDrafts(dayDrafts)

// --- days: key = date ---
const existingDays = await pb.collection("days").getFullList({
  filter: pb.filter("trip = {:id}", { id: trip.id }),
})
const dayIndex = indexByKey(existingDays, (d) =>
  String(d.date).slice(0, 10)
)

let daysCreated = 0
let daysUpdated = 0
const dayByDate = {}
for (const def of dayDrafts) {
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
  const { saved, created } = await upsertByKey(
    pb,
    "days",
    dayIndex,
    def.date,
    body
  )
  if (created) daysCreated++
  else daysUpdated++
  dayByDate[def.date] = saved
}

// --- occasions: key = dayId|kind|start (template uniqueness); load by escape day ids ---
const escapeDayIds = Object.values(dayByDate).map((d) => d.id)
const existingOcc = await pb.collection("occasions").getFullList({
  filter: pb.filter("scope = {:s}", { s: scopeA }),
})
const occOnEscape = existingOcc.filter((o) =>
  escapeDayIds.includes(util.asId(o.day))
)
const occIndex = indexByKey(occOnEscape, (o) =>
  timeline.occasionDraftKey(o.day, { kind: o.kind, start: o.start })
)

let occCreated = 0
let occUpdated = 0
/** date|template_id → saved occasion */
const occByTemplate = {}
for (const draft of occasionDrafts) {
  const day = dayByDate[draft.date]
  if (!day) continue
  const key = timeline.occasionDraftKey(day.id, draft)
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
  const { saved, created } = await upsertByKey(
    pb,
    "occasions",
    occIndex,
    key,
    body
  )
  if (created) occCreated++
  else occUpdated++
  occByTemplate[draft.date + "|" + draft.template_id] = saved
}

// --- activities: key = occasionId|name; resolve occasion via template_id ---
const existingActs = await pb.collection("activities").getFullList({
  filter: pb.filter("scope = {:s}", { s: scopeA }),
})
const actOnEscape = existingActs.filter((a) => {
  const oid = util.asId(a.occasion)
  return Object.values(occByTemplate).some((o) => o.id === oid)
})
const actIndex = indexByKey(
  actOnEscape,
  (a) => util.asId(a.occasion) + "|" + (a.name || "")
)

let actCreated = 0
let actUpdated = 0
for (const spec of ESCAPE_ACTIVITY_SPECS) {
  const occ = occByTemplate[spec.date + "|" + spec.template_id]
  if (!occ) continue
  const key = occ.id + "|" + spec.name
  const body = {
    scope: scopeA,
    created_by: createdBy,
    occasion: occ.id,
    name: spec.name,
    cost: spec.cost,
    cash_required: !!spec.cash_required,
    status: spec.status || "planned",
  }
  if (spec.booking_ref) body.booking_ref = spec.booking_ref
  // place links optional; production may not have place rows — skip if unknown
  const { created } = await upsertByKey(pb, "activities", actIndex, key, body)
  if (created) actCreated++
  else actUpdated++
}

console.log(
  JSON.stringify(
    {
      ok: true,
      trip: trip.id,
      scope: scopeA,
      days: {
        total: dayDrafts.length,
        created: daysCreated,
        updated: daysUpdated,
      },
      occasions: {
        total: occasionDrafts.length,
        created: occCreated,
        updated: occUpdated,
      },
      activities: { created: actCreated, updated: actUpdated },
      note: "partial failure: re-run is safe (idempotent natural keys)",
    },
    null,
    2
  )
)
