/**
 * Shared processQueue skeleton. Domain runJob does the generate step.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { processQueue, pickRequested } from "../../tools/pipeline/worker.mjs"
import { leaseExpiry } from "../../tools/pipeline/lease.mjs"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")

function store(rows) {
  const map = new Map(rows.map((r) => [r.id, { ...r }]))
  return {
    rows: () => [...map.values()],
    updateRow: async (id, patch) => {
      const cur = map.get(id) || { id }
      map.set(id, { ...cur, ...patch })
    },
    get: (id) => map.get(id),
    getRow: async (id) => {
      const cur = map.get(id)
      return cur ? { ...cur } : null
    },
  }
}

function requested(id, extras) {
  return {
    id,
    status: "requested",
    subject_key: "days:x",
    created: "2026-08-13 10:00:0" + String(id).slice(-1),
    seed: 1,
    ...(extras || {}),
  }
}

function queueOpts(s, extras) {
  const extra = extras || {}
  return {
    rows: extra.rows || s.rows(),
    now: extra.now || new Date("2026-08-13T12:00:00Z"),
    maxItems: extra.maxItems == null ? 1 : extra.maxItems,
    leaseMinutes: extra.leaseMinutes == null ? 20 : extra.leaseMinutes,
    updateRow: extra.updateRow || s.updateRow,
    getRow: extra.getRow === undefined ? s.getRow : extra.getRow,
    pickRequested: extra.pickRequested,
    prepare: extra.prepare,
    leaseFields: extra.leaseFields,
    fallbackMinutes: extra.fallbackMinutes,
    runJob:
      extra.runJob ||
      (async ({ row, updateRow, log, started }) => {
        await updateRow(row.id, {
          status: "approved",
          lease_expires: "",
          lease_token: "",
        })
        log.push({
          id: row.id,
          result: "approved",
          seconds: Math.round((Date.now() - started) / 1000),
        })
        return { processed: true }
      }),
  }
}

describe("pickRequested", () => {
  it("is oldest first and caps the batch (expected)", () => {
    const rows = [
      requested("r2", { created: "2026-08-13 11:00:00" }),
      requested("r1", { created: "2026-08-13 10:00:00" }),
    ]
    assert.equal(pickRequested(rows, 1)[0].id, "r1")
    assert.deepEqual(pickRequested(null, 1), [])
    assert.equal(pickRequested(rows).length, 1)
  })

  it("applies an extra predicate (edge)", () => {
    const rows = [
      requested("a"),
      requested("b", { prompt_source: "override", text: "have" }),
      requested("c", { text: "already" }),
      { id: "d", status: "approved" },
    ]
    const picked = pickRequested(
      rows,
      10,
      (r) => r.prompt_source !== "override" && !r.text
    )
    assert.deepEqual(picked.map((r) => r.id), ["a"])
  })
})

describe("processQueue", () => {
  it("leases one requested row then runs the job (expected)", async () => {
    const s = store([requested("r1")])
    const result = await processQueue(queueOpts(s))
    assert.equal(result.processed, 1)
    assert.equal(s.get("r1").status, "approved")
    assert.ok(result.log.some((l) => l.result === "approved"))
  })

  it("a live lease is skipped (edge)", async () => {
    const s = store([
      requested("r1", {
        status: "generating",
        lease_token: "held-1",
        lease_expires: "2026-08-13T13:00:00Z",
      }),
    ])
    const result = await processQueue(queueOpts(s))
    assert.equal(s.get("r1").status, "generating")
    assert.ok(result.log.some((l) => l.result === "skipped"))
  })

  it("an expired lease is reclaimed then processed (edge)", async () => {
    const s = store([
      requested("r1", {
        status: "generating",
        lease_token: "old-1",
        lease_expires: "2026-08-13T11:00:00Z",
        attempt: 1,
      }),
    ])
    const result = await processQueue(queueOpts(s))
    assert.ok(result.log.some((l) => l.result === "reclaimed"))
    assert.equal(s.get("r1").status, "approved")
  })

  it("reclaim with maxItems 0 does not process (edge)", async () => {
    const s = store([
      requested("e1", {
        status: "generating",
        lease_token: "old-e1",
        lease_expires: "2026-08-13T11:00:00Z",
        attempt: 0,
      }),
    ])
    const result = await processQueue(queueOpts(s, { maxItems: 0 }))
    assert.equal(result.processed, 0)
    assert.ok(result.log.some((l) => l.result === "reclaimed"))
  })

  it("generating without a lease is not treated as held (edge)", async () => {
    const s = store([
      requested("g1", { status: "generating" }),
      requested("r1"),
    ])
    const result = await processQueue(queueOpts(s))
    assert.equal(s.get("g1").status, "generating")
    assert.equal(s.get("r1").status, "approved")
    assert.equal(
      result.log.some((l) => l.id === "g1" && l.result === "skipped"),
      false
    )
  })

  it("a lost lease race is a skip, not a second job (error)", async () => {
    const s = store([requested("r1")])
    let ran = 0
    const result = await processQueue(
      queueOpts(s, {
        getRow: async () => ({
          ...requested("r1"),
          status: "generating",
          lease_token: "other-worker",
          lease_expires: "2099-01-01T00:00:00Z",
        }),
        runJob: async () => {
          ran += 1
          return { processed: true }
        },
      })
    )
    assert.equal(ran, 0)
    assert.ok(result.log.some((l) => l.result === "skipped"))
  })

  it("getRow null or not generating after the lease is skipped (error)", async () => {
    async function run(second) {
      const s = store([requested("r1")])
      let n = 0
      let ran = 0
      const result = await processQueue(
        queueOpts(s, {
          getRow: async () => {
            n += 1
            if (n === 1) return requested("r1")
            return second
          },
          runJob: async () => {
            ran += 1
            return { processed: true }
          },
        })
      )
      return { result, ran }
    }

    const missing = await run(null)
    assert.equal(missing.ran, 0)
    assert.ok(missing.result.log.some((l) => l.result === "skipped"))

    const wrongStatus = await run({ ...requested("r1"), status: "requested" })
    assert.equal(wrongStatus.ran, 0)
    assert.ok(wrongStatus.result.log.some((l) => l.result === "skipped"))

    const otherToken = await run({
      ...requested("r1"),
      status: "generating",
      lease_token: "other-worker",
      lease_expires: "2026-08-13T12:20:00.000Z",
    })
    assert.equal(otherToken.ran, 0)
    assert.ok(otherToken.result.log.some((l) => l.result === "skipped"))
  })

  it("getRow after lease proceeds when the lease_token matches (expected)", async () => {
    const now = new Date("2026-08-13T12:00:00Z")
    const s = store([requested("r1")])
    let n = 0
    let written
    const orig = s.updateRow
    const result = await processQueue(
      queueOpts(s, {
        now,
        updateRow: async (id, patch) => {
          if (patch.lease_token) written = patch.lease_token
          return orig(id, patch)
        },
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
    )
    assert.equal(s.get("r1").status, "approved")
    assert.ok(result.log.some((l) => l.result === "approved"))
    assert.match(String(written), /^[0-9a-f]{32}$/)
  })

  it("getRow that returns null before the lease is skipped (error)", async () => {
    const s = store([requested("r1")])
    let ran = 0
    const result = await processQueue(
      queueOpts(s, {
        getRow: async () => null,
        runJob: async () => {
          ran += 1
          return { processed: true }
        },
      })
    )
    assert.equal(ran, 0)
    assert.ok(result.log.some((l) => l.result === "skipped"))
  })

  it("processQueue with no now uses the clock (edge)", async () => {
    const result = await processQueue({
      rows: [],
      updateRow: async () => {},
      runJob: async () => ({ processed: true }),
    })
    assert.equal(result.processed, 0)
    const empty = await processQueue()
    assert.equal(empty.processed, 0)
  })

  it("prepare that returns nothing continues to the lease (edge)", async () => {
    const s = store([requested("r1")])
    const result = await processQueue(
      queueOpts(s, {
        prepare: async () => undefined,
      })
    )
    assert.equal(result.processed, 1)
    assert.equal(s.get("r1").status, "approved")
  })

  it("leaseFields null and a null runJob still count (edge)", async () => {
    const s = store([requested("r1")])
    const result = await processQueue(
      queueOpts(s, {
        leaseFields: () => null,
        runJob: async () => null,
      })
    )
    assert.equal(result.processed, 1)
  })

  it("leases without getRow (edge)", async () => {
    const s = store([requested("r1")])
    const result = await processQueue({
      rows: s.rows(),
      now: new Date("2026-08-13T12:00:00Z"),
      maxItems: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      runJob: async ({ row, updateRow, log }) => {
        await updateRow(row.id, { status: "approved" })
        log.push({ id: row.id, result: "approved" })
        return { processed: true }
      },
    })
    assert.equal(result.processed, 1)
    assert.equal(s.get("r1").status, "approved")
  })

  it("omitted or zero leaseMinutes uses fallbackMinutes (expected)", async () => {
    const now = new Date("2026-08-14T12:00:00Z")
    async function leaseWritten(leaseMinutes, fallbackMinutes) {
      const s = store([requested("r1")])
      let written
      const orig = s.updateRow
      await processQueue({
        rows: s.rows(),
        now,
        maxItems: 1,
        leaseMinutes,
        fallbackMinutes,
        updateRow: async (id, patch) => {
          if (patch.lease_expires) written = patch.lease_expires
          return orig(id, patch)
        },
        runJob: async () => ({ processed: true }),
      })
      return written
    }
    assert.equal(await leaseWritten(0, 10), "2026-08-14T12:10:00.000Z")
    assert.equal(await leaseWritten(undefined, 10), "2026-08-14T12:10:00.000Z")
    assert.equal(await leaseWritten(0, 20), "2026-08-14T12:20:00.000Z")
  })

  it("empty rows and no reclaim is processed 0 (edge)", async () => {
    const result = await processQueue({
      rows: [],
      now: new Date("2026-08-13T12:00:00Z"),
      updateRow: async () => {},
      runJob: async () => ({ processed: true }),
    })
    assert.equal(result.ok, true)
    assert.equal(result.processed, 0)
    assert.deepEqual(result.log, [])
  })

  it("prepare can skip a row before the lease (edge)", async () => {
    const s = store([requested("r1")])
    let ran = 0
    const result = await processQueue(
      queueOpts(s, {
        prepare: async () => ({ skip: true }),
        runJob: async () => {
          ran += 1
          return { processed: true }
        },
      })
    )
    assert.equal(ran, 0)
    assert.equal(s.get("r1").status, "requested")
    assert.ok(result.log.some((l) => l.result === "skipped"))
  })

  it("prepare can fail a row before the lease (error)", async () => {
    const s = store([requested("r1")])
    const result = await processQueue(
      queueOpts(s, {
        prepare: async ({ row, log }) => {
          log.push({ id: row.id, result: "failed", error: "unknown role" })
          await s.updateRow(row.id, { status: "failed", error: "unknown role" })
          return { failed: true }
        },
      })
    )
    assert.equal(result.processed, 1)
    assert.equal(s.get("r1").status, "failed")
  })

  it("runJob may decline processed after a terminal skip (edge)", async () => {
    const s = store([requested("r1")])
    const result = await processQueue(
      queueOpts(s, {
        runJob: async ({ log, row }) => {
          log.push({ id: row.id, result: "skipped", error: "already published" })
          return { processed: false }
        },
      })
    )
    assert.equal(result.processed, 0)
    assert.ok(result.log.some((l) => l.error === "already published"))
  })

  it("missing runJob still counts a leased row (edge)", async () => {
    const s = store([requested("r1")])
    const result = await processQueue({
      rows: s.rows(),
      now: new Date("2026-08-13T12:00:00Z"),
      maxItems: 1,
      leaseMinutes: 20,
      updateRow: s.updateRow,
      getRow: s.getRow,
    })
    assert.equal(result.processed, 1)
    assert.equal(s.get("r1").status, "generating")
  })

  it("leaseFields writes the seed from the current row (expected)", async () => {
    const s = store([requested("r1", { seed: 9 })])
    let patch
    const orig = s.updateRow
    await processQueue(
      queueOpts(s, {
        updateRow: async (id, body) => {
          if (body.lease_token) patch = body
          return orig(id, body)
        },
        leaseFields: (row, current) => ({
          seed: current.seed != null ? current.seed : row.seed,
        }),
      })
    )
    assert.equal(patch.seed, 9)
    assert.equal(patch.status, "generating")
  })
})

describe("domain worker libs call the shared queue", () => {
  it("artwork and caption worker libs import pipeline modules (expected)", () => {
    const art = readFileSync(join(root, "tools/artwork-worker-lib.mjs"), "utf8")
    const cap = readFileSync(join(root, "tools/caption-worker-lib.mjs"), "utf8")
    assert.match(art, /pipeline\/lease\.mjs/)
    assert.match(art, /pipeline\/worker\.mjs/)
    assert.match(cap, /pipeline\/lease\.mjs/)
    assert.match(cap, /pipeline\/worker\.mjs/)
    assert.doesNotMatch(art, /function reclaimExpired/)
    assert.doesNotMatch(cap, /function reclaimExpired/)
    assert.doesNotMatch(art, /function canLease/)
    assert.doesNotMatch(cap, /function canLease/)
  })
})
