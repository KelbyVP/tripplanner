/**
 * Seam 5c — worker helpers (Brief 08).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { generate as fakeGenerate } from "../../tools/artwork-providers/fake.mjs"
import {
  reclaimExpired,
  shouldContinueLoop,
  canLease,
  claimableFilter,
  parseParamsJson,
  leaseExpiry,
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

describe("helpers", () => {
  it("pickRequested is oldest first", () => {
    const rows = [
      requested("r2", { created: "2026-08-13 11:00:00" }),
      requested("r1", { created: "2026-08-13 10:00:00" }),
    ]
    assert.equal(pickRequested(rows, 1)[0].id, "r1")
  })

  it("classifyGenerateResult names a size miss", () => {
    const r = classifyGenerateResult(
      { bytes: new Uint8Array([1]), width: 1, height: 1 },
      { width: 2, height: 2 }
    )
    assert.equal(r.ok, false)
    assert.match(r.error, /1x1/)
    assert.equal(classifyGenerateResult(null, { width: 1, height: 1 }).ok, false)
    assert.equal(
      classifyGenerateResult({ width: 1, height: 1 }, { width: 1, height: 1 }).ok,
      false
    )
    assert.equal(
      classifyGenerateResult(
        { bytes: new Uint8Array([1]), width: 2, height: 1 },
        { width: 2, height: 2 }
      ).ok,
      false
    )
    assert.equal(
      classifyGenerateResult(
        { bytes: new Uint8Array([1]), width: 1, height: 2 },
        { width: 2, height: 2 }
      ).ok,
      false
    )
    assert.equal(
      classifyGenerateResult(
        { bytes: new Uint8Array([1]), width: 2, height: 2 },
        { width: 2, height: 2 }
      ).ok,
      true
    )
  })

  it("renderSizeFor unknown role throws and names the role (error)", () => {
    assert.throws(() => renderSizeFor("nope"), /unknown role: nope/)
  })

  it("pickRequested defaults the cap and accepts a null list (boundary)", () => {
    assert.deepEqual(pickRequested(null), [])
    const rows = [
      requested("r1", { created: "2026-08-13 10:00:00" }),
      requested("r2", { created: "2026-08-13 11:00:00" }),
    ]
    assert.equal(pickRequested(rows).length, 1)
  })

  it("reclaim with max-images 0 does not process (edge)", async () => {
    const s = store([
      {
        ...requested("e1"),
        status: "generating",
        lease_token: "old-e1",
        lease_expires: "2026-08-13T11:00:00Z",
        attempt: 0,
      },
    ])
    const result = await processQueue({
      rows: s.rows(),
      provider: { generate: fakeGenerate },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 0,
      updateRow: s.updateRow,
    })
    assert.equal(result.processed, 0)
    assert.ok(result.log.some((l) => l.result === "reclaimed"))
  })

  it("generating without a lease is not treated as held (edge)", async () => {
    const s = store([
      { ...requested("g1"), status: "generating" },
      requested("r1"),
    ])
    const result = await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: fakeGenerate },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: s.attachFile,
    })
    assert.equal(s.get("g1").status, "generating")
    assert.equal(s.get("r1").status, "approved")
    assert.equal(result.log.some((l) => l.id === "g1" && l.result === "skipped"), false)
  })

  it("processQueue with no now uses the clock (edge)", async () => {
    const result = await processQueue({
      rows: [],
      provider: { generate: async () => ({}) },
      updateRow: async () => {},
    })
    assert.equal(result.processed, 0)
  })

  it("processQueue success without provider.id uses fake (edge)", async () => {
    const s = store([requested("r1")])
    await processQueue({
      rows: s.rows(),
      provider: { generate: fakeGenerate },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: s.attachFile,
    })
    assert.equal(s.get("r1").status, "approved")
    assert.equal(s.get("r1").provider_id, "fake")
  })

  it("artworkImageFile falls back to Blob when File is missing (edge)", () => {
    const orig = globalThis.File
    const had = typeof File === "function"
    try {
      delete globalThis.File
      const blob = artworkImageFile(undefined)
      assert.equal(blob.name, "image.png")
      assert.equal(blob.type, "image/png")
      const named = artworkImageFile([1, 2], "x.png")
      assert.equal(named.name, "x.png")
    } finally {
      if (had) globalThis.File = orig
    }
  })

  it("artworkImageFile and attachArtworkFile write the image field (expected)", async () => {
    const file = artworkImageFile(new Uint8Array([1, 2, 3]), "image.png")
    assert.equal(file.name, "image.png")
    let patch
    const pb = {
      collection(name) {
        assert.equal(name, "artworks")
        return {
          update: async (id, body) => {
            patch = { id, body }
            return { id }
          },
        }
      },
    }
    await attachArtworkFile(pb, "r1", new Uint8Array([9, 8, 7]))
    assert.equal(patch.id, "r1")
    assert.ok(patch.body.image)
    const fromArray = artworkImageFile([4, 5], "x.png")
    assert.ok(fromArray)
  })

  it("parseWorkerFlags reads --lease-minutes and ignores --once (expected)", () => {
    const flags = parseWorkerFlags([
      "--max-images",
      "3",
      "--provider",
      "fake",
      "--lease-minutes",
      "45",
      "--once",
    ])
    assert.equal(flags.maxImages, 3)
    assert.equal(flags.providerId, "fake")
    assert.equal(flags.leaseMinutes, 45)
    assert.equal(flags.once, undefined)
    const defaults = parseWorkerFlags([])
    assert.equal(defaults.leaseMinutes, 20)
    assert.equal(defaults.once, undefined)
    assert.equal(defaults.maxImages, 1)
    assert.equal(parseWorkerFlags(null).once, undefined)
  })

  it("parseWorkerFlags reads --interval-seconds (expected)", () => {
    const flags = parseWorkerFlags(["--interval-seconds", "30", "--once"])
    assert.equal(flags.intervalSeconds, 30)
    assert.equal(flags.once, undefined)
    assert.equal(parseWorkerFlags([]).intervalSeconds, 0)
    assert.equal(parseWorkerFlags(null).intervalSeconds, 0)
    assert.equal(parseWorkerFlags(["--max-images", "1"]).intervalSeconds, 0)
  })

  it("shouldContinueLoop is one-pass at interval 0 and loops when N > 0 (expected)", () => {
    assert.equal(
      shouldContinueLoop({ intervalSeconds: 0, passIndex: 0, stop: false }),
      false
    )
    assert.equal(
      shouldContinueLoop({ intervalSeconds: 30, passIndex: 0, stop: false }),
      true
    )
    assert.equal(
      shouldContinueLoop({ intervalSeconds: 30, passIndex: 0, stop: true }),
      false
    )
  })

  it("shouldContinueLoop treats a missing or bad interval as one-pass (boundary)", () => {
    assert.equal(shouldContinueLoop({ passIndex: 0, stop: false }), false)
    assert.equal(shouldContinueLoop(null), false)
    assert.equal(
      shouldContinueLoop({ intervalSeconds: "nope", passIndex: 0 }),
      false
    )
    assert.equal(
      shouldContinueLoop({ intervalSeconds: -1, passIndex: 0 }),
      false
    )
    assert.equal(
      shouldContinueLoop({ intervalSeconds: 30, passIndex: 4, stop: false }),
      true
    )
  })

  it("hashes attached bytes when the provider omits sha256 (expected)", async () => {
    const s = store([requested("r1")])
    const size = renderSizeFor("postcard")
    const bytes = new Uint8Array([7, 7, 7, 7])
    await processQueue({
      rows: s.rows(),
      provider: {
        id: "fake",
        generate: async () => ({
          bytes,
          model_id: "fake",
          width: size.width,
          height: size.height,
        }),
      },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: s.attachFile,
    })
    assert.equal(s.get("r1").status, "approved")
    assert.equal(s.get("r1").image_sha256, hashOf(bytes))
  })

  it("attach and approved fields are one write (expected)", async () => {
    const s = store([requested("r1")])
    const patches = []
    const orig = s.updateRow
    s.updateRow = async (id, patch) => {
      patches.push({ ...patch })
      return orig(id, patch)
    }
    let attachFields
    await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: fakeGenerate },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: async (id, bytes, fields) => {
        attachFields = fields
        return s.attachFile(id, bytes, fields)
      },
    })
    assert.equal(attachFields.status, "approved")
    assert.equal(attachFields.image_sha256.length, 64)
    assert.equal(patches.some((p) => p.status === "approved"), false)
  })

  it("connectWorker requires TP_WORKER_EMAIL and TP_WORKER_PASSWORD (error)", async () => {
    await assert.rejects(
      () =>
        connectWorker({
          TP_URL: "http://example.invalid",
          TP_ADMIN_EMAIL: "admin@x",
          TP_ADMIN_PASSWORD: "secret",
        }),
      /TP_WORKER_EMAIL and TP_WORKER_PASSWORD/
    )
    await assert.rejects(
      () => connectWorker({ TP_URL: "http://example.invalid" }),
      /TP_WORKER_EMAIL and TP_WORKER_PASSWORD/
    )
    await assert.rejects(
      () =>
        connectWorker({
          TP_URL: "http://example.invalid",
          TP_WORKER_EMAIL: "worker@x",
        }),
      /TP_WORKER_EMAIL and TP_WORKER_PASSWORD/
    )
  })

  it("classifyGenerateResult fails when width or height is omitted (error)", () => {
    const expected = { width: 2, height: 2 }
    const none = classifyGenerateResult({ bytes: new Uint8Array([1]) }, expected)
    assert.equal(none.ok, false)
    assert.match(none.error, /width|height|size/i)
    assert.equal(
      classifyGenerateResult({ bytes: new Uint8Array([1]), width: 2 }, expected).ok,
      false
    )
    assert.equal(
      classifyGenerateResult({ bytes: new Uint8Array([1]), height: 2 }, expected).ok,
      false
    )
  })

  it("passes params_json into generate (expected)", async () => {
    const s = store([requested("r1", { params_json: '{"seed":1,"steps":20}' })])
    let seen
    await processQueue({
      rows: s.rows(),
      provider: {
        id: "fake",
        generate: async (args) => {
          seen = args.params
          return fakeGenerate(args)
        },
      },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: s.attachFile,
      getRow: async (id) => s.get(id),
    })
    assert.deepEqual(seen, { seed: 1, steps: 20 })
  })

  it("two workers claiming the same row make one generate call (error)", async () => {
    const s = store([requested("r1")])
    let generated = 0
    const gen = async (args) => {
      generated += 1
      return fakeGenerate(args)
    }
    const opts = () => ({
      rows: s.rows(),
      provider: { id: "fake", generate: gen },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      attachFile: s.attachFile,
      getRow: async (id) => s.get(id),
    })
    await Promise.all([processQueue(opts()), processQueue(opts())])
    assert.equal(generated, 1)
  })

  it("unknown role fails the row by name (error)", async () => {
    const s = store([requested("r1", { role: "banner" })])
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
    assert.equal(row.status, "failed")
    assert.match(row.error, /unknown role: banner/)
  })

  it("failed rows treat a missing attempt as 1 and accept a result with no params (edge)", async () => {
    const s = store([requested("r1", { attempt: 0, created: "" })])
    await processQueue({
      rows: s.rows(),
      provider: {
        generate: async () => ({
          bytes: new Uint8Array([1]),
          width: 1,
          height: 1,
        }),
      },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      updateRow: s.updateRow,
    })
    assert.equal(s.get("r1").status, "failed")
    assert.equal(s.get("r1").attempt, 2)

    const ok = store([requested("r2", { attempt: 0 })])
    const size = renderSizeFor("postcard")
    await processQueue({
      rows: ok.rows(),
      provider: {
        generate: async () => ({
          bytes: new Uint8Array([1]),
          width: size.width,
          height: size.height,
          model_id: "x",
        }),
      },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      updateRow: ok.updateRow,
      attachFile: ok.attachFile,
    })
    assert.equal(ok.get("r2").status, "approved")
    assert.equal(ok.get("r2").params_json, "{}")
    assert.equal(ok.get("r2").image_sha256.length, 64)
  })

  it("parseParamsJson accepts JSON, objects, and junk (boundary)", () => {
    assert.deepEqual(parseParamsJson({ params_json: '{"seed":1,"steps":20}' }), {
      seed: 1,
      steps: 20,
    })
    assert.deepEqual(parseParamsJson({ params_json: { seed: 2 } }), { seed: 2 })
    assert.deepEqual(parseParamsJson({ params_json: "nope" }), {})
    assert.deepEqual(parseParamsJson({ params_json: "[1]" }), {})
    assert.deepEqual(parseParamsJson({ params_json: "" }), {})
    assert.deepEqual(parseParamsJson(null), {})
  })

  it("hashBytes is empty for missing or zero-length bytes (boundary)", () => {
    assert.equal(hashBytes(""), "")
    assert.equal(hashBytes(null), "")
    assert.equal(hashBytes(undefined), "")
    assert.equal(hashBytes(new Uint8Array(0)), "")
    assert.equal(hashBytes(Buffer.alloc(0)), "")
    const hex = hashBytes(new Uint8Array([1, 2, 3]))
    assert.equal(hex.length, 64)
    assert.notEqual(hex, "")
  })

  it("failRow and attach no-op when the stored status is terminal (error)", async () => {
    const s = store([requested("r1")])
    await processQueue({
      rows: s.rows(),
      provider: {
        generate: async () => {
          throw new Error("boom")
        },
      },
      now: new Date("2026-08-13T12:00:00Z"),
      maxImages: 1,
      updateRow: s.updateRow,
      getRow: async () => ({ ...requested("r1"), status: "superseded" }),
    })
    assert.equal(s.get("r1").status, "requested")
  })

  it("processQueue records a throw without a message and skips attachFile (error)", async () => {
    const s = store([requested("r1")])
    await processQueue({
      rows: s.rows(),
      provider: {
        generate: async () => {
          throw 7
        },
      },
      now: "2026-08-13T12:00:00Z",
      maxImages: 1,
      updateRow: s.updateRow,
    })
    assert.equal(s.get("r1").status, "failed")
    assert.match(s.get("r1").error, /7/)
  })
})
