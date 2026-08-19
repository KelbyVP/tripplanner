/**
 * Caption worker. Runs on dad2023 (Brief 09).
 *   node tools/caption-worker.mjs --max-captions 1
 *   node tools/caption-worker.mjs --lease-minutes 10 --provider ollama-local
 *   node tools/caption-worker.mjs --interval-seconds 30
 *   node tools/caption-worker.mjs --hold
 * Default is one pass, then exit. --interval-seconds N>0 loops.
 * --hold is caption-only. First Escape batch does not pass it.
 */
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { getProvider } from "./caption-providers/index.mjs"
import {
  processQueue,
  parseCaptionWorkerFlags,
  claimableFilter,
  shouldContinueLoop,
  snapshotFromDay,
} from "./caption-worker-lib.mjs"
import { connectWorker, runCli } from "./artwork-cli-bootstrap.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "..")
const captionLib = require(join(root, "pb", "pb_hooks", "caption_lib.js"))

function sleepSeconds(n) {
  return new Promise((resolve) => setTimeout(resolve, n * 1000))
}

function asId(val) {
  if (!val) return ""
  if (typeof val === "string") return val
  if (val.id) return String(val.id)
  return ""
}

function dateIso(val) {
  if (val == null || val === "") return ""
  if (typeof val === "string") return String(val).slice(0, 10)
  if (typeof val.toISOString === "function") return val.toISOString().slice(0, 10)
  return String(val).slice(0, 10)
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
  const siblings = await pb.collection("days").getFullList({
    filter: tripId ? 'trip = "' + tripId + '"' : "",
  })
  const occasions = await pb.collection("occasions").getFullList({
    filter: 'day = "' + dayRow.id + '"',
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
  const all = await pb.collection("captions").getFullList()
  return all.filter((r) => r && r.subject_key !== row.subject_key && r.text)
}

async function supersedeOlder(pb, row) {
  const all = await pb.collection("captions").getFullList()
  for (const other of all) {
    if (!other || other.id === row.id) continue
    if (other.subject_key !== row.subject_key) continue
    if (other.role && other.role !== row.role) continue
    if (other.status === "approved" || other.status === "published") {
      await pb.collection("captions").update(other.id, { status: "superseded" })
    }
  }
}

async function runPass(flags, got, pb) {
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
  for (const line of result.log) {
    console.log(
      [line.id, line.subject_key || "", got.id, line.seconds || 0, line.result].join(" ")
    )
  }
}

async function main() {
  const flags = parseCaptionWorkerFlags(process.argv.slice(2))
  const got = getProvider(flags.providerId)
  if (!got.ok) {
    console.error("FAIL caption-worker: " + got.error)
    process.exit(1)
  }
  const pb = await connectWorker()
  let passIndex = 0
  const stop = false
  for (;;) {
    await runPass(flags, got, pb)
    if (
      !shouldContinueLoop({
        intervalSeconds: flags.intervalSeconds,
        passIndex,
        stop,
      })
    ) {
      break
    }
    await sleepSeconds(flags.intervalSeconds)
    passIndex += 1
  }
}

runCli(import.meta.url, main)
