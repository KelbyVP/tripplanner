/**
 * The Escape's own `segments` row, and the seed that writes it.
 *
 * Migration 021 (G.5) is a MOVE: it copies each trip's `trips.ship` onto that
 * trip's segments and then drops the column. A trip with no segment row has
 * nowhere for the move to land, so the name is simply gone - a 200, no error,
 * a blank journal token, which is the exact failure K-12 was raised to close.
 * Nothing under host/tools/ ever created a `segments` row: the only writer in
 * the repository was host/tests/fixtures/reference-trip.js, which
 * seed-local-trip.mjs runs and which refuses to run against production. So the
 * client half of K-12 reads a collection the production seed never fills.
 *
 * The seed that owns the trip's timeline owns its legs too. These cases pin
 * the drafts AND the fact that the seed writes them: drafts nothing upserts
 * are the "authored but nothing imported it" shape this repository has been
 * caught by twice (C46, and the Phase 2.4 shared modules).
 */
import { test } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import {
  ESCAPE_START,
  ESCAPE_END,
  ESCAPE_SEGMENT_DRAFTS,
  escapeSegmentBodies,
  segmentDraftKey,
} from "../../tools/escape-timeline-drafts.mjs"
import { repoRoot } from "../../tools/lib/repo-root.mjs"
import { buildSeedReport } from "../../tools/lib/seed-report.mjs"

const seedSource = () =>
  readFileSync(join(repoRoot(), "host/tools/seed-escape-timeline.mjs"), "utf8")

test("the trip's sailing leg is a draft, spanning the trip and naming the vehicle", () => {
  assert.equal(ESCAPE_SEGMENT_DRAFTS.length, 1)
  const sail = ESCAPE_SEGMENT_DRAFTS[0]
  assert.equal(sail.kind, "sail")
  assert.equal(sail.start, ESCAPE_START)
  assert.equal(sail.end, ESCAPE_END)
  // The one value production held in trips.ship. 021 carries it onto the
  // segments of a trip that HAS segments; this row is why this trip has one.
  assert.equal(sail.vehicle_name, "Norwegian Escape")
  assert.equal(sail.operator, "Norwegian Cruise Line")
})

test("the drafts name no leg the itinerary does not cover", () => {
  // A homebound flight is real, but its dates lie outside trips.start..end and
  // no `days` row is on them, so seeding one into production adds a row that
  // can never be read and can only shadow. The fixture trip carries a flight
  // because it exercises the multi-leg case; production data is not a fixture.
  for (const draft of ESCAPE_SEGMENT_DRAFTS) {
    assert.ok(draft.start >= ESCAPE_START, draft.start)
    assert.ok(draft.end <= ESCAPE_END, draft.end)
  }
})

test("a body carries the owner columns every T1 row needs", () => {
  const bodies = escapeSegmentBodies({
    scopeId: "scope_a",
    createdBy: "user_kelby",
    tripId: "trip_escape",
  })
  assert.equal(bodies.length, ESCAPE_SEGMENT_DRAFTS.length)
  const sail = bodies[0]
  assert.equal(sail.scope, "scope_a")
  assert.equal(sail.created_by, "user_kelby")
  assert.equal(sail.trip, "trip_escape")
  assert.equal(sail.kind, "sail")
  assert.equal(sail.start, ESCAPE_START)
  assert.equal(sail.end, ESCAPE_END)
  assert.equal(sail.vehicle_name, "Norwegian Escape")
  assert.equal(sail.operator, "Norwegian Cruise Line")
})

test("the natural key is kind and start, so a re-run updates and never doubles", () => {
  const sail = ESCAPE_SEGMENT_DRAFTS[0]
  assert.equal(segmentDraftKey(sail), "sail|2026-09-26")
  // A server row spells a date as a full datetime body; the key must not care.
  assert.equal(
    segmentDraftKey({ kind: "sail", start: "2026-09-26 00:00:00.000Z" }),
    "sail|2026-09-26"
  )
  assert.equal(segmentDraftKey({ kind: "", start: "" }), "|")
})

test("the seed actually upserts the segments, and reconciles them", () => {
  // Drafts nothing writes are worse than no drafts: they read as a solved
  // problem. Pin the write site by name.
  const source = seedSource()
  assert.match(source, /escapeSegmentBodies/)
  assert.match(source, /"segments"/)
  assert.match(source, /segments:\s*\{/)
})

test("the report refuses to print a segment it lost track of", () => {
  assert.throws(
    () =>
      buildSeedReport({
        trip: "t",
        scope: "s",
        days: { total: 0, created: 0, updated: 0 },
        occasions: { total: 0, created: 0, updated: 0 },
        activities: { total: 0, created: 0, updated: 0 },
        segments: { total: 1, created: 0, updated: 0 },
        failures: [],
      }),
    /segments: 1 record unaccounted for/
  )
  const { report, exitCode } = buildSeedReport({
    trip: "t",
    scope: "s",
    days: { total: 0, created: 0, updated: 0 },
    occasions: { total: 0, created: 0, updated: 0 },
    activities: { total: 0, created: 0, updated: 0 },
    segments: { total: 1, created: 1, updated: 0 },
    failures: [],
  })
  assert.equal(exitCode, 0)
  assert.deepEqual(report.segments, { total: 1, created: 1, updated: 0 })
})

test("a failed segment is named, and the run is not ok", () => {
  const { report, exitCode } = buildSeedReport({
    trip: "t",
    scope: "s",
    days: { total: 0, created: 0, updated: 0 },
    occasions: { total: 0, created: 0, updated: 0 },
    activities: { total: 0, created: 0, updated: 0 },
    segments: { total: 1, created: 0, updated: 0 },
    failures: [
      { collection: "segments", key: "sail|2026-09-26", reason: "upsert failed: nope" },
    ],
  })
  assert.equal(report.ok, false)
  assert.equal(exitCode, 1)
  assert.equal(report.segments.failed, 1)
})
