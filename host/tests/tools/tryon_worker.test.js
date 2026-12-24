/**
 * Unit tests for queued pre-trip ComfyUI garment try-on worker
 * (host/tools/tryon-worker-lib.mjs & host/tools/tryon-worker.mjs).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import {
  DEFAULT_TRYON_SIZE,
  isTryonRow,
  parseTryonWorkerFlags,
  processTryonQueue,
  tryonSizeFor,
  verifyTryonConsent,
} from "../../tools/tryon-worker-lib.mjs"
import {
  resolveConsentFromPb,
  runPass,
  runTryonCli,
  startTryonWorker,
} from "../../tools/tryon-worker.mjs"

const VALID_HASH = "a".repeat(64)

function tryonRow(id, overrides = {}) {
  return {
    id,
    scope: "scopeB",
    subject_collection: "travelers",
    subject_id: "trav_jill",
    subject_key: "travelers:trav_jill/outfit1",
    role: "tryon",
    status: "requested",
    prompt: "watercolour travel try-on study",
    negative: "watermark",
    prompt_hash: VALID_HASH,
    source_media: ["mem1"],
    input_sha256: VALID_HASH,
    attempt: 1,
    ...overrides,
  }
}

describe("tryon-worker-lib consent & provenance gate", () => {
  it("parses flags, identifies try-on rows, and resolves dimensions", () => {
    const flags = parseTryonWorkerFlags(["--max-tryons", "3", "--provider", "fake"])
    assert.equal(flags.maxTryons, 3)
    assert.equal(flags.providerId, "fake")
    assert.equal(isTryonRow(tryonRow("t1")), true)
    assert.equal(isTryonRow({ role: "postcard", subject_collection: "days", source_media: ["m1"] }), true)
    assert.equal(isTryonRow({ role: "postcard", subject_collection: "days" }), false)
    assert.equal(isTryonRow(null), false)
    assert.deepEqual(tryonSizeFor({}), DEFAULT_TRYON_SIZE)
    assert.deepEqual(tryonSizeFor({ params_json: '{"width":832,"height":1216}' }), {
      width: 832,
      height: 1216,
    })
  })

  it("refuses generation when likeness_consents is missing, revoked, or provenance is incomplete", async () => {
    const noTraveler = await verifyTryonConsent(
      tryonRow("t1", { subject_collection: "days" }),
      async () => ({ consented: true })
    )
    assert.equal(noTraveler.ok, false)

    const noMedia = await verifyTryonConsent(
      tryonRow("t1", { source_media: [] }),
      async () => ({ consented: true })
    )
    assert.equal(noMedia.ok, false)

    const noHash = await verifyTryonConsent(
      tryonRow("t1", { input_sha256: undefined, scope: undefined, subject_id: "" }),
      async () => ({ consented: true })
    )
    assert.equal(noHash.ok, false)

    const badHash = await verifyTryonConsent(
      tryonRow("t1", { input_sha256: undefined }),
      async () => ({ consented: true })
    )
    assert.equal(badHash.ok, false)

    const nullVerdict = await verifyTryonConsent(
      tryonRow("t1", { scope: undefined }),
      async () => null
    )
    assert.equal(nullVerdict.ok, false)

    const denied = await verifyTryonConsent(tryonRow("t1"), async () => ({
      consented: false,
      reason: "likeness consent revoked",
    }))
    assert.equal(denied.ok, false)
    assert.match(denied.error, /revoked|consent/i)

    const granted = await verifyTryonConsent(
      tryonRow("t1", { source_media: "single_mem_id" }),
      async () => ({ consented: true })
    )
    assert.equal(granted.ok, true)
  })

  it("handles zero-byte provider output, terminal status skip, and provider throws", async () => {
    const zeroRow = tryonRow("z1", { seed: 7 })
    await processTryonQueue({
      rows: [zeroRow],
      now: new Date("2026-10-01T12:00:00Z"),
      maxTryons: 5,
      leaseMinutes: 20,
      checkConsent: async () => ({ consented: true }),
      provider: { id: "fake", generate: async () => ({ bytes: new Uint8Array(0) }) },
      updateRow: async (_id, patch) => Object.assign(zeroRow, patch),
      getRow: async () => zeroRow,
      attachFile: async () => {},
    })
    assert.equal(zeroRow.status, "failed")
    assert.match(zeroRow.error, /zero bytes/)

    const termRow = tryonRow("term1", { seed: 8 })
    let raced = false
    const skippedRes = await processTryonQueue({
      rows: [termRow],
      now: new Date("2026-10-01T12:00:00Z"),
      maxTryons: 5,
      leaseMinutes: 20,
      checkConsent: async () => ({ consented: true }),
      provider: {
        id: "fake",
        generate: async () => {
          raced = true
          return { bytes: new Uint8Array([9]), width: 768, height: 1024 }
        },
      },
      updateRow: async (_id, patch) => Object.assign(termRow, patch),
      getRow: async () => (raced ? { ...termRow, status: "rejected" } : termRow),
      attachFile: async () => {
        throw new Error("must not attach over terminal row")
      },
    })
    assert.equal(skippedRes.processed, 0)

    const errRow = tryonRow("err1", { seed: 9, attempt: 0 })
    await processTryonQueue({
      rows: [errRow],
      now: new Date("2026-10-01T12:00:00Z"),
      maxTryons: 5,
      leaseMinutes: 20,
      checkConsent: async () => ({ consented: true }),
      provider: {
        id: "fake",
        generate: async () => {
          throw "comfy string timeout"
        },
      },
      updateRow: async (_id, patch) => Object.assign(errRow, patch),
      getRow: async () => errRow,
      attachFile: async () => {},
    })
    assert.equal(errRow.status, "failed")
    assert.match(errRow.error, /comfy string timeout/)

    const emptyQueue = await processTryonQueue({ rows: null })
    assert.equal(emptyQueue.processed, 0)
  })

  it("processes consented try-on rows and fails unconsented rows before invoking ComfyUI", async () => {
    const updates = []
    const attached = []
    let generateCalls = 0
    const rows = [
      tryonRow("unconsented", { subject_id: "trav_no" }),
      tryonRow("consented", { seed: "" }),
      { id: "day_art", role: "postcard", subject_collection: "days", status: "requested" },
    ]

    const res = await processTryonQueue({
      rows,
      now: new Date("2026-10-01T12:00:00Z"),
      maxTryons: 5,
      leaseMinutes: 20,
      checkConsent: async ({ travelerId }) => ({
        consented: travelerId === "trav_jill",
      }),
      provider: {
        id: "fake",
        generate: async ({ width, height }) => {
          generateCalls++
          return {
            bytes: new Uint8Array([1, 2, 3, 4]),
            width,
            height,
          }
        },
      },
      updateRow: async (id, patch) => {
        const hit = rows.find((r) => r.id === id)
        if (hit) Object.assign(hit, patch)
        updates.push({ id, patch })
      },
      getRow: async (id) => rows.find((r) => r.id === id),
      attachFile: async (id, bytes, fields) => {
        const hit = rows.find((r) => r.id === id)
        if (hit) Object.assign(hit, fields)
        attached.push({ id, bytes, fields })
      },
    })

    assert.equal(generateCalls, 1, "provider must NOT run for unconsented traveler")
    assert.equal(attached.length, 1)
    assert.equal(attached[0].id, "consented")
    assert.equal(attached[0].fields.status, "review")
    assert.equal(
      updates.some((u) => u.id === "unconsented" && u.patch.status === "failed"),
      true
    )
    assert.equal(res.processed, 2)
  })
})

describe("tryon-worker PB consent lookup & CLI wiring", () => {
  it("checks likeness_consents first and falls back to travelers.likeness_consent", async () => {
    const pbWithConsents = {
      collection(name) {
        if (name === "likeness_consents") {
          return {
            getFullList: async ({ filter }) =>
              filter.includes("trav_revoked")
                ? [{ id: "c1", consented: true, revoked_on: "2026-10-01" }]
                : filter.includes("trav_ok")
                ? [{ id: "c2", consented: true, revoked_on: "" }]
                : [],
          }
        }
        if (name === "travelers") {
          return {
            getOne: async (id) => ({
              id,
              scope: "scopeB",
              likeness_consent: id === "trav_fallback",
            }),
          }
        }
        throw new Error("unexpected " + name)
      },
    }

    assert.equal(
      (await resolveConsentFromPb(pbWithConsents, { scope: "scopeB", travelerId: "trav_ok" }))
        .consented,
      true
    )
    assert.equal(
      (await resolveConsentFromPb(pbWithConsents, { scope: "scopeB", travelerId: "trav_revoked" }))
        .consented,
      false
    )
    assert.equal(
      (
        await resolveConsentFromPb(pbWithConsents, {
          scope: "scopeB",
          travelerId: "trav_fallback",
        })
      ).consented,
      true
    )
    assert.equal(
      (await resolveConsentFromPb(pbWithConsents, { scope: "scopeB", travelerId: "trav_none" }))
        .consented,
      false
    )

    const pbThrowing = {
      collection(name) {
        if (name === "likeness_consents") {
          return {
            getFullList: async () => {
              throw new Error("collection absent")
            },
          }
        }
        return {
          getOne: async () => {
            throw new Error("missing traveler")
          },
        }
      },
    }
    assert.equal(
      (await resolveConsentFromPb(pbThrowing, { scope: "scopeB", travelerId: "trav_x" })).consented,
      false
    )
  })

  it("runs a worker pass via startTryonWorker and handles unknown provider fail-closed", async () => {
    let exitCode = 0
    await startTryonWorker(["--provider", "no-such-provider"], {
      exit: (c) => {
        exitCode = c
      },
      error: () => {},
    })
    assert.equal(exitCode, 1)

    const attached = []
    const row = tryonRow("live1")
    await startTryonWorker(["--provider", "fake", "--max-tryons", "1"], {
      connect: async () => ({
        collection(name) {
          if (name === "artworks") {
            return {
              getFullList: async () => [row],
              getOne: async () => row,
              update: async (_id, patch) => {
                Object.assign(row, patch)
                if (patch.image) attached.push(patch)
                return row
              },
            }
          }
          if (name === "likeness_consents") {
            return { getFullList: async () => [{ consented: true }] }
          }
          throw new Error("unexpected " + name)
        },
      }),
      exit: () => {
        throw new Error("unexpected exit")
      },
      error: (m) => {
        throw new Error(String(m))
      },
    })
    assert.equal(attached.length, 1)
    assert.equal(attached[0].status, "review")

    // Exercise ComfyUI lifecycle hooks in runPass and runTryonCli error path
    let ensured = false
    let stopped = false
    await runPass(
      { maxTryons: 1, leaseMinutes: 20 },
      { id: "sdxl-comfyui", generate: async () => ({ bytes: new Uint8Array([1]) }) },
      {
        collection: () => ({ getFullList: async () => [] }),
      },
      {
        ensureComfy: async () => {
          ensured = true
        },
        stopComfy: async () => {
          stopped = true
        },
      }
    )
    assert.equal(ensured, true)
    assert.equal(stopped, true)

    const savedUrl = process.env.TP_URL
    delete process.env.TP_URL
    const origArgv = process.argv
    process.argv = ["node", "tryon-worker.mjs", "--provider", "fake"]
    try {
      await assert.rejects(() => runTryonCli(), /TP_URL/)
    } finally {
      process.argv = origArgv
      if (savedUrl !== undefined) process.env.TP_URL = savedUrl
    }
  })
})
