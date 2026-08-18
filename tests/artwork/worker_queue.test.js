/**
 * Seam 5 — worker to queue against the fake provider (Brief 08).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { generate as fakeGenerate } from "../../tools/artwork-providers/fake.mjs"
import {
  processQueue,
  pickRequested,
  reclaimExpired,
  classifyGenerateResult,
  renderSizeFor,
  leaseExpiry,
  parseWorkerFlags,
  artworkImageFile,
  attachArtworkFile,
  hashBytes,
  canLease,
  claimableFilter,
  parseParamsJson,
} from "../../tools/artwork-worker-lib.mjs"
import { connectWorker } from "../../tools/artwork-cli-bootstrap.mjs"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { store, hashOf, requested } from "./worker_support.js"

const require = createRequire(import.meta.url)
const promptLib = require(
  join(dirname(fileURLToPath(import.meta.url)), "../../pb/pb_hooks/artwork_prompt_lib.js")
)

describe("processQueue", () => {
  it("one requested row is leased, generated, moved to approved (expected)", async () => {
    const s = store([requested("r1")])
    let attached = 0
    const result = await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: fakeGenerate },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: async (id, bytes, fields) => {
        attached += 1
        return s.attachFile(id, bytes, fields)
      },
    })
    assert.equal(result.processed, 1)
    assert.equal(attached, 1)
    const row = s.get("r1")
    assert.equal(row.status, "approved")
    assert.equal(row.provider_id, "fake")
    assert.equal(row.model_id, "fake")
    assert.ok(row.prompt)
    assert.ok(row.prompt_hash)
    assert.equal(row.prompt_version, 1)
    assert.equal(row.style_version, "2026.08.1")
    assert.equal(row.seed, 1)
    assert.equal(row.image_sha256.length, 64)
    const fake = await fakeGenerate({
      prompt: "Halifax",
      negative: "text",
      seed: 1,
      width: 1536,
      height: 1024,
      params: {},
    })
    assert.equal(row.image_sha256, hashOf(fake.bytes))
    assert.deepEqual(row.source_media, [])
    assert.equal(
      row.input_sha256,
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
    )
  })

  it("a lease already held and unexpired is skipped (edge)", async () => {
    const s = store([
      {
        ...requested("r1"),
        status: "generating",
        lease_token: "held-1",
        lease_expires: "2026-08-13T13:00:00Z",
      },
    ])
    const result = await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: fakeGenerate },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
    })
    assert.equal(s.get("r1").status, "generating")
    assert.ok(result.log.some((l) => l.result === "skipped"))
  })

  it("an expired lease is reclaimed and attempt raised (edge)", async () => {
    const s = store([
      {
        ...requested("r1"),
        status: "generating",
        lease_token: "old-1",
        lease_expires: "2026-08-13T11:00:00Z",
        attempt: 1,
      },
    ])
    await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: fakeGenerate },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: s.attachFile,
    })
    const row = s.get("r1")
    assert.ok(row.attempt >= 2)
    assert.equal(row.status, "approved")
  })

  it("--max-images 1 with three rows processes exactly one (edge)", async () => {
    const s = store([requested("r1"), requested("r2"), requested("r3")])
    const result = await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: fakeGenerate },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: s.attachFile,
    })
    assert.equal(result.processed, 1)
    const approved = s.rows().filter((r) => r.status === "approved")
    const still = s.rows().filter((r) => r.status === "requested")
    assert.equal(approved.length, 1)
    assert.equal(still.length, 2)
  })

  it("no rows is a clean exit (edge)", async () => {
    const s = store([])
    const result = await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: fakeGenerate },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
    })
    assert.equal(result.ok, true)
    assert.equal(result.processed, 0)
  })

  it("provider throw writes failed with the error and raised attempt (error)", async () => {
    const s = store([requested("r1")])
    const boom = async () => {
      throw new Error("cuda oom")
    }
    await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: boom },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
    })
    const row = s.get("r1")
    assert.equal(row.status, "failed")
    assert.match(row.error, /cuda oom/)
    assert.equal(row.attempt, 2)
    assert.equal(row.lease_expires, "")
  })

  it("provider timeout writes failed and releases the lease (error)", async () => {
    const s = store([requested("r1")])
    const timeout = async () => {
      throw new Error("provider timed out")
    }
    await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: timeout },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
    })
    const row = s.get("r1")
    assert.equal(row.status, "failed")
    assert.match(row.error, /timed out/)
    assert.equal(row.lease_expires, "")
  })

  it("wrong pixel size fails and names the size (error)", async () => {
    const s = store([requested("r1")])
    const bad = async (args) =>
      fakeGenerate({ ...args, params: { wrongSize: true } })
    await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: bad },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
    })
    const row = s.get("r1")
    assert.equal(row.status, "failed")
    assert.match(row.error, /wrong size/)
  })

  it("zero bytes fails with no file attached (boundary)", async () => {
    const s = store([requested("r1")])
    let attached = false
    const zero = async (args) =>
      fakeGenerate({ ...args, params: { zeroBytes: true } })
    await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: zero },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: async () => {
        attached = true
      },
    })
    const row = s.get("r1")
    assert.equal(row.status, "failed")
    assert.match(row.error, /zero bytes/)
    assert.equal(attached, false)
  })

  it("missing seed is stamped before generate and persisted on generating (error)", async () => {
    const row = requested("r1", { prompt_hash: "abc" })
    delete row.seed
    const s = store([row])
    const patches = []
    const orig = s.updateRow
    s.updateRow = async (id, patch) => {
      patches.push({ ...patch })
      return orig(id, patch)
    }
    let usedSeed
    await processQueue({
      rows: s.rows(),
      provider: {
        id: "fake",
        generate: async (args) => {
          usedSeed = args.seed
          return fakeGenerate(args)
        },
      },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: s.attachFile,
    })
    const expected = promptLib.seedFor(
      "days:canada/halifax",
      "postcard",
      "abc",
      1
    )
    assert.equal(usedSeed, expected)
    const generating = patches.find((p) => p.status === "generating")
    assert.ok(generating)
    assert.equal(generating.seed, expected)
    assert.equal(s.get("r1").seed, expected)
  })

  it("generate success without attachFile fails the row (error)", async () => {
    const s = store([requested("r1")])
    const result = await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: fakeGenerate },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
    })
    const row = s.get("r1")
    assert.equal(row.status, "failed")
    assert.match(row.error, /attachFile required/)
    assert.ok(result.log.some((l) => l.error === "attachFile required"))
  })
})

