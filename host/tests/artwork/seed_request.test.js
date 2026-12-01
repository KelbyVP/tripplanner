/**
 * Seed trip artwork requests (Brief 08 Stage 4).
 * Live duplicates are cache hits, not seed failures.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"
import {
  seedTripArtwork,
  formatSeedArtworkLog,
} from "../../tools/seed-escape-artwork-lib.mjs"

const root = repoRoot()

describe("seedTripArtwork", () => {
  it("calls requestFn and maps rows/skipped to created/skipped counts (expected)", async () => {
    const pb = { name: "pb" }
    const tripId = "trip1"
    const createdBy = "user1"
    const rows = [{ id: "a" }, { id: "b" }]
    const skipped = [{ id: "s1" }]
    let called
    async function requestFn(...args) {
      called = args
      return { ok: true, rows, skipped }
    }
    const result = await seedTripArtwork(pb, {
      tripId,
      createdBy,
      requestFn,
    })
    assert.equal(called[0], pb)
    assert.deepEqual(called[1], { trip: tripId })
    assert.equal(called[2], createdBy)
    assert.equal(result.ok, true)
    assert.equal(result.created, 2)
    assert.equal(result.skipped, 1)
    assert.deepEqual(result.rows, rows)
    assert.deepEqual(result.skippedRows, skipped)
  })

  it("treats live-duplicate error as a cache-hit skip (expected)", async () => {
    let called = 0
    async function requestFn() {
      called++
      return {
        ok: false,
        code: "LIVE_DUPLICATE",
        error: "live artwork already exists for days:canada/halifax / postcard",
        id: "art1",
      }
    }
    const result = await seedTripArtwork({}, {
      tripId: "trip1",
      createdBy: "user1",
      requestFn,
    })
    assert.equal(called, 1)
    assert.equal(result.ok, true)
    assert.equal(result.created, 0)
    assert.equal(result.skipped, 1)
  })

  it("counts mixed created and skipped rows (edge)", async () => {
    const a = { id: "a" }
    const s1 = { id: "s1" }
    const s2 = { id: "s2" }
    const result = await seedTripArtwork({}, {
      tripId: "trip1",
      createdBy: "user1",
      requestFn: async () => ({ ok: true, rows: [a], skipped: [s1, s2] }),
    })
    assert.equal(result.ok, true)
    assert.equal(result.created, 1)
    assert.equal(result.skipped, 2)
    assert.deepEqual(result.rows, [a])
    assert.deepEqual(result.skippedRows, [s1, s2])
  })

  it("returns a non-duplicate request error unchanged (error)", async () => {
    const result = await seedTripArtwork({}, {
      tripId: "trip1",
      createdBy: "user1",
      requestFn: async () => ({ ok: false, error: "disk full" }),
    })
    assert.equal(result.ok, false)
    assert.equal(result.error, "disk full")
    assert.notEqual(result.skipped, 1)
  })

  it("a duplicate sentence without the code is still a failure (error)", async () => {
    const src = readFileSync(join(root, "host/tools/seed-escape-artwork-lib.mjs"), "utf8")
    assert.doesNotMatch(src, /live artwork already exists/)
    const result = await seedTripArtwork({}, {
      tripId: "trip1",
      createdBy: "user1",
      requestFn: async () => ({
        ok: false,
        error: "live artwork already exists for days:canada/halifax / postcard",
      }),
    })
    assert.equal(result.ok, false)
    assert.match(result.error, /live artwork already exists/)
  })

  it("refuses missing createdBy without calling requestFn (error)", async () => {
    let called = 0
    async function requestFn() {
      called++
      return { ok: true, rows: [], skipped: [] }
    }
    const result = await seedTripArtwork({}, {
      tripId: "trip1",
      requestFn,
    })
    assert.equal(called, 0)
    assert.equal(result.ok, false)
    assert.match(String(result.error), /created_by/)
  })

  it("default requestFn walks an empty trip (boundary)", async () => {
    const pb = {
      collection() {
        return { getFullList: async () => [] }
      },
    }
    const result = await seedTripArtwork(pb, {
      tripId: "trip1",
      createdBy: "user1",
    })
    assert.equal(result.ok, true)
    assert.equal(result.created, 0)
    assert.equal(result.skipped, 0)
  })

  it("treats a missing result or missing rows as empty or failed (error)", async () => {
    const missing = await seedTripArtwork({}, {
      tripId: "trip1",
      createdBy: "user1",
      requestFn: async () => undefined,
    })
    assert.equal(missing.ok, false)
    assert.match(missing.error, /request failed/)
    const noError = await seedTripArtwork({}, {
      tripId: "trip1",
      createdBy: "user1",
      requestFn: async () => ({ ok: false }),
    })
    assert.equal(noError.ok, false)
    assert.match(noError.error, /request failed/)
    const noArrays = await seedTripArtwork({}, {
      tripId: "trip1",
      createdBy: "user1",
      requestFn: async () => ({ ok: true }),
    })
    assert.equal(noArrays.ok, true)
    assert.equal(noArrays.created, 0)
    assert.equal(noArrays.skipped, 0)
    assert.deepEqual(noArrays.rows, [])
    assert.deepEqual(noArrays.skippedRows, [])
    const noOpts = await seedTripArtwork({}, undefined)
    assert.equal(noOpts.ok, false)
    assert.match(noOpts.error, /created_by/)
  })

  it("accepts an empty trip with zero created and zero skipped (boundary)", async () => {
    const result = await seedTripArtwork({}, {
      tripId: "trip1",
      createdBy: "user1",
      requestFn: async () => ({ ok: true, rows: [], skipped: [] }),
    })
    assert.equal(result.ok, true)
    assert.equal(result.created, 0)
    assert.equal(result.skipped, 0)
  })
})

describe("formatSeedArtworkLog", () => {
  it("prints one ASCII created/skipped line", () => {
    assert.equal(
      formatSeedArtworkLog({ created: 3, skipped: 11 }),
      "OK seed-escape-artwork created 3 skipped 11"
    )
    assert.equal(
      formatSeedArtworkLog({}),
      "OK seed-escape-artwork created 0 skipped 0"
    )
    assert.equal(
      formatSeedArtworkLog(undefined),
      "OK seed-escape-artwork created 0 skipped 0"
    )
  })
})

describe("seed-escape-artwork CLI", () => {
  it("finds Escape trip, requests artwork, and does not run the worker (source)", () => {
    const cliSrc = readFileSync(
      join(root, "host/tools/seed-escape-artwork.mjs"),
      "utf8"
    )
    const libSrc = readFileSync(
      join(root, "host/tools/seed-escape-artwork-lib.mjs"),
      "utf8"
    )
    assert.match(cliSrc, /findEscapeTrip/)
    assert.match(cliSrc, /requestArtwork|seedTripArtwork/)
    assert.doesNotMatch(cliSrc, /artwork-worker/)
    assert.doesNotMatch(libSrc, /artwork-worker/)
    assert.doesNotMatch(cliSrc, /approveArtwork|status:\s*["']approved["']/)
    assert.doesNotMatch(libSrc, /approveArtwork|status:\s*["']approved["']/)
    assert.match(cliSrc, /formatSeedArtworkLog|created.*skipped/)
    assert.match(libSrc, /formatSeedArtworkLog|OK seed-escape-artwork created/)
    assert.match(libSrc, /requestArtwork/)
    // This line used to assert the OPPOSITE: that the CLI carried
    // `process.env.TP_URL || "http://100.102.12.105:8091"`. It was pinning the
    // defect TDD step 2.5 removes - the tool wrote to production when TP_URL
    // was unset. It connects through host/tools/lib/pb-connect.mjs now, which
    // has no fallback; host/tests/tools/pb_bootstrap.test.js owns the sweep.
    assert.match(cliSrc, /connectAdmin/)
    assert.doesNotMatch(cliSrc, /100\.102\.12\.105/)
  })
})
