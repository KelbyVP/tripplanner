/**
 * Seam: the walk worker's claim protocol -- which it does not own.
 *
 * Reclaiming an expired lease, skipping one another worker still holds,
 * re-reading the row before leasing it and verifying the written token won the
 * race are IDENTICAL on every asset worker and live once, in
 * host/tools/asset-lease-lib.mjs. This file drives that engine through the walk
 * worker: if a walk-shaped copy of the protocol ever appears, these cases pass
 * against the copy and `host/tests/tools/twin_parity.test.js` is what fails.
 *
 * The queue order is here for a reason with a name. Defect C46: the
 * comparators had no deterministic tiebreak, so two rows sharing a `created`
 * value -- routine, because 012_autodate.js back-filled every legacy row with
 * one sentinel timestamp -- ordered on whatever PocketBase returned first. One
 * subject then starves while another is re-leased on every pass.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { generate as fakeGenerate } from "../../tools/walk-providers/fake.mjs"
import {
  canLease,
  claimableFilter,
  reclaimExpired,
  shouldContinueLoop,
  parseParamsJson,
  processQueue,
} from "../../tools/walk-worker-lib.mjs"
import { pickRequested, leaseExpiry } from "../../tools/asset-lease-lib.mjs"
import { store, requestedWalk } from "./worker_support.js"

const NOW = new Date("2026-08-24T12:00:00Z")

function queueOpts(s, extras = {}) {
  return {
    rows: s.rows(),
    provider: { id: "fake", generate: extras.generate || fakeGenerate },
    now: NOW,
    maxWalks: extras.maxWalks == null ? 1 : extras.maxWalks,
    leaseMinutes: 20,
    updateRow: extras.updateRow || s.updateRow,
    getRow: extras.getRow === undefined ? s.getRow : extras.getRow,
  }
}

describe("the queue order is FIFO with an id tiebreak (C46)", () => {
  it("oldest created first (expected)", () => {
    const rows = [
      requestedWalk("r3", { created: "2026-08-24 12:00:00" }),
      requestedWalk("r1", { created: "2026-08-24 10:00:00" }),
      requestedWalk("r2", { created: "2026-08-24 11:00:00" }),
    ]
    assert.deepEqual(pickRequested(rows, 3).map((r) => r.id), ["r1", "r2", "r3"])
  })

  it("rows sharing the autodate sentinel order on id, not on arrival (edge)", () => {
    const legacy = "1970-01-01 00:00:00.000Z"
    const rows = [
      requestedWalk("wc", { created: legacy }),
      requestedWalk("wa", { created: legacy }),
      requestedWalk("wb", { created: legacy }),
    ]
    assert.deepEqual(pickRequested(rows, 3).map((r) => r.id), ["wa", "wb", "wc"])
    // Same set, different arrival order, same answer. That is the whole point.
    assert.deepEqual(
      pickRequested([rows[1], rows[2], rows[0]], 3).map((r) => r.id),
      ["wa", "wb", "wc"]
    )
  })

  it("only requested rows are picked, and the cap holds (boundary)", () => {
    const rows = [
      requestedWalk("r1"),
      requestedWalk("r2", { status: "review" }),
      requestedWalk("r3", { status: "approved" }),
    ]
    assert.deepEqual(pickRequested(rows, 5).map((r) => r.id), ["r1"])
    assert.deepEqual(pickRequested([requestedWalk("a"), requestedWalk("b")], 1).length, 1)
  })
})

describe("canLease / claimableFilter / reclaimExpired", () => {
  it("a requested row is leasable; a live generating row is not (expected)", () => {
    assert.equal(canLease(requestedWalk("r1"), NOW), true)
    assert.equal(
      canLease(
        requestedWalk("r1", {
          status: "generating",
          lease_expires: "2026-08-24T13:00:00Z",
        }),
        NOW
      ),
      false
    )
  })

  it("a generating row whose lease ran out is leasable again (edge)", () => {
    const stale = requestedWalk("r1", {
      status: "generating",
      lease_expires: "2026-08-24T11:00:00Z",
    })
    assert.equal(canLease(stale, NOW), true)
    assert.deepEqual(reclaimExpired([stale], NOW).map((r) => r.id), ["r1"])
  })

  it("a review row is never leasable, and null does not throw (boundary)", () => {
    assert.equal(canLease(requestedWalk("r1", { status: "review" }), NOW), false)
    assert.equal(canLease(null, NOW), false)
    assert.deepEqual(reclaimExpired(null, NOW), [])
  })

  it("the claimable filter names both claimable shapes (expected)", () => {
    const f = claimableFilter(NOW)
    assert.match(f, /status = "requested"/)
    assert.match(f, /status = "generating" && lease_expires < "2026-08-24T12:00:00.000Z"/)
  })

  it("the lease window is the shared twenty-minute default (boundary)", () => {
    assert.equal(leaseExpiry(NOW), "2026-08-24T12:20:00.000Z")
    assert.equal(leaseExpiry(NOW, 5), "2026-08-24T12:05:00.000Z")
  })
})

describe("shouldContinueLoop", () => {
  it("a positive interval loops, zero does not (expected)", () => {
    assert.equal(shouldContinueLoop({ intervalSeconds: 30 }), true)
    assert.equal(shouldContinueLoop({ intervalSeconds: 0 }), false)
  })

  it("stop wins over any interval (edge)", () => {
    assert.equal(shouldContinueLoop({ intervalSeconds: 30, stop: true }), false)
    assert.equal(shouldContinueLoop({}), false)
  })
})

describe("processQueue drives the shared claim protocol", () => {
  it("a lease another worker still holds is skipped, not stolen (edge)", async () => {
    const s = store([
      requestedWalk("r1", {
        status: "generating",
        lease_token: "held-by-someone-else",
        lease_expires: "2026-08-24T13:00:00Z",
      }),
    ])
    const result = await processQueue(queueOpts(s))
    assert.equal(s.get("r1").status, "generating")
    assert.equal(s.get("r1").lease_token, "held-by-someone-else")
    assert.ok(result.log.some((l) => l.result === "skipped"))
  })

  it("an expired lease is reclaimed, its attempt bumped, then answered (edge)", async () => {
    const s = store([
      requestedWalk("r1", {
        status: "generating",
        lease_token: "stale",
        lease_expires: "2026-08-24T11:00:00Z",
        attempt: 1,
      }),
    ])
    const result = await processQueue(queueOpts(s))
    const row = s.get("r1")
    assert.equal(row.attempt, 2)
    assert.equal(row.status, "review")
    assert.ok(result.log.some((l) => l.result === "reclaimed"))
  })

  it("losing the token race abandons the row rather than double-answering (edge)", async () => {
    const s = store([requestedWalk("r1")])
    let reads = 0
    const getRow = async (id) => {
      reads += 1
      const row = await s.getRow(id)
      // The lease write landed, then a rival worker overwrote the token before
      // the verification read. This worker must walk away.
      if (reads >= 2 && row) return { ...row, lease_token: "someone-else" }
      return row
    }
    const result = await processQueue(queueOpts(s, { getRow }))
    assert.equal(result.processed, 0)
    assert.ok(result.log.some((l) => l.result === "skipped"))
    assert.equal(s.get("r1").walk_min, undefined)
  })

  it("winning the token race answers the row (expected)", async () => {
    const s = store([requestedWalk("r1")])
    const result = await processQueue(queueOpts(s))
    assert.equal(result.processed, 1)
    assert.equal(s.get("r1").status, "review")
  })

  it("a row taken by another worker between pick and lease is skipped (edge)", async () => {
    const s = store([requestedWalk("r1")])
    const getRow = async (id) => {
      const row = await s.getRow(id)
      if (row && row.status === "requested") {
        return {
          ...row,
          status: "generating",
          lease_expires: "2026-08-24T13:00:00Z",
        }
      }
      return row
    }
    const result = await processQueue(queueOpts(s, { getRow }))
    assert.equal(result.processed, 0)
    assert.equal(s.get("r1").status, "requested")
  })

  it("with no getRow at all the lease still writes and the row answers (boundary)", async () => {
    const s = store([requestedWalk("r1")])
    const result = await processQueue(queueOpts(s, { getRow: null }))
    assert.equal(result.processed, 1)
    assert.equal(s.get("r1").status, "review")
  })
})

describe("parseParamsJson", () => {
  it("reads a stored JSON object (expected)", () => {
    assert.deepEqual(parseParamsJson({ params_json: '{"walk_min":25}' }), {
      walk_min: 25,
    })
  })

  it("blank, malformed and array payloads all answer {} (boundary)", () => {
    assert.deepEqual(parseParamsJson({ params_json: "" }), {})
    assert.deepEqual(parseParamsJson({ params_json: "{oops" }), {})
    assert.deepEqual(parseParamsJson({ params_json: "[1,2]" }), {})
    assert.deepEqual(parseParamsJson(null), {})
  })
})
