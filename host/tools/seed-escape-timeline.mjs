/**
 * Production Escape timeline upsert (Brief 05).
 * Days + occasions + thin activities on Scope A via shared drafts + upsertByKey.
 *
 * Env: TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD
 * Optional: ESCAPE_TIMELINE_SCOPE_ID (trip Scope A); else trip.scope.
 *
 * Re-run is safe (idempotent natural keys). No multi-writer.
 *
 * Every record that fails or is skipped is NAMED in the summary (collection,
 * natural key, reason), `ok` is false when any is, and the exit code follows
 * `ok`. host/tools/lib/seed-report.mjs enforces the reconciliation: a record this
 * script loses track of makes the report throw rather than print beside it.
 */
import { connectAdmin } from "./lib/pb-connect.mjs"
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import { findEscapeTrip } from "./seed-escape-helpers.mjs"
import {
  ESCAPE_RESERVATION,
  buildEscapeDayDrafts,
  buildEscapeOccasionDrafts,
  escapeDayBodies,
  escapeSegmentBodies,
  segmentDraftKey,
  ESCAPE_ACTIVITY_SPECS,
} from "./escape-timeline-drafts.mjs"
import { upsertByKey, indexByKey } from "./pb-upsert.mjs"
import { buildSeedReport } from "./lib/seed-report.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const util = require(join(root, "host/pb_hooks/reminders_util.js"))
const timeline = require(join(root, "host/pb_hooks/shared/timeline_lib.js"))

const EMAIL = process.env.TP_ADMIN_EMAIL
const PASS = process.env.TP_ADMIN_PASSWORD
if (!EMAIL || !PASS) {
  console.error("Set TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD")
  process.exit(2)
}

const pb = await connectAdmin()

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
const dayBodies = escapeDayBodies({
  scopeId: scopeA,
  createdBy,
  tripId: trip.id,
})

// --- days: key = date ---
const existingDays = await pb.collection("days").getFullList({
  filter: pb.filter("trip = {:id}", { id: trip.id }),
})
const dayIndex = indexByKey(existingDays, (d) =>
  String(d.date).slice(0, 10)
)

/** Every record that failed or was skipped: {collection, key, reason}. */
const failures = []

function reasonOf(err) {
  const data = err && err.response && err.response.data
  const msg = err && err.message ? err.message : String(err)
  return data ? msg + " " + JSON.stringify(data) : msg
}

let daysCreated = 0
let daysUpdated = 0
const dayByDate = {}
for (const body of dayBodies) {
  try {
    const { saved, created } = await upsertByKey(
      pb,
      "days",
      dayIndex,
      body.date,
      body
    )
    if (created) daysCreated++
    else daysUpdated++
    dayByDate[body.date] = saved
  } catch (err) {
    failures.push({
      collection: "days",
      key: body.date,
      reason: "upsert failed: " + reasonOf(err),
    })
  }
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
  if (!day) {
    failures.push({
      collection: "occasions",
      key: draft.date + "|" + draft.template_id,
      reason: "day row missing for " + draft.date + " (its upsert failed above)",
    })
    continue
  }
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
  try {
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
  } catch (err) {
    failures.push({
      collection: "occasions",
      key: draft.date + "|" + draft.template_id,
      reason: "upsert failed: " + reasonOf(err),
    })
  }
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
  if (!occ) {
    failures.push({
      collection: "activities",
      key: spec.date + "|" + spec.template_id + "|" + spec.name,
      reason:
        "occasion row missing for template " +
        spec.date + "|" + spec.template_id +
        " (its upsert failed or was skipped above)",
    })
    continue
  }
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
  try {
    const { created } = await upsertByKey(pb, "activities", actIndex, key, body)
    if (created) actCreated++
    else actUpdated++
  } catch (err) {
    failures.push({
      collection: "activities",
      key: spec.date + "|" + spec.template_id + "|" + spec.name,
      reason: "upsert failed: " + reasonOf(err),
    })
  }
}

// --- segments: key = kind|start ---
// K-12. Migration 021 (G.5) is a MOVE: it copies `trips.ship` onto this trip's
// segments and then drops the column. A trip with no segment row gives the
// move nowhere to land, and the journal's vehicle token goes empty on the
// first server carrying 021 - a 200, no error, a blank line. Nothing under
// host/tools/ created a segment row before this block; the only writer was the
// reference fixture, which refuses to run against production. The seed that
// owns this trip's days owns its legs.
const segmentBodies = escapeSegmentBodies({
  scopeId: scopeA,
  createdBy,
  tripId: trip.id,
})
const existingSegments = await pb.collection("segments").getFullList({
  filter: pb.filter("trip = {:id}", { id: trip.id }),
})
const segmentIndex = indexByKey(existingSegments, segmentDraftKey)

let segsCreated = 0
let segsUpdated = 0
for (const body of segmentBodies) {
  const key = segmentDraftKey(body)
  try {
    const { created } = await upsertByKey(pb, "segments", segmentIndex, key, body)
    if (created) segsCreated++
    else segsUpdated++
  } catch (err) {
    failures.push({
      collection: "segments",
      key,
      reason: "upsert failed: " + reasonOf(err),
    })
  }
}

const { report, exitCode } = buildSeedReport({
  trip: trip.id,
  scope: scopeA,
  days: {
    total: dayBodies.length,
    created: daysCreated,
    updated: daysUpdated,
  },
  occasions: {
    total: occasionDrafts.length,
    created: occCreated,
    updated: occUpdated,
  },
  activities: {
    total: ESCAPE_ACTIVITY_SPECS.length,
    created: actCreated,
    updated: actUpdated,
  },
  segments: {
    total: segmentBodies.length,
    created: segsCreated,
    updated: segsUpdated,
  },
  failures,
})
console.log(JSON.stringify(report, null, 2))
process.exitCode = exitCode
