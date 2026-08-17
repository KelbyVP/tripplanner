/**
 * Shared lease helpers. Artwork and caption use one module.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import {
  reclaimExpired,
  canLease,
  leaseExpiry,
  claimableFilter,
  shouldContinueLoop,
  parseParamsJson,
  newLeaseToken,
} from "../../tools/pipeline/lease.mjs"

describe("leaseExpiry", () => {
  it("adds minutes in UTC (expected)", () => {
    const iso = leaseExpiry(new Date("2026-08-14T12:00:00Z"), 10)
    assert.equal(iso, "2026-08-14T12:10:00.000Z")
    assert.match(leaseExpiry(new Date("2026-08-13T12:00:00Z"), 20), /2026-08-13T12:20/)
  })

  it("accepts a string now and a missing minutes fallback (edge)", () => {
    const iso = leaseExpiry("2026-08-13T12:00:00.000Z", null, 20)
    assert.match(iso, /2026-08-13T12:20/)
    const captionDefault = leaseExpiry("2026-08-14T12:00:00Z", 0, 10)
    assert.match(captionDefault, /2026-08-14T12:10:00/)
    const artworkDefault = leaseExpiry("2026-08-13T12:00:00.000Z", null)
    assert.match(artworkDefault, /2026-08-13T12:20/)
  })
})

describe("canLease", () => {
  it("is true for requested and expired generating (expected)", () => {
    const now = new Date("2026-08-14T12:00:00Z")
    assert.equal(canLease(null, now), false)
    assert.equal(canLease({ status: "requested" }, now), true)
    assert.equal(
      canLease(
        { status: "generating", lease_expires: "2026-08-14T11:00:00Z" },
        now
      ),
      true
    )
    assert.equal(
      canLease(
        { status: "generating", lease_expires: "2026-08-14T13:00:00Z" },
        now
      ),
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
})

describe("reclaimExpired", () => {
  it("lists only expired generating rows (edge)", () => {
    const now = new Date("2026-08-14T12:00:00Z")
    const rows = [
      {
        id: "a",
        status: "generating",
        lease_expires: "2026-08-14T11:00:00Z",
      },
      {
        id: "b",
        status: "generating",
        lease_expires: "2026-08-14T13:00:00Z",
      },
      { id: "c", status: "requested" },
      { id: "d", status: "generating" },
    ]
    assert.deepEqual(reclaimExpired(rows, now).map((r) => r.id), ["a"])
    assert.deepEqual(reclaimExpired(null, now), [])
    assert.equal(
      reclaimExpired(
        [{ id: "e", status: "generating", lease_expires: "2026-08-14T11:00:00Z" }],
        "2026-08-14T12:00:00Z"
      )[0].id,
      "e"
    )
    assert.deepEqual(
      reclaimExpired(
        [{ id: "x", status: "requested", lease_expires: "2026-08-13T11:00:00Z" }],
        "2026-08-13T12:00:00Z"
      ),
      []
    )
  })
})

describe("claimableFilter", () => {
  it("names requested and expired generating (expected)", () => {
    const f = claimableFilter(new Date("2026-08-14T12:00:00Z"))
    assert.match(f, /status = "requested"/)
    assert.match(f, /generating/)
    assert.match(f, /lease_expires/)
    assert.match(claimableFilter("2026-08-14T12:00:00Z"), /requested/)
  })
})

describe("shouldContinueLoop", () => {
  it("is false for one-shot and stop (edge)", () => {
    assert.equal(shouldContinueLoop({ intervalSeconds: 0 }), false)
    assert.equal(shouldContinueLoop({ intervalSeconds: 30, stop: true }), false)
    assert.equal(shouldContinueLoop({ intervalSeconds: 30 }), true)
    assert.equal(shouldContinueLoop(null), false)
    assert.equal(shouldContinueLoop({ intervalSeconds: "x" }), false)
    assert.equal(shouldContinueLoop({ intervalSeconds: -1 }), false)
    assert.equal(
      shouldContinueLoop({ intervalSeconds: 30, passIndex: 4, stop: false }),
      true
    )
  })
})

describe("parseParamsJson", () => {
  it("accepts JSON, objects, and junk (boundary)", () => {
    assert.deepEqual(parseParamsJson({ params_json: '{"seed":1,"steps":20}' }), {
      seed: 1,
      steps: 20,
    })
    assert.deepEqual(parseParamsJson({ params_json: { seed: 2 } }), { seed: 2 })
    assert.deepEqual(parseParamsJson({ params_json: "nope" }), {})
    assert.deepEqual(parseParamsJson({ params_json: "[1]" }), {})
    assert.deepEqual(parseParamsJson({ params_json: "" }), {})
    assert.deepEqual(parseParamsJson({ params_json: null }), {})
    assert.deepEqual(parseParamsJson(null), {})
  })
})

describe("newLeaseToken", () => {
  it("is 32 hex chars (expected)", () => {
    const token = newLeaseToken()
    assert.match(String(token), /^[0-9a-f]{32}$/)
    assert.notEqual(newLeaseToken(), token)
  })
})
