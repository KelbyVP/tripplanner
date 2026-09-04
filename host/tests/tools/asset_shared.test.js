/**
 * Unit tests for the shared asset CLI engine (invariant I3, asset level).
 *
 * `host/tools/asset-lease-lib.mjs`   - lease / claim / queue skeleton
 * `host/tools/asset-review-lib.mjs`  - review CLI parse / summarize / dispatch
 * `host/tools/asset-export-lib.mjs`  - publish set, bundle version, atomic write
 *
 * The twin suites (tests/artwork/worker_*.test.js, tests/caption/worker_*.test.js,
 * tests/artwork/export.test.js, tests/caption/export.test.js) are the regression
 * harness for the adapters. This file covers the shared engine directly,
 * including the seams the adapters do not reach.
 *
 * The writeManifest ordering test is a bug reproduction: the caption exporter
 * wrote its manifest with a plain writeFileSync while the artwork exporter used
 * tmp+rename, so an interrupted caption export left a truncated manifest that
 * the client gate hashes.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { mkdtempSync, readFileSync, rmSync } from "node:fs"
import { tmpdir } from "node:os"
import { dirname, join } from "node:path"

import {
  newLeaseToken,
  reclaimExpired,
  leaseExpiry,
  canLease,
  claimableFilter,
  parseParamsJson,
  shouldContinueLoop,
  pickRequested,
  storedStatus,
  failRow,
  runQueue,
  TERMINAL,
} from "../../tools/asset-lease-lib.mjs"
import {
  parseReviewFlags,
  summarize,
  formatSummary,
  rejectPayload,
  makeCanApprove,
  makeReviewCommand,
} from "../../tools/asset-review-lib.mjs"
import {
  logQueueResult,
  runWorkerMain,
} from "../../tools/artwork-cli-bootstrap.mjs"
import {
  pickPublishSet,
  nextBundleVersion,
  writeJsonAtomic,
} from "../../tools/asset-export-lib.mjs"
import { writeManifest } from "../../tools/export-caption-bundle-lib.mjs"

const NOW = new Date("2026-08-22T12:00:00Z")

function store(rows) {
  const map = new Map()
  for (const r of rows) map.set(r.id, { ...r })
  return {
    rows: () => rows,
    calls: [],
    getRow: async (id) => {
      const r = map.get(id)
      return r ? { ...r } : null
    },
    updateRow: async (id, patch) => {
      const cur = map.get(id) || { id }
      map.set(id, { ...cur, ...patch })
      return { ...map.get(id) }
    },
    stored: (id) => map.get(id),
    set: (id, patch) => map.set(id, { ...(map.get(id) || { id }), ...patch }),
  }
}

function requested(id, extra = {}) {
  return {
    id,
    status: "requested",
    subject_key: "days:" + id,
    role: "hero",
    attempt: 1,
    created: "2026-08-01T00:00:00Z",
    ...extra,
  }
}

describe("asset-lease-lib pure helpers", () => {
  it("newLeaseToken is 32 hex characters and does not repeat (expected)", () => {
    const a = newLeaseToken()
    const b = newLeaseToken()
    assert.match(a, /^[0-9a-f]{32}$/)
    assert.notEqual(a, b)
  })

  it("reclaimExpired returns only generating rows past their lease (edge)", () => {
    const rows = [
      { id: "a", status: "generating", lease_expires: "2026-08-22T11:00:00Z" },
      { id: "b", status: "generating", lease_expires: "2026-08-22T13:00:00Z" },
      { id: "c", status: "generating" },
      { id: "d", status: "requested", lease_expires: "2026-08-22T11:00:00Z" },
    ]
    assert.deepEqual(
      reclaimExpired(rows, NOW).map((r) => r.id),
      ["a"]
    )
    assert.deepEqual(reclaimExpired(null, NOW), [])
    assert.deepEqual(
      reclaimExpired(rows, NOW.toISOString()).map((r) => r.id),
      ["a"]
    )
  })

  it("leaseExpiry adds the lease, falling back to the caller's default (edge)", () => {
    assert.equal(leaseExpiry(NOW, 5), "2026-08-22T12:05:00.000Z")
    assert.equal(leaseExpiry(NOW, 0), "2026-08-22T12:20:00.000Z")
    assert.equal(leaseExpiry(NOW, 0, 10), "2026-08-22T12:10:00.000Z")
    assert.equal(leaseExpiry(NOW.toISOString(), 1), "2026-08-22T12:01:00.000Z")
  })

  it("canLease accepts requested rows and expired leases only (edge)", () => {
    assert.equal(canLease(null, NOW), false)
    assert.equal(canLease({ status: "requested" }, NOW), true)
    assert.equal(canLease({ status: "generating" }, NOW), false)
    assert.equal(
      canLease({ status: "generating", lease_expires: "2026-08-22T11:00:00Z" }, NOW),
      true
    )
    assert.equal(
      canLease({ status: "generating", lease_expires: "2026-08-22T13:00:00Z" }, NOW),
      false
    )
    assert.equal(canLease({ status: "approved" }, NOW.toISOString()), false)
  })

  it("claimableFilter quotes the instant into a PocketBase filter (expected)", () => {
    assert.equal(
      claimableFilter(NOW),
      'status = "requested" || (status = "generating" && lease_expires < "2026-08-22T12:00:00.000Z")'
    )
    assert.equal(claimableFilter(NOW.toISOString()), claimableFilter(NOW))
  })

  it("parseParamsJson never throws on junk (error)", () => {
    assert.deepEqual(parseParamsJson(null), {})
    assert.deepEqual(parseParamsJson({ params_json: "" }), {})
    assert.deepEqual(parseParamsJson({ params_json: '{"a":1}' }), { a: 1 })
    assert.deepEqual(parseParamsJson({ params_json: { a: 1 } }), { a: 1 })
    assert.deepEqual(parseParamsJson({ params_json: "[1,2]" }), {})
    assert.deepEqual(parseParamsJson({ params_json: [1, 2] }), {})
    assert.deepEqual(parseParamsJson({ params_json: "not json" }), {})
  })

  it("shouldContinueLoop stops on stop, zero, and junk intervals (edge)", () => {
    assert.equal(shouldContinueLoop(), false)
    assert.equal(shouldContinueLoop({ intervalSeconds: 30 }), true)
    assert.equal(shouldContinueLoop({ intervalSeconds: 30, stop: true }), false)
    assert.equal(shouldContinueLoop({ intervalSeconds: 0 }), false)
    assert.equal(shouldContinueLoop({ intervalSeconds: "x" }), false)
  })

  it("pickRequested orders oldest first, caps, and honours eligible (expected)", () => {
    const rows = [
      requested("b", { created: "2026-08-02T00:00:00Z" }),
      requested("a", { created: "2026-08-01T00:00:00Z" }),
      requested("c", { created: "2026-08-03T00:00:00Z" }),
      { id: "d", status: "approved" },
      null,
    ]
    assert.deepEqual(
      pickRequested(rows, 2).map((r) => r.id),
      ["a", "b"]
    )
    assert.deepEqual(
      pickRequested(rows, null).map((r) => r.id),
      ["a"]
    )
    assert.deepEqual(
      pickRequested(rows, 5, (r) => r.id !== "a").map((r) => r.id),
      ["b", "c"]
    )
    assert.deepEqual(pickRequested(null, 5), [])
  })

  it("TERMINAL names the four statuses a worker must never overwrite (expected)", () => {
    assert.deepEqual(Object.keys(TERMINAL).sort(), [
      "failed",
      "published",
      "rejected",
      "superseded",
    ])
  })
})

describe("asset-lease-lib storedStatus and failRow", () => {
  it("storedStatus reads through getRow when present (expected)", async () => {
    const s = store([requested("a")])
    s.set("a", { status: "published" })
    assert.equal(await storedStatus(s.getRow, { id: "a", status: "requested" }), "published")
    assert.equal(await storedStatus(undefined, { id: "a", status: "requested" }), "requested")
    assert.equal(await storedStatus(undefined, null), null)
  })

  it("failRow writes failed with the caller's patch merged (expected)", async () => {
    const s = store([requested("a")])
    const log = []
    await failRow({
      updateRow: s.updateRow,
      row: s.rows()[0],
      error: "boom",
      log,
      getRow: s.getRow,
      patch: { attempt: 4 },
    })
    assert.equal(s.stored("a").status, "failed")
    assert.equal(s.stored("a").error, "boom")
    assert.equal(s.stored("a").attempt, 4)
    assert.equal(s.stored("a").lease_expires, "")
    assert.equal(s.stored("a").lease_token, "")
    assert.deepEqual(log, [
      { id: "a", subject_key: "days:a", result: "failed", error: "boom", seconds: 0 },
    ])
  })

  it("failRow refuses to overwrite a terminal status (error)", async () => {
    const s = store([requested("a")])
    s.set("a", { status: "published" })
    const log = []
    await failRow({
      updateRow: s.updateRow,
      row: s.rows()[0],
      error: "boom",
      log,
      getRow: s.getRow,
    })
    assert.equal(s.stored("a").status, "published")
    assert.deepEqual(log, [
      {
        id: "a",
        subject_key: "days:a",
        result: "skipped",
        error: "already published",
        seconds: 0,
      },
    ])
  })

  it("failRow honours a caller-supplied terminal set (edge)", async () => {
    const s = store([requested("a")])
    s.set("a", { status: "approved" })
    const log = []
    await failRow({
      updateRow: s.updateRow,
      row: s.rows()[0],
      error: "boom",
      log,
      getRow: s.getRow,
      terminal: { approved: true },
    })
    assert.equal(s.stored("a").status, "approved")
    assert.equal(log[0].result, "skipped")
  })
})

describe("asset-lease-lib runQueue", () => {
  function opts(s, extra = {}) {
    return {
      rows: s.rows(),
      now: NOW,
      max: 1,
      leaseMinutes: 10,
      updateRow: s.updateRow,
      getRow: s.getRow,
      processRow: async () => ({ processed: 1 }),
      ...extra,
    }
  }

  it("an empty queue does no work (expected)", async () => {
    const s = store([])
    const out = await runQueue(opts(s))
    assert.deepEqual(out, { ok: true, processed: 0, log: [] })
  })

  it("leases a requested row and calls processRow once (expected)", async () => {
    const s = store([requested("a")])
    const seen = []
    const out = await runQueue(
      opts(s, {
        leaseExtra: (row) => ({ seed: 77 }),
        processRow: async (row, ctx) => {
          seen.push({ id: row.id, token: ctx.token, lease: ctx.lease })
          ctx.log.push({ id: row.id, result: "approved" })
          return { processed: 1 }
        },
      })
    )
    assert.equal(out.processed, 1)
    assert.equal(seen.length, 1)
    assert.match(seen[0].token, /^[0-9a-f]{32}$/)
    assert.equal(seen[0].lease, "2026-08-22T12:10:00.000Z")
    assert.equal(s.stored("a").status, "generating")
    assert.equal(s.stored("a").seed, 77)
    assert.deepEqual(out.log, [{ id: "a", result: "approved" }])
  })

  it("reclaims an expired lease before picking the batch (expected)", async () => {
    const s = store([
      {
        id: "a",
        status: "generating",
        subject_key: "days:a",
        attempt: 2,
        lease_expires: "2026-08-22T11:00:00Z",
        created: "2026-08-01T00:00:00Z",
      },
    ])
    const out = await runQueue(opts(s))
    assert.equal(out.log[0].result, "reclaimed")
    assert.equal(out.processed, 1)
    // reclaim bumped attempt, then the same pass leased it again
    assert.equal(s.stored("a").attempt, 3)
    assert.equal(s.stored("a").status, "generating")
  })

  it("skips a row whose lease is still held (edge)", async () => {
    const s = store([
      {
        id: "a",
        status: "generating",
        subject_key: "days:a",
        lease_expires: "2026-08-22T13:00:00Z",
      },
    ])
    let ran = 0
    const out = await runQueue(opts(s, { processRow: async () => { ran += 1 } }))
    assert.equal(ran, 0)
    assert.equal(out.processed, 0)
    assert.deepEqual(out.log, [{ id: "a", result: "skipped" }])
  })

  it("skips when the stored row is no longer leasable (edge)", async () => {
    const s = store([requested("a")])
    s.set("a", { status: "approved" })
    let ran = 0
    const out = await runQueue(opts(s, { processRow: async () => { ran += 1 } }))
    assert.equal(ran, 0)
    assert.equal(out.processed, 0)
    assert.deepEqual(out.log, [{ id: "a", result: "skipped" }])
  })

  it("skips when another worker won the token race (error)", async () => {
    const s = store([requested("a")])
    let ran = 0
    const getRow = async (id) => {
      const r = await s.getRow(id)
      if (r && r.lease_token) return { ...r, lease_token: "someone-else" }
      return r
    }
    const out = await runQueue(
      opts(s, { getRow, processRow: async () => { ran += 1 } })
    )
    assert.equal(ran, 0)
    assert.equal(out.processed, 0)
    assert.deepEqual(out.log, [{ id: "a", result: "skipped" }])
  })

  it("skips when the stored row vanished after the lease write (error)", async () => {
    const s = store([requested("a")])
    let n = 0
    const getRow = async (id) => {
      n += 1
      return n === 1 ? s.getRow(id) : null
    }
    const out = await runQueue(opts(s, { getRow }))
    assert.deepEqual(out.log, [{ id: "a", result: "skipped" }])
  })

  it("a failing preflight fails the row without ever leasing it (error)", async () => {
    const s = store([requested("a")])
    let ran = 0
    const out = await runQueue(
      opts(s, {
        preflight: () => ({ ok: false, error: "unknown role: nope" }),
        processRow: async () => { ran += 1 },
      })
    )
    assert.equal(ran, 0)
    assert.equal(out.processed, 1)
    assert.equal(s.stored("a").status, "failed")
    assert.equal(s.stored("a").error, "unknown role: nope")
    assert.equal(s.stored("a").lease_token, "")
    assert.equal(out.log[0].result, "failed")
  })

  it("a failing preflight merges its patch into the failed row (edge)", async () => {
    const s = store([requested("a")])
    const out = await runQueue(
      opts(s, {
        preflight: (row) => ({
          ok: false,
          error: "unknown role: banner",
          patch: { attempt: (row.attempt || 1) + 1 },
        }),
      })
    )
    assert.equal(out.processed, 1)
    assert.equal(s.stored("a").status, "failed")
    assert.equal(s.stored("a").attempt, 2)
  })

  it("a passing preflight hands its value to processRow (expected)", async () => {
    const s = store([requested("a")])
    let pre = null
    await runQueue(
      opts(s, {
        preflight: () => ({ ok: true, expected: { width: 8, height: 9 } }),
        processRow: async (row, ctx) => {
          pre = ctx.pre
          return { processed: 1 }
        },
      })
    )
    assert.deepEqual(pre, { ok: true, expected: { width: 8, height: 9 } })
  })

  it("processRow may decline to count the row as processed (edge)", async () => {
    const s = store([requested("a")])
    const out = await runQueue(
      opts(s, { processRow: async () => ({ processed: 0 }) })
    )
    assert.equal(out.processed, 0)
  })

  it("processRow that returns nothing counts as one (edge)", async () => {
    const s = store([requested("a")])
    const out = await runQueue(opts(s, { processRow: async () => {} }))
    assert.equal(out.processed, 1)
  })

  it("without getRow it works off the in-memory row and reports no leased row (edge)", async () => {
    const rows = [requested("a")]
    const writes = []
    let leased = "unset"
    const out = await runQueue({
      rows,
      now: null,
      max: 1,
      leaseMinutes: 10,
      updateRow: async (id, patch) => writes.push([id, patch]),
      processRow: async (row, ctx) => {
        leased = ctx.leased
        return { processed: 1 }
      },
    })
    assert.equal(out.processed, 1)
    assert.equal(leased, null)
    assert.equal(writes.length, 1)
    assert.equal(writes[0][1].status, "generating")
  })

  it("honours eligible when picking the batch (edge)", async () => {
    const s = store([requested("a"), requested("b", { created: "2026-08-02T00:00:00Z" })])
    const seen = []
    await runQueue(
      opts(s, {
        max: 5,
        eligible: (r) => r.id !== "a",
        processRow: async (row) => {
          seen.push(row.id)
          return { processed: 1 }
        },
      })
    )
    assert.deepEqual(seen, ["b"])
  })
})

describe("asset-review-lib", () => {
  it("parseReviewFlags reads every review flag (expected)", () => {
    assert.deepEqual(parseReviewFlags(["--summary"]), { summary: true })
    assert.deepEqual(parseReviewFlags(["--list"]), { list: true })
    assert.deepEqual(parseReviewFlags(["--approve", "x1"]), { approve: "x1" })
    assert.deepEqual(parseReviewFlags(["--reject", "x2", "--note", "why"]), {
      reject: "x2",
      note: "why",
    })
    assert.deepEqual(parseReviewFlags(["--id", "x3"]), { id: "x3" })
    assert.deepEqual(parseReviewFlags(["--nope"]), {})
    assert.deepEqual(parseReviewFlags(null), {})
  })

  it("summarize and formatSummary tally by status (expected)", () => {
    assert.deepEqual(summarize([{ status: "review" }, { status: "review" }, {}]), {
      review: 2,
      unknown: 1,
    })
    assert.deepEqual(summarize(null), {})
    assert.equal(formatSummary({ review: 2, approved: 1 }), "approved 1\nreview 2")
    assert.equal(formatSummary({}), "none 0")
    assert.equal(formatSummary(null), "none 0")
  })

  it("rejectPayload requires a note (error)", () => {
    assert.deepEqual(rejectPayload("  bad crop "), {
      ok: true,
      status: "rejected",
      review_note: "bad crop",
    })
    assert.deepEqual(rejectPayload("   "), {
      ok: false,
      error: "reject note is required",
    })
    assert.deepEqual(rejectPayload(null), {
      ok: false,
      error: "reject note is required",
    })
  })

  describe("makeReviewCommand", () => {
    function fakePb(rows) {
      const calls = []
      return {
        calls,
        collection: (name) => ({
          getFullList: async (opts) => {
            calls.push(["getFullList", name, opts && opts.filter])
            return rows
          },
          getOne: async (id) => {
            calls.push(["getOne", name, id])
            return rows.find((r) => r.id === id)
          },
          update: async (id, patch) => {
            calls.push(["update", name, id, patch])
            return { id, ...patch }
          },
        }),
      }
    }

    const cmd = makeReviewCommand({
      collection: "widgets",
      canApprove: (row) =>
        row && row.ready ? { ok: true } : { ok: false, error: "not ready" },
    })

    it("--summary tallies the whole collection (expected)", async () => {
      const pb = fakePb([{ id: "a", status: "review" }])
      const out = await cmd(pb, { summary: true })
      assert.equal(out.ok, true)
      assert.equal(out.text, "review 1")
      assert.deepEqual(out.counts, { review: 1 })
      assert.deepEqual(pb.calls[0], ["getFullList", "widgets", undefined])
    })

    it("--list filters to review and returns the rows (expected)", async () => {
      const pb = fakePb([{ id: "a", status: "review" }])
      const out = await cmd(pb, { list: true })
      assert.equal(out.ok, true)
      assert.deepEqual(out.rows, [{ id: "a", status: "review" }])
      assert.deepEqual(pb.calls[0], ["getFullList", "widgets", 'status = "review"'])
    })

    it("--list hands the rows to the per-side list hook (edge)", async () => {
      const seen = []
      const withList = makeReviewCommand({
        collection: "widgets",
        canApprove: () => ({ ok: true }),
        list: async (pb, rows, io) => {
          seen.push([rows.length, io && io.tag])
          return { listed: ["one"] }
        },
      })
      const pb = fakePb([{ id: "a", status: "review" }])
      const out = await withList(pb, { list: true }, { tag: "io" })
      assert.deepEqual(seen, [[1, "io"]])
      assert.deepEqual(out.listed, ["one"])
      assert.deepEqual(out.rows, [{ id: "a", status: "review" }])
    })

    it("--approve refuses a row the per-side gate rejects (error)", async () => {
      const pb = fakePb([{ id: "a", ready: false }])
      const out = await cmd(pb, { approve: "a" })
      assert.deepEqual(out, { ok: false, error: "not ready" })
      assert.equal(pb.calls.filter((c) => c[0] === "update").length, 0)
    })

    it("--approve writes approved when the gate passes (expected)", async () => {
      const pb = fakePb([{ id: "a", ready: true }])
      const out = await cmd(pb, { approve: "a" })
      assert.equal(out.ok, true)
      assert.deepEqual(pb.calls[1], ["update", "widgets", "a", { status: "approved" }])
    })

    it("--reject writes the note, and refuses without one (error)", async () => {
      const pb = fakePb([{ id: "a" }])
      assert.deepEqual(await cmd(pb, { reject: "a" }), {
        ok: false,
        error: "reject note is required",
      })
      const out = await cmd(pb, { reject: "a", note: "blurry" })
      assert.equal(out.ok, true)
      assert.deepEqual(pb.calls[0], [
        "update",
        "widgets",
        "a",
        { status: "rejected", review_note: "blurry" },
      ])
    })

    it("no action is an error, not a silent no-op (error)", async () => {
      const pb = fakePb([])
      assert.deepEqual(await cmd(pb, {}), { ok: false, error: "no review action" })
      assert.deepEqual(await cmd(pb), { ok: false, error: "no review action" })
    })
  })
})

describe("asset-export-lib", () => {
  it("pickPublishSet keeps the newest row per subject_key|role (expected)", () => {
    // `created` decides, not `updated` (defect C46): pickPublishSet's own
    // caller writes `status` onto every row it publishes or supersedes, and
    // that bumps `updated`. `updated` is inverted here so this test fails again
    // if the comparator ever reads it.
    const rows = [
      {
        id: "old",
        subject_key: "days:1",
        role: "hero",
        created: "2026-08-01T00:00:00Z",
        updated: "2026-08-03T00:00:00Z",
      },
      {
        id: "new",
        subject_key: "days:1",
        role: "hero",
        created: "2026-08-02T00:00:00Z",
        updated: "2026-08-02T00:00:00Z",
      },
      { id: "other", subject_key: "days:2", role: "hero", created: "2026-08-01T00:00:00Z" },
    ]
    const out = pickPublishSet(rows)
    assert.deepEqual(out.publish.map((r) => r.id), ["new", "other"])
    assert.deepEqual(out.supersede.map((r) => r.id), ["old"])
    assert.deepEqual(pickPublishSet(null), { publish: [], supersede: [] })
  })

  it("pickPublishSet applies the caller's role default (edge)", () => {
    const rows = [
      { id: "a", subject_key: "days:1", created: "2026-08-02T00:00:00Z" },
      { id: "b", subject_key: "days:1", role: "hero", created: "2026-08-01T00:00:00Z" },
    ]
    assert.equal(pickPublishSet(rows, "hero").publish.length, 1)
    assert.equal(pickPublishSet(rows).publish.length, 2)
  })

  it("nextBundleVersion increments within the day and resets across days (expected)", () => {
    assert.equal(nextBundleVersion(null, "2026-08-22"), "2026.08.22.1")
    assert.equal(
      nextBundleVersion({ bundle_version: "2026.08.22.1" }, "2026-08-22"),
      "2026.08.22.2"
    )
    assert.equal(
      nextBundleVersion({ bundle_version: "2026.08.21.7" }, "2026-08-22"),
      "2026.08.22.1"
    )
    assert.equal(
      nextBundleVersion({ bundle_version: "2026.08.22.x" }, "2026-08-22"),
      "2026.08.22.1"
    )
    assert.match(nextBundleVersion(null), /^\d{4}\.\d{2}\.\d{2}\.1$/)
  })

  it("writeJsonAtomic makes the directory, writes a tmp file, then renames (expected)", () => {
    const ops = []
    const fsImpl = {
      mkdirSync: (dir, o) => ops.push(["mkdir", dir, o && o.recursive]),
      writeFileSync: (p, body, enc) => ops.push(["writeFile", p, enc]),
      renameSync: (a, b) => ops.push(["rename", a, b]),
    }
    const dest = join("out", "dir", "thing.json")
    const body = writeJsonAtomic(dest, { a: 1 }, fsImpl)
    assert.deepEqual(body, { a: 1 })
    assert.deepEqual(ops, [
      ["mkdir", dirname(dest), true],
      ["writeFile", dest + ".tmp", "utf8"],
      ["rename", dest + ".tmp", dest],
    ])
  })

  it("writeJsonAtomic really lands the file on disk (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-atomic-"))
    try {
      const dest = join(dir, "nested", "m.json")
      writeJsonAtomic(dest, { hello: "world" })
      assert.deepEqual(JSON.parse(readFileSync(dest, "utf8")), { hello: "world" })
      assert.ok(readFileSync(dest, "utf8").endsWith("\n"))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})

describe("caption export writes its manifest atomically", () => {
  it("writeManifest goes tmp-then-rename, like the artwork exporter (expected)", () => {
    const ops = []
    const fsImpl = {
      mkdirSync: (dir, o) => ops.push(["mkdir", o && o.recursive]),
      writeFileSync: (p, body) => ops.push(["writeFile", p]),
      renameSync: (a, b) => ops.push(["rename", a, b]),
    }
    const dest = join("out", "captions_manifest.json")
    const body = writeManifest(
      dest,
      { bundle_version: "2026.08.22.1", voice_version: "v1", entries: {} },
      fsImpl
    )
    assert.deepEqual(body, {
      bundle_version: "2026.08.22.1",
      voice_version: "v1",
      // TDD step 2.6 (gap C17b): a bundle names the scope it came from. Empty
      // here because this plan has none, which is the shape a manifest written
      // before 2.6 has and the client must still read.
      scope: "",
      entries: {},
    })
    assert.deepEqual(
      ops,
      [
        ["mkdir", true],
        ["writeFile", dest + ".tmp"],
        ["rename", dest + ".tmp", dest],
      ],
      "an interrupted caption export must not leave a half-written manifest " +
        "where the client gate hashes one"
    )
  })
})

describe("asset-review-lib makeCanApprove", () => {
  const complete = { ok: true, missing: [] }

  it("approves a review row whose content is present (expected)", () => {
    const gate = makeCanApprove({
      provenanceComplete: () => complete,
      contentPresent: () => true,
      emptyContentError: "image is empty",
    })
    assert.deepEqual(gate({ status: "review" }), { ok: true })
  })

  it("names every missing provenance field (error)", () => {
    const gate = makeCanApprove({
      provenanceComplete: () => ({ ok: false, missing: ["seed", "model_id"] }),
      contentPresent: () => true,
      emptyContentError: "image is empty",
    })
    assert.deepEqual(gate({ status: "review" }), {
      ok: false,
      error: "provenance incomplete: seed, model_id",
      missing: ["seed", "model_id"],
    })
  })

  it("refuses a row that is not in review, and a null row (edge)", () => {
    const gate = makeCanApprove({
      provenanceComplete: () => complete,
      contentPresent: () => true,
      emptyContentError: "text is empty",
    })
    assert.deepEqual(gate({ status: "approved" }), {
      ok: false,
      error: "status is approved, not review",
    })
    assert.deepEqual(gate(null), {
      ok: false,
      error: "status is null, not review",
    })
  })

  it("carries each asset's own empty-content message (boundary)", () => {
    const image = makeCanApprove({
      provenanceComplete: () => complete,
      contentPresent: () => false,
      emptyContentError: "image is empty",
    })
    const text = makeCanApprove({
      provenanceComplete: () => complete,
      contentPresent: () => false,
      emptyContentError: "text is empty",
    })
    assert.deepEqual(image({ status: "review" }), { ok: false, error: "image is empty" })
    assert.deepEqual(text({ status: "review" }), { ok: false, error: "text is empty" })
  })
})

describe("the shared worker CLI main", () => {
  function provider(id) {
    return () => ({ ok: true, id, generate: () => ({}) })
  }

  it("prints one line per queue result, with blanks filled (expected)", () => {
    const lines = []
    logQueueResult(
      {
        log: [
          { id: "r1", subject_key: "days:d1", seconds: 3, result: "ok" },
          { id: "r2", result: "failed" },
        ],
      },
      "fake",
      (l) => lines.push(l)
    )
    assert.deepEqual(lines, ["r1 days:d1 fake 3 ok", "r2  fake 0 failed"])
  })

  it("prints nothing for a missing or empty result (edge)", () => {
    const lines = []
    logQueueResult(null, "fake", (l) => lines.push(l))
    logQueueResult({}, "fake", (l) => lines.push(l))
    logQueueResult({ log: [] }, "fake", (l) => lines.push(l))
    assert.deepEqual(lines, [])
  })

  it("runs exactly one pass when the interval says stop (expected)", async () => {
    const passes = []
    await runWorkerMain({
      argv: ["--provider", "fake"],
      label: "artwork-worker",
      parseFlags: () => ({ providerId: "fake", intervalSeconds: 0 }),
      getProvider: provider("fake"),
      shouldContinueLoop: () => false,
      runPass: async (flags, got, pb) => passes.push([got.id, pb.tag]),
      connect: async () => ({ tag: "pb" }),
    })
    assert.deepEqual(passes, [["fake", "pb"]])
  })

  it("loops, sleeping the interval, until shouldContinueLoop stops (edge)", async () => {
    const slept = []
    let passes = 0
    await runWorkerMain({
      argv: [],
      label: "caption-worker",
      parseFlags: () => ({ providerId: "fake", intervalSeconds: 30 }),
      getProvider: provider("fake"),
      shouldContinueLoop: ({ intervalSeconds, passIndex, stop }) => {
        assert.equal(intervalSeconds, 30)
        assert.equal(stop, false)
        return passIndex < 2
      },
      runPass: async () => {
        passes += 1
      },
      connect: async () => ({}),
      sleep: async (n) => slept.push(n),
    })
    assert.equal(passes, 3)
    assert.deepEqual(slept, [30, 30])
  })

  it("fails closed on an unknown provider, before connecting (error)", async () => {
    const errors = []
    const exits = []
    let connected = false
    await runWorkerMain({
      argv: ["--provider", "nope"],
      label: "caption-worker",
      parseFlags: () => ({ providerId: "nope" }),
      getProvider: () => ({ ok: false, error: "unknown provider nope" }),
      shouldContinueLoop: () => false,
      runPass: async () => {
        throw new Error("must not run a pass")
      },
      connect: async () => {
        connected = true
        return {}
      },
      error: (m) => errors.push(m),
      exit: (c) => exits.push(c),
    })
    assert.deepEqual(errors, ["FAIL caption-worker: unknown provider nope"])
    assert.deepEqual(exits, [1])
    assert.equal(connected, false, "it must not log in when the provider is unknown")
  })
})

