/**
 * Production Escape artwork request (Brief 08).
 * Requests trip-wide artwork rows. Live duplicates are skips, not fatal.
 *
 * Env: TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD
 *
 * Partial re-run is safe (requestTrip skip). After created rows this
 * CLI starts one hidden worker pass. Does not approve rows. Does
 * not write client assets.
 */
import PocketBase from "pocketbase"
import { spawn } from "node:child_process"
import { existsSync } from "node:fs"
import { resolve } from "node:path"
import { fileURLToPath } from "node:url"
import { findEscapeTrip } from "./seed-escape-helpers.mjs"
import { ESCAPE_RESERVATION } from "./escape-timeline-drafts.mjs"
import {
  seedTripArtwork,
  formatSeedArtworkLog,
} from "./seed-escape-artwork-lib.mjs"
import {
  shouldWakeWorker,
  wakeArtworkWorker,
  artworkWorkerRunnerPath,
} from "./artwork-request-lib.mjs"

const URL = process.env.TP_URL || "http://100.102.12.105:8091"
const EMAIL = process.env.TP_ADMIN_EMAIL
const PASS = process.env.TP_ADMIN_PASSWORD

function startRegisteredArtworkTask() {
  const runner = artworkWorkerRunnerPath(process.env)
  if (!runner || !existsSync(runner)) {
    throw new Error("artwork worker runner missing: " + runner)
  }
  const child = spawn(
    "powershell.exe",
    [
      "-NoProfile",
      "-ExecutionPolicy",
      "Bypass",
      "-WindowStyle",
      "Hidden",
      "-File",
      runner,
    ],
    { detached: true, stdio: "ignore", windowsHide: true }
  )
  child.unref()
}

function asId(value) {
  if (!value) return ""
  if (typeof value === "string") return value
  return value.id || ""
}

async function main() {
  if (!EMAIL || !PASS) {
    console.error("Set TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD")
    process.exit(2)
  }
  const pb = new PocketBase(URL)
  pb.autoCancellation(false)
  await pb.collection("_superusers").authWithPassword(EMAIL, PASS)

  const trips = await pb.collection("trips").getFullList()
  const trip = findEscapeTrip(trips, ESCAPE_RESERVATION)
  const createdBy = asId(trip.created_by)
  if (!createdBy) {
    console.error("trip.created_by required")
    process.exit(1)
  }

  const result = await seedTripArtwork(pb, {
    tripId: trip.id,
    createdBy,
  })
  if (!result.ok) {
    console.error("FAIL seed-escape-artwork: " + result.error)
    process.exit(1)
  }
  console.log(formatSeedArtworkLog(result))
  if (shouldWakeWorker(result)) {
    const woke = wakeArtworkWorker({ startTask: startRegisteredArtworkTask })
    if (!woke.ok) {
      console.error("WARN seed-escape-artwork wake: " + woke.error)
    }
  }
}

const isMain =
  process.argv[1] &&
  resolve(process.argv[1]) === fileURLToPath(import.meta.url)

if (isMain) {
  main().catch((err) => {
    console.error(err.message || err)
    process.exit(1)
  })
}

export { main }
