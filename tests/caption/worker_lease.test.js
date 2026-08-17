/**
 * Caption worker lease and flag helpers (Brief 09).
 * --hold is parsed here, not by copying artwork parseWorkerFlags.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import {
  shouldContinueLoop,
  reclaimExpired,
  canLease,
  claimableFilter,
} from "../../tools/pipeline/lease.mjs"
import {
  parseCaptionWorkerFlags,
  pickRequested,
  leaseExpiry,
} from "../../tools/caption-worker-lib.mjs"
import { requestedCaption } from "./worker_support.js"

describe("parseCaptionWorkerFlags", () => {
  it("defaults are one caption, ollama-local, 10 minute lease, hold off (expected)", () => {
    const flags = parseCaptionWorkerFlags([])
    assert.equal(flags.maxCaptions, 1)
    assert.equal(flags.providerId, "ollama-local")
    assert.equal(flags.leaseMinutes, 10)
    assert.equal(flags.intervalSeconds, 0)
    assert.equal(flags.hold, false)
  })

  it("reads --hold --max-captions --provider --lease-minutes --interval-seconds (expected)", () => {
    const flags = parseCaptionWorkerFlags([
      "--max-captions",
      "3",
      "--provider",
      "fake",
      "--lease-minutes",
      "15",
      "--interval-seconds",
      "30",
      "--hold",
    ])
    assert.equal(flags.maxCaptions, 3)
    assert.equal(flags.providerId, "fake")
    assert.equal(flags.leaseMinutes, 15)
    assert.equal(flags.intervalSeconds, 30)
    assert.equal(flags.hold, true)
  })

  it("junk numbers fall back to defaults (error)", () => {
    const flags = parseCaptionWorkerFlags([
      "--max-captions",
      "nope",
      "--lease-minutes",
      "-1",
      "--interval-seconds",
      "x",
      "--unknown",
      "1",
    ])
    assert.equal(flags.maxCaptions, 1)
    assert.equal(flags.leaseMinutes, 10)
    assert.equal(flags.intervalSeconds, 0)
  })

  it("null argv is empty flags (edge)", () => {
    const flags = parseCaptionWorkerFlags(null)
    assert.equal(flags.hold, false)
    assert.equal(flags.providerId, "ollama-local")
  })
})

describe("lease helpers", () => {
  it("leaseExpiry adds minutes in UTC (expected)", () => {
    const iso = leaseExpiry(new Date("2026-08-14T12:00:00Z"), 10)
    assert.equal(iso, "2026-08-14T12:10:00.000Z")
  })

  it("canLease is true for requested and expired generating (expected)", () => {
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
  })

  it("reclaimExpired lists only expired generating rows (edge)", () => {
    const now = new Date("2026-08-14T12:00:00Z")
    const rows = [
      requestedCaption("a", {
        status: "generating",
        lease_expires: "2026-08-14T11:00:00Z",
      }),
      requestedCaption("b", {
        status: "generating",
        lease_expires: "2026-08-14T13:00:00Z",
      }),
      requestedCaption("c"),
      requestedCaption("d", { status: "generating" }),
    ]
    const expired = reclaimExpired(rows, now)
    assert.deepEqual(expired.map((r) => r.id), ["a"])
    assert.deepEqual(reclaimExpired(null, now), [])
    assert.equal(
      reclaimExpired(
        [
          requestedCaption("e", {
            status: "generating",
            lease_expires: "2026-08-14T11:00:00Z",
          }),
        ],
        "2026-08-14T12:00:00Z"
      )[0].id,
      "e"
    )
  })

  it("claimableFilter names requested and expired generating (expected)", () => {
    const f = claimableFilter(new Date("2026-08-14T12:00:00Z"))
    assert.match(f, /status = "requested"/)
    assert.match(f, /lease_expires/)
  })

  it("shouldContinueLoop is false for one-shot and stop (edge)", () => {
    assert.equal(shouldContinueLoop({ intervalSeconds: 0 }), false)
    assert.equal(shouldContinueLoop({ intervalSeconds: 30, stop: true }), false)
    assert.equal(shouldContinueLoop({ intervalSeconds: 30 }), true)
    assert.equal(shouldContinueLoop(null), false)
    assert.equal(shouldContinueLoop({ intervalSeconds: "x" }), false)
  })

  it("pickRequested caps and sorts by created (edge)", () => {
    const rows = [
      requestedCaption("b", { created: "2026-08-14 10:00:02" }),
      requestedCaption("a", { created: "2026-08-14 10:00:01" }),
    ]
    assert.deepEqual(pickRequested(rows, 1).map((r) => r.id), ["a"])
    assert.deepEqual(pickRequested(null, 1), [])
    assert.equal(pickRequested([requestedCaption("z")]).length, 1)
    const iso = leaseExpiry("2026-08-14T12:00:00Z", 0)
    assert.match(iso, /2026-08-14T12:10:00/)
    assert.equal(
      canLease({ status: "generating" }, new Date("2026-08-14T12:00:00Z")),
      false
    )
    assert.match(claimableFilter("2026-08-14T12:00:00Z"), /requested/)
  })
})
