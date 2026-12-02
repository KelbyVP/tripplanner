/**
 * Production Escape artwork request (Brief 08).
 * Requests trip-wide artwork rows. Live duplicates are skips, not fatal.
 *
 * Env: TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD
 *
 * Partial re-run is safe (requestTrip skip). Does not run the worker.
 * Does not approve rows. Does not write client assets.
 */
import { createRequire } from "node:module"
import { connectAdmin } from "./lib/pb-connect.mjs"
import { resolve } from "node:path"
import { fileURLToPath } from "node:url"
import { findEscapeTrip } from "./seed-escape-helpers.mjs"
import { ESCAPE_RESERVATION } from "./escape-timeline-drafts.mjs"
import {
  seedTripArtwork,
  formatSeedArtworkLog,
} from "./seed-escape-artwork-lib.mjs"

const EMAIL = process.env.TP_ADMIN_EMAIL
const PASS = process.env.TP_ADMIN_PASSWORD

const require = createRequire(import.meta.url)
const asId = require("../pb_hooks/shared/ids_lib.js").asSeedId

async function main() {
  if (!EMAIL || !PASS) {
    console.error("Set TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD")
    process.exit(2)
  }
  const pb = await connectAdmin()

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
