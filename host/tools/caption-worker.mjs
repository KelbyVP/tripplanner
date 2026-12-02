/**
 * Caption worker. Runs on dad2023 (Brief 09).
 *   node host/tools/caption-worker.mjs --max-captions 1
 *   node host/tools/caption-worker.mjs --lease-minutes 10 --provider ollama-local
 *   node host/tools/caption-worker.mjs --interval-seconds 30
 *   node host/tools/caption-worker.mjs --hold
 * Default is one pass, then exit. --interval-seconds N>0 loops.
 * --hold is caption-only. First Escape batch does not pass it.
 */
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { applyPbFilter } from "./artwork-request-lib.mjs"
import { captionLib } from "./caption-hooks.mjs"
import { getProvider } from "./caption-providers/index.mjs"
import {
  processQueue,
  parseCaptionWorkerFlags,
  claimableFilter,
  shouldContinueLoop,
  snapshotFromDay,
} from "./caption-worker-lib.mjs"
import { logQueueResult, runCli, runWorkerMain } from "./artwork-cli-bootstrap.mjs"

const require = createRequire(import.meta.url)
const hookRoot = join(dirname(fileURLToPath(import.meta.url)), "../pb_hooks")
const resolve = require(join(hookRoot, "pipeline/resolve.js"))
const descriptors = require(join(hookRoot, "pipeline/descriptors.js"))
const dateIso = resolve.dateIso
const asId = resolve.asId

// A date key repeats on the next trip. Scope is the other wall.
function partitionName() {
  return descriptors.CAPTION_DESCRIPTOR.partitionField
}

function samePartitionAndScope(row, other) {
  const field = partitionName()
  return asId(other[field]) === asId(row[field]) && asId(other.scope) === asId(row.scope)
}

function captionScopeFilter(pb, row) {
  const field = partitionName()
  const params = { scope: asId(row && row.scope) }
  params[field] = asId(row && row[field])
  return applyPbFilter(pb, field + " = {:" + field + "} && scope = {:scope}", params)
}

async function loadSnapshot(pb, row) {
  const dayRow = await pb.collection("days").getOne(row.subject_id)
  const tripId = asId(dayRow.trip)
  let tripStart = ""
  if (tripId) {
    try {
      const trip = await pb.collection("trips").getOne(tripId)
      tripStart = dateIso(trip.start)
    } catch (err) {
      tripStart = ""
    }
  }
  const field = partitionName()
  const siblings = await pb.collection("days").getFullList({
    filter: tripId
      ? applyPbFilter(pb, field + " = {:" + field + "}", { [field]: tripId })
      : "",
  })
  const occasions = await pb.collection("occasions").getFullList({
    filter: applyPbFilter(pb, "day = {:day}", { day: dayRow.id }),
  })
  const day = {
    id: dayRow.id,
    date: dateIso(dayRow.date),
    kind: dayRow.kind,
    place_name: dayRow.place_name,
    country: dayRow.country,
    currency: dayRow.currency,
    segment_time_offset_min: dayRow.segment_time_offset_min,
    trip: tripId,
  }
  return snapshotFromDay(
    day,
    occasions.map((o) => ({
      id: o.id,
      label: o.label,
      kind: o.kind,
      start: o.start,
      title: o.label || o.kind,
    })),
    siblings.map((d) => ({
      id: d.id,
      date: dateIso(d.date),
      kind: d.kind,
      place_name: d.place_name,
      country: d.country,
      trip: asId(d.trip),
    })),
    tripStart,
    captionLib
  )
}

async function loadLedger(pb, row) {
  const all = await pb.collection("captions").getFullList({
    filter: captionScopeFilter(pb, row),
  })
  return all.filter(
    (r) => r && samePartitionAndScope(row, r) && r.subject_key !== row.subject_key && r.text
  )
}

async function supersedeOlder(pb, row) {
  const all = await pb.collection("captions").getFullList({
    filter: captionScopeFilter(pb, row),
  })
  for (const other of all) {
    if (!other || other.id === row.id) continue
    if (!samePartitionAndScope(row, other)) continue
    if (other.subject_key !== row.subject_key) continue
    if (other.role && other.role !== row.role) continue
    if (other.status === "approved" || other.status === "published") {
      await pb.collection("captions").update(other.id, { status: "superseded" })
    }
  }
}

export async function runPass(flags, got, pb) {
  const now = new Date()
  const rows = await pb.collection("captions").getFullList({
    filter: claimableFilter(now),
  })
  const result = await processQueue({
    rows,
    provider: { id: got.id, generate: got.generate },
    now,
    maxCaptions: flags.maxCaptions,
    leaseMinutes: flags.leaseMinutes,
    hold: flags.hold,
    updateRow: async (id, patch) => {
      await pb.collection("captions").update(id, patch)
    },
    getRow: async (id) => pb.collection("captions").getOne(id),
    loadSnapshot: (row) => loadSnapshot(pb, row),
    loadLedger: (row) => loadLedger(pb, row),
    supersedeOlder: (row) => supersedeOlder(pb, row),
  })
  logQueueResult(result, got.id)
}

runCli(import.meta.url, () =>
  runWorkerMain({
    argv: process.argv.slice(2),
    label: "caption-worker",
    parseFlags: parseCaptionWorkerFlags,
    getProvider,
    shouldContinueLoop,
    runPass,
  })
)
