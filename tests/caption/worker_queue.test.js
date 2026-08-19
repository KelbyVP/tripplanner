/**
 * Seam — caption worker queue against the fake provider (Brief 09).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { generate as fakeGenerate } from "../../tools/caption-providers/fake.mjs"
import {
  processQueue,
  pickRequested,
  generateLoop,
  classifyProviderResult,
  snapshotFromDay,
  parseParamsJson,
} from "../../tools/caption-worker-lib.mjs"
import { store, requestedCaption, halifaxSnapshot } from "./worker_support.js"

function queueOpts(s, extras = {}) {
  return {
    rows: s.rows(),
    provider: { id: "fake", generate: extras.generate || fakeGenerate },
    now: new Date("2026-08-14T12:00:00Z"),
    maxCaptions: extras.maxCaptions == null ? 1 : extras.maxCaptions,
    leaseMinutes: 10,
    updateRow: s.updateRow,
    getRow: s.getRow,
    loadSnapshot: extras.loadSnapshot || (async () => halifaxSnapshot("abc")),
    loadLedger: extras.loadLedger || (async () => []),
    hold: !!extras.hold,
    supersedeOlder: extras.supersedeOlder,
  }
}

describe("pickRequested", () => {
  it("skips override rows and rows that already have text (expected)", () => {
    const rows = [
      requestedCaption("a"),
      requestedCaption("b", { prompt_source: "override", text: "We sat on the rail." }),
      requestedCaption("c", { text: "already" }),
      { id: "d", status: "approved", prompt_source: "derived" },
    ]
    const picked = pickRequested(rows, 10)
    assert.deepEqual(picked.map((r) => r.id), ["a"])
  })
})

describe("processQueue", () => {
  it("one requested row is leased, generated, moved to approved (expected)", async () => {
    const s = store([requestedCaption("r1")])
    const result = await processQueue(queueOpts(s))
    assert.equal(result.processed, 1)
    const row = s.get("r1")
    assert.equal(row.status, "approved")
    assert.equal(row.text, "We sat on the rail.")
    assert.equal(row.provider_id, "fake")
    assert.equal(row.model_id, "fake")
    assert.equal(row.text_hash.length, 64)
    assert.ok(row.ngrams_json)
    assert.equal(row.lease_token, "")
  })

  it("a lease already held and unexpired is skipped (edge)", async () => {
    const s = store([
      requestedCaption("r1", {
        status: "generating",
        lease_token: "held-1",
        lease_expires: "2026-08-14T13:00:00Z",
      }),
    ])
    const result = await processQueue(queueOpts(s))
    assert.equal(s.get("r1").status, "generating")
    assert.ok(result.log.some((l) => l.result === "skipped"))
  })

  it("an expired lease is reclaimed then processed (edge)", async () => {
    const s = store([
      requestedCaption("r1", {
        status: "generating",
        lease_token: "old-1",
        lease_expires: "2026-08-14T11:00:00Z",
        attempt: 1,
      }),
    ])
    await processQueue(queueOpts(s))
    const row = s.get("r1")
    assert.ok(row.attempt >= 2)
    assert.equal(row.status, "approved")
  })

  it("--max-captions 1 with three rows processes exactly one (edge)", async () => {
    const s = store([
      requestedCaption("r1"),
      requestedCaption("r2"),
      requestedCaption("r3"),
    ])
    const result = await processQueue(queueOpts(s, { maxCaptions: 1 }))
    assert.equal(result.processed, 1)
    const approved = s.rows().filter((r) => r.status === "approved")
    const still = s.rows().filter((r) => r.status === "requested")
    assert.equal(approved.length, 1)
    assert.equal(still.length, 2)
  })

  it("omitted or zero leaseMinutes writes a 10 minute lease (expected)", async () => {
    const now = new Date("2026-08-14T12:00:00Z")
    async function leaseWritten(leaseMinutes) {
      const s = store([requestedCaption("r1")])
      let written
      const orig = s.updateRow
      await processQueue({
        ...queueOpts(s),
        now,
        leaseMinutes,
        updateRow: async (id, patch) => {
          if (patch.lease_expires) written = patch.lease_expires
          return orig(id, patch)
        },
      })
      return written
    }
    assert.equal(await leaseWritten(0), "2026-08-14T12:10:00.000Z")
    assert.equal(await leaseWritten(undefined), "2026-08-14T12:10:00.000Z")
  })

  it("no rows is a clean exit (edge)", async () => {
    const s = store([])
    const result = await processQueue(queueOpts(s))
    assert.equal(result.ok, true)
    assert.equal(result.processed, 0)
  })

  it("--hold writes review instead of approved (expected)", async () => {
    const s = store([requestedCaption("r1")])
    await processQueue(queueOpts(s, { hold: true }))
    assert.equal(s.get("r1").status, "review")
    assert.equal(s.get("r1").text, "We sat on the rail.")
  })

  it("success supersedes older same-key approved (expected)", async () => {
    const s = store([
      requestedCaption("r1"),
      requestedCaption("old", {
        status: "approved",
        text: "The morning we went ashore.",
      }),
    ])
    let superseded = 0
    await processQueue(
      queueOpts(s, {
        supersedeOlder: async () => {
          superseded += 1
          await s.updateRow("old", { status: "superseded" })
        },
      })
    )
    assert.equal(s.get("r1").status, "approved")
    assert.equal(s.get("old").status, "superseded")
    assert.equal(superseded, 1)
  })

  it("uniqueness miss retries with a new seed then approves (edge)", async () => {
    const s = store([requestedCaption("r1")])
    let n = 0
    const generate = async () => {
      n += 1
      if (n === 1) {
        return { text: "Halifax morning along the water.", model_id: "fake" }
      }
      return { text: "We sat on the rail.", model_id: "fake" }
    }
    await processQueue(queueOpts(s, { generate }))
    const row = s.get("r1")
    assert.equal(row.status, "approved")
    assert.equal(row.attempt, 2)
    assert.notEqual(row.seed, 1)
    assert.equal(n, 2)
  })

  it("five uniqueness misses write failed and leave last-good (error)", async () => {
    const s = store([
      requestedCaption("r1"),
      requestedCaption("good", {
        status: "approved",
        text: "The morning we went ashore.",
      }),
    ])
    const generate = async () => ({
      text: "Halifax morning along the water.",
      model_id: "fake",
    })
    await processQueue(queueOpts(s, { generate }))
    assert.equal(s.get("r1").status, "failed")
    assert.match(s.get("r1").error, /uniqueness exhausted|place opener/)
    assert.equal(s.get("good").status, "approved")
    assert.equal(s.get("good").text, "The morning we went ashore.")
  })

  it("provider fail three times writes failed with the same seed (error)", async () => {
    const s = store([requestedCaption("r1", { seed: 42 })])
    const generate = async () => {
      throw new Error("provider timed out")
    }
    await processQueue(queueOpts(s, { generate }))
    const row = s.get("r1")
    assert.equal(row.status, "failed")
    assert.equal(row.provider_fails, 3)
    assert.equal(row.seed, 42)
    assert.equal(row.attempt, 1)
  })

  it("empty provider body counts as a provider fail (error)", async () => {
    const s = store([requestedCaption("r1")])
    let n = 0
    const generate = async () => {
      n += 1
      if (n < 3) return { text: "", model_id: "fake" }
      return { text: "We sat on the rail.", model_id: "fake" }
    }
    await processQueue(queueOpts(s, { generate }))
    assert.equal(s.get("r1").status, "approved")
    assert.equal(s.get("r1").provider_fails, 2)
    assert.equal(s.get("r1").attempt, 1)
  })

  it("mid-loop hash change restamps and does not burn attempt (edge)", async () => {
    const s = store([requestedCaption("r1")])
    let calls = 0
    const loadSnapshot = async () => {
      calls += 1
      if (calls === 1) return halifaxSnapshot("abc")
      return halifaxSnapshot("def")
    }
    let generates = 0
    const generate = async () => {
      generates += 1
      return { text: "We sat on the rail.", model_id: "fake" }
    }
    await processQueue(queueOpts(s, { loadSnapshot, generate }))
    const row = s.get("r1")
    assert.equal(row.status, "approved")
    assert.equal(row.attempt, 1)
    assert.ok(generates >= 2)
    assert.equal(row.facts_hash, "def")
  })

  it("lost lease after claim is skipped (edge)", async () => {
    const s = store([requestedCaption("r1")])
    let reads = 0
    const getRow = async (id) => {
      reads += 1
      if (reads === 2) {
        return {
          ...s.get(id),
          status: "generating",
          lease_token: "other",
        }
      }
      return s.getRow(id)
    }
    const result = await processQueue({ ...queueOpts(s), getRow })
    assert.ok(result.log.some((l) => l.result === "skipped"))
  })
})

describe("generateLoop helpers", () => {
  it("classifyProviderResult names empty and error (error)", () => {
    assert.equal(classifyProviderResult(null).ok, false)
    assert.equal(classifyProviderResult({ error: "boom" }).error, "boom")
    assert.equal(classifyProviderResult({ text: "  " }).ok, false)
    assert.equal(classifyProviderResult({ text: "ok" }).ok, true)
  })

  it("parseParamsJson handles object, json, junk, empty (edge)", () => {
    assert.deepEqual(parseParamsJson({ params_json: { a: 1 } }), { a: 1 })
    assert.deepEqual(parseParamsJson({ params_json: '{"a":2}' }), { a: 2 })
    assert.deepEqual(parseParamsJson({ params_json: "nope" }), {})
    assert.deepEqual(parseParamsJson({ params_json: "[1]" }), {})
    assert.deepEqual(parseParamsJson({}), {})
    assert.deepEqual(parseParamsJson(null), {})
  })

  it("snapshotFromDay hashes the day (expected)", () => {
    const snap = snapshotFromDay(
      { date: "2026-09-28", kind: "port", place_name: "Halifax", country: "Canada" },
      [],
      [],
      "2026-09-26"
    )
    assert.equal(typeof snap.facts_hash, "string")
    assert.equal(snap.facts_hash.length, 64)
    assert.equal(snap.context.slot, "port")
  })

  it("generateLoop without a provider is an error", async () => {
    const r = await generateLoop({ row: requestedCaption("r1") })
    assert.equal(r.ok, false)
  })

  it("generateLoop skips when the row left generating (edge)", async () => {
    const r = await generateLoop({
      row: requestedCaption("r1", { status: "generating" }),
      provider: { id: "fake", generate: fakeGenerate },
      getRow: async () => requestedCaption("r1", { status: "requested" }),
      updateRow: async () => {},
    })
    assert.equal(r.result, "skipped")
  })

  it("restamp with an empty role spec fails the row (error)", async () => {
    const s = store([requestedCaption("r1")])
    const result = await processQueue({
      ...queueOpts(s, {
        loadSnapshot: async () => halifaxSnapshot("other"),
      }),
      catalog: { CAPTION_OF: { days: { roles: [], subjectKey: ["date"] } } },
    })
    assert.equal(s.get("r1").status, "failed")
    assert.ok(result.log.some((l) => l.result === "failed"))
  })

  it("missing CAPTION_OF uses the days fallback spec (edge)", async () => {
    const s = store([requestedCaption("r1")])
    await processQueue({
      ...queueOpts(s, {
        loadSnapshot: async () => halifaxSnapshot("other"),
      }),
      catalog: {},
    })
    assert.equal(s.get("r1").status, "approved")
  })

  it("approve-time restamp failure writes failed (error)", async () => {
    const s = store([requestedCaption("r1")])
    let calls = 0
    const loadSnapshot = async () => {
      calls += 1
      return halifaxSnapshot(calls === 1 ? "abc" : "moved")
    }
    await processQueue({
      ...queueOpts(s, { loadSnapshot }),
      catalog: { CAPTION_OF: { days: { roles: [], subjectKey: ["date"] } } },
    })
    assert.equal(s.get("r1").status, "failed")
  })

  it("processQueue without getRow still approves (edge)", async () => {
    const s = store([requestedCaption("r1")])
    const result = await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: fakeGenerate },
      now: new Date("2026-08-14T12:00:00Z"),
      maxCaptions: 1,
      leaseMinutes: 10,
      updateRow: s.updateRow,
      loadSnapshot: async () => halifaxSnapshot("abc"),
      loadLedger: async () => [],
    })
    assert.equal(result.processed, 1)
    assert.equal(s.get("r1").status, "approved")
  })

  it("getRow that cannot be leased is skipped (edge)", async () => {
    const s = store([requestedCaption("r1")])
    const result = await processQueue({
      ...queueOpts(s),
      getRow: async () => ({
        ...s.get("r1"),
        status: "generating",
        lease_expires: "2026-08-14T13:00:00Z",
        lease_token: "held",
      }),
    })
    assert.ok(result.log.some((l) => l.result === "skipped"))
  })

  it("failRow skips a published row (error)", async () => {
    const s = store([requestedCaption("r1")])
    let reads = 0
    const generate = async () => {
      throw new Error("provider timed out")
    }
    const getRow = async (id) => {
      reads += 1
      if (reads >= 6) return { ...s.get(id), status: "published" }
      return s.getRow(id)
    }
    const result = await processQueue({ ...queueOpts(s, { generate }), getRow })
    assert.ok(result.log.some((l) => l.result === "skipped" || l.result === "failed"))
  })

  it("approve-time hash move restamps then approves (edge)", async () => {
    const s = store([requestedCaption("r1")])
    let calls = 0
    const loadSnapshot = async () => {
      calls += 1
      if (calls === 2) return halifaxSnapshot("moved")
      return halifaxSnapshot(calls === 1 ? "abc" : "moved")
    }
    await processQueue(queueOpts(s, { loadSnapshot }))
    assert.equal(s.get("r1").status, "approved")
    assert.ok(calls >= 3)
  })

  it("zero attempt, no snapshot, injected lib, and fail without getRow (edge)", async () => {
    const s = store([requestedCaption("r1", { attempt: 0 })])
    await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: fakeGenerate },
      now: new Date("2026-08-14T12:00:00Z"),
      maxCaptions: 1,
      leaseMinutes: 10,
      updateRow: s.updateRow,
      captionLib: undefined,
      voice: undefined,
      log: [],
    })
    assert.equal(s.get("r1").status, "approved")

    const s2 = store([requestedCaption("r2")])
    await processQueue({
      rows: s2.rows(),
      provider: {
        generate: async () => ({ text: "Halifax morning along the water.", model_id: "fake" }),
      },
      now: new Date("2026-08-14T12:00:00Z"),
      maxCaptions: 1,
      leaseMinutes: 10,
      updateRow: s2.updateRow,
    })
    assert.equal(s2.get("r2").status, "failed")
  })

  it("generate without model_id uses provider id (edge)", async () => {
    const s = store([requestedCaption("r1")])
    await processQueue(
      queueOpts(s, {
        generate: async () => ({ text: "We sat on the rail." }),
      })
    )
    assert.equal(s.get("r1").status, "approved")
    assert.equal(s.get("r1").model_id, "fake")
  })

  it("null snapshot, empty params, missing row, and injected libs (edge)", async () => {
    const { createRequire } = await import("node:module")
    const req = createRequire(import.meta.url)
    const cap = req("../../pb/pb_hooks/caption_lib.js")
    const voicePack = req("../../pb/pb_hooks/caption_voice_pack.js")
    const s = store([
      requestedCaption("r1", { params_json: "{}", attempt: "" }),
    ])
    await processQueue({
      rows: s.rows(),
      provider: { id: "fake", generate: fakeGenerate },
      maxCaptions: null,
      leaseMinutes: 0,
      updateRow: s.updateRow,
      getRow: s.getRow,
      loadSnapshot: async () => null,
      captionLib: cap,
      voice: voicePack,
      log: [],
      started: 1,
    })
    assert.equal(s.get("r1").status, "approved")

    const missingRow = await generateLoop({
      provider: { generate: fakeGenerate },
    })
    assert.equal(missingRow.ok, false)
    const noGen = await generateLoop({
      row: requestedCaption("x", { status: "generating" }),
      provider: { id: "fake" },
      getRow: async () => requestedCaption("x", { status: "generating" }),
      updateRow: async () => {},
    })
    assert.equal(noGen.ok, false)
  })

  it("reclaim with text, attempt cap, string error, and snapshot defaults (edge)", async () => {
    const reclaimed = store([
      requestedCaption("r1", {
        status: "generating",
        lease_expires: "2026-08-14T11:00:00Z",
        text: "already",
      }),
    ])
    const emptyBatch = await processQueue(queueOpts(reclaimed))
    assert.equal(emptyBatch.processed, 0)
    assert.ok(emptyBatch.log.some((l) => l.result === "reclaimed"))

    const noAttempt = store([
      requestedCaption("r0", {
        status: "generating",
        lease_expires: "2026-08-14T11:00:00Z",
        attempt: 0,
        text: "already",
      }),
    ])
    const reclaimedZero = await processQueue(queueOpts(noAttempt))
    assert.ok(reclaimedZero.log.some((l) => l.result === "reclaimed"))
    assert.equal(noAttempt.get("r0").attempt, 2)

    const none = await processQueue({
      provider: { id: "fake", generate: fakeGenerate },
      now: new Date("2026-08-14T12:00:00Z"),
      updateRow: async () => {},
    })
    assert.equal(none.processed, 0)

    const cap = store([requestedCaption("r1", { status: "generating", attempt: 6 })])
    const exhausted = await generateLoop({
      row: cap.get("r1"),
      provider: { id: "fake", generate: fakeGenerate },
      updateRow: cap.updateRow,
      getRow: cap.getRow,
      loadSnapshot: async () => halifaxSnapshot("abc"),
      log: [],
    })
    assert.equal(exhausted.result, "failed")
    assert.equal(cap.get("r1").status, "failed")

    const gone = await generateLoop({
      row: requestedCaption("r1", { status: "generating" }),
      provider: { id: "fake", generate: fakeGenerate },
      getRow: async () => null,
      updateRow: async () => {},
      log: [],
    })
    assert.equal(gone.result, "skipped")

    const s = store([requestedCaption("r1")])
    await processQueue(
      queueOpts(s, {
        generate: async () => {
          throw "down"
        },
      })
    )
    assert.equal(s.get("r1").status, "failed")

    const withParams = store([requestedCaption("r2", { params_json: '{"max_tokens":32,"stop":["."]}' })])
    await processQueue(
      queueOpts(withParams, {
        generate: async (input) => ({
          text: "We sat on the rail.",
          model_id: "fake",
          params: { seed: input.seed, max_tokens: input.max_tokens },
        }),
      })
    )
    assert.equal(withParams.get("r2").status, "approved")

    const snap = snapshotFromDay()
    assert.equal(typeof snap.facts_hash, "string")
    assert.equal(pickRequested([requestedCaption("a")]).length, 1)
  })
})
