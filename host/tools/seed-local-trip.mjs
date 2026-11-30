/**
 * Seed a LOCAL instance with the Escape trip, then print the ids a pipeline run
 * needs.
 *
 *   node host/tools/seed-local-trip.mjs        (TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD)
 *
 * WHY THIS EXISTS
 * ---------------
 * host/tools/seed-escape-timeline.mjs upserts days, occasions and activities onto an
 * EXISTING trip: it finds the Escape by reservation and fails when there is
 * none. On a fresh local instance there is none - no users, no scopes, no trip -
 * so nothing in host/tools/ could put a walk pipeline in front of nine port days.
 *
 * WHAT IT DOES NOT DO
 * -------------------
 * It does not build an itinerary. `trips` is created in exactly one place in
 * this repo, tests/fixtures/reference-trip.js, from the same day drafts the
 * production seed uses (host/tools/escape-timeline-drafts.mjs). A second copy here
 * would be a second Escape calendar to keep in step, which is the drift class
 * this whole branch is unwinding. So this file is a thin bootstrap over that
 * engine: seed, then report ids.
 *
 * LOOPBACK ONLY, AND FAIL CLOSED
 * ------------------------------
 * This script CREATES users, scopes and a trip. Pointed at the production
 * instance it would write four fixture travelers into the real database, so it
 * refuses any TP_URL that is not loopback and says so. That refusal is the
 * whole reason the check is here rather than in the caller.
 */
import PocketBase from "pocketbase"
import { seedReferenceTrip } from "../tests/fixtures/reference-trip.js"

/** A local asset worker, not kelby@ or jill@. */
const LOCAL_WORKER_EMAIL = "asset-worker@tripplanner.local"
const LOCAL_WORKER_PASSWORD = "TestPass-AssetWorker-2026!"

const url = process.env.TP_URL || ""
const email = process.env.TP_ADMIN_EMAIL
const password = process.env.TP_ADMIN_PASSWORD

if (!email || !password) {
  console.error("Set TP_URL, TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD")
  process.exit(2)
}

/** http://127.0.0.1:PORT or http://localhost:PORT, and nothing else. */
const LOOPBACK = /^https?:\/\/(127\.0\.0\.1|localhost)(:\d+)?\/?$/
if (!LOOPBACK.test(url)) {
  console.error(
    "refusing to seed " +
      (url || "(no TP_URL)") +
      ": this script creates users, scopes and a trip, so it runs against a " +
      "loopback instance only"
  )
  process.exit(2)
}

const seeded = await seedReferenceTrip(url, { email, password })

const pb = new PocketBase(url)
pb.autoCancellation(false)
await pb.collection("_superusers").authWithPassword(email, password)
const workerUser = await pb.collection("users").create({
  email: LOCAL_WORKER_EMAIL,
  password: LOCAL_WORKER_PASSWORD,
  passwordConfirm: LOCAL_WORKER_PASSWORD,
  emailVisibility: true,
  display_name: "Asset worker",
  verified: true,
})
await pb.collection("asset_workers").create({ user: workerUser.id })

console.log(
  JSON.stringify(
    {
      ok: true,
      url,
      trip: seeded.trip,
      scope: seeded.scopes.A,
      created_by: seeded.users.kelby.id,
      days: seeded.days.length,
      users: {
        kelby: seeded.users.kelby.id,
        jill: seeded.users.jill.id,
      },
      /**
       * The asset workers authenticate as a USER, not as the superuser
       * (host/tools/artwork-cli-bootstrap.mjs connectWorker), because a worker is
       * held to the same scope rules as a person. Without these two values the
       * local instance can request and review but cannot generate, which is
       * most of the pipeline missing.
       */
      worker: {
        email: workerUser.email,
        password: LOCAL_WORKER_PASSWORD,
      },
    },
    null,
    2
  )
)
