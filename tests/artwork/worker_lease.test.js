/**
 * Seam 5b — worker lease (Brief 08).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { generate as fakeGenerate } from "../../tools/artwork-providers/fake.mjs"
import {
  reclaimExpired,
  leaseExpiry,
  canLease,
  claimableFilter,
} from "../../tools/pipeline/lease.mjs"
import {
  processQueue,
  pickRequested,
  classifyGenerateResult,
  renderSizeFor,
  parseWorkerFlags,
  artworkImageFile,
  attachArtworkFile,
  hashBytes,
  parseParamsJson,
} from "../../tools/artwork-worker-lib.mjs"
import { connectWorker } from "../../tools/artwork-cli-bootstrap.mjs"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { store, hashOf, requested, resultOrStatus } from "./worker_support.js"

const require = createRequire(import.meta.url)
const promptLib = require(
  join(dirname(fileURLToPath(import.meta.url)), "../../pb/pb_hooks/artwork_prompt_lib.js")
)

describe("lease", () => {
  it("reclaimExpired ignores a live lease", () => {
    const now = new Date("2026-08-13T12:00:00Z")
    const rows = [
      {
        id: "a",
        status: "generating",
        lease_expires: "2026-08-13T13:00:00Z",
      },
      {
        id: "b",
        status: "generating",
        lease_expires: "2026-08-13T11:00:00Z",
      },
    ]
    assert.deepEqual(
      reclaimExpired(rows, now).map((r) => r.id),
      ["b"]
    )
  })

  it("leaseExpiry and reclaimExpired accept a string now (edge)", () => {
    const iso = leaseExpiry("2026-08-13T12:00:00.000Z", null)
    assert.match(iso, /2026-08-13T12:20/)
    assert.deepEqual(reclaimExpired(null, "2026-08-13T12:00:00Z"), [])
    assert.deepEqual(
      reclaimExpired(
        [{ id: "x", status: "requested", lease_expires: "2026-08-13T11:00:00Z" }],
        "2026-08-13T12:00:00Z"
      ),
      []
    )
    assert.deepEqual(
      reclaimExpired(
        [{ id: "y", status: "generating" }],
        "2026-08-13T12:00:00Z"
      ),
      []
    )
  })

  it("a lost lease race is a skip, not a second generate (error)", async () => {
    const s = store([requested("r1")])
    let generated = 0
    const result = await processQueue({
      rows: s.rows(),
      provider: {
        id: "fake",
        generate: async (args) => {
          generated += 1
          return fakeGenerate(args)
        },
      },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: s.attachFile,
      getRow: async () => ({
        ...requested("r1"),
        status: "generating",
        lease_token: "other-worker",
        lease_expires: "2099-01-01T00:00:00Z",
      }),
    })
    assert.equal(generated, 0)
    assert.ok(result.log.some((l) => l.result === "skipped"))
  })

  it("claimableFilter names requested and expired generating (expected)", () => {
    const now = new Date("2026-08-13T12:00:00Z")
    const filter = claimableFilter(now)
    assert.match(filter, /requested/)
    assert.match(filter, /generating/)
    assert.match(filter, /lease_expires/)
    assert.equal(canLease(requested("r1"), now), true)
    assert.equal(
      canLease(
        {
          status: "generating",
          lease_expires: "2026-08-13T11:00:00Z",
          lease_token: "old",
        },
        now
      ),
      true
    )
    assert.equal(
      canLease(
        {
          status: "generating",
          lease_expires: "2026-08-13T13:00:00Z",
          lease_token: "live",
        },
        now
      ),
      false
    )
  })

  it("canLease accepts requested and expired generating (edge)", () => {
    const now = new Date("2026-08-13T12:00:00Z")
    assert.equal(canLease(null, now), false)
    assert.equal(canLease({ status: "requested" }, now), true)
    assert.equal(
      canLease({ status: "generating", lease_expires: "2026-08-13T11:00:00Z" }, now),
      true
    )
    assert.equal(
      canLease({ status: "generating", lease_expires: "2026-08-13T13:00:00Z" }, now),
      false
    )
    assert.equal(canLease({ status: "generating" }, now), false)
    assert.equal(canLease({ status: "review" }, now), false)
    assert.equal(
      canLease(
        { status: "generating", lease_expires: "2026-08-13T11:00:00Z" },
        "2026-08-13T12:00:00Z"
      ),
      true
    )
  })

  it("getRow null or not generating after the lease is skipped (error)", async () => {
    async function run(second) {
      const s = store([requested("r1")])
      let n = 0
      let generated = 0
      const result = await processQueue({
        rows: s.rows(),
        provider: {
          id: "fake",
          generate: async (args) => {
            generated += 1
            return fakeGenerate(args)
          },
        },
        now: new Date("2026-08-13T12:00:00Z"),
        maxImages: 1,
        leaseMinutes: 20,
        updateRow: s.updateRow,
        attachFile: s.attachFile,
        getRow: async () => {
          n += 1
          if (n === 1) return requested("r1")
          return second
        },
      })
      return { result, generated }
    }

    const missing = await run(null)
    assert.equal(missing.generated, 0)
    assert.ok(missing.result.log.some((l) => l.result === "skipped"))

    const wrongStatus = await run({ ...requested("r1"), status: "requested" })
    assert.equal(wrongStatus.generated, 0)
    assert.ok(wrongStatus.result.log.some((l) => l.result === "skipped"))

    const unparsed = await run({
      ...requested("r1"),
      status: "generating",
      lease_token: "other",
      lease_expires: "not-a-date",
    })
    assert.equal(unparsed.generated, 0)
    assert.ok(unparsed.result.log.some((l) => l.result === "skipped"))

    const otherToken = await run({
      ...requested("r1"),
      status: "generating",
      lease_token: "other-worker",
      lease_expires: "2026-08-13T12:20:00.000Z",
    })
    assert.equal(otherToken.generated, 0)
    assert.ok(otherToken.result.log.some((l) => l.result === "skipped"))
  })

  it("getRow after lease proceeds when the lease_token matches (expected)", async () => {
    const now = new Date("2026-08-13T12:00:00Z")
    const s = store([requested("r1")])
    let n = 0
    let written
    const orig = s.updateRow
    s.updateRow = async (id, patch) => {
      if (patch.lease_token) written = patch.lease_token
      return orig(id, patch)
    }
    const result = await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: fakeGenerate },
      now,
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: s.attachFile,
      getRow: async () => {
        n += 1
        if (n === 1) return requested("r1")
        return {
          ...requested("r1"),
          status: "generating",
          lease_token: written,
          lease_expires: leaseExpiry(now, 20),
        }
      },
    })
    assert.equal(s.get("r1").status, "approved")
    assert.ok(result.log.some((l) => l.result === "approved"))
    assert.ok(written)
    assert.match(String(written), /^[0-9a-f]{32}$/)
  })

  it("getRow that returns null before the lease is skipped (error)", async () => {
    const s = store([requested("r1")])
    let generated = 0
    const result = await processQueue({
      rows: s.rows(),
      provider: {
        id: "fake",
        generate: async (args) => {
          generated += 1
          return fakeGenerate(args)
        },
      },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: s.attachFile,
      getRow: async () => null,
    })
    assert.equal(generated, 0)
    assert.ok(result.log.some((l) => l.result === "skipped"))
  })

})
