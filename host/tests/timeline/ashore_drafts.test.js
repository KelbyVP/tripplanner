/**
 * Brief 12 K13: the Escape seed carries the ashore window.
 *
 * The columns exist as of migration 013, but a column nothing writes paints
 * nothing. This pins the seed end of the chain: DAY_DEFS -> ashoreDefFor(kind)
 * -> buildEscapeDayDrafts() -> escapeDayBodies() -> the days upsert, which
 * host/tools/seed-escape-timeline.mjs forwards unchanged.
 *
 * The defaults key on KIND, never on a date list. A re-seed that omitted the
 * empty keys would leave a stale 16:30 on a day that became a sea day, and a
 * kind key survives an itinerary edit that no date table would.
 *
 * The offset column is NOT re-derived here. `segment_time_offset_min` is the
 * pre-existing eighth column and tests/timeline/ship_time_offset.test.js
 * already asserts its value for all 17 rows. What is new, and what this file
 * asserts, is that the seven ride in the SAME body as the offset - eight
 * columns per row, one write.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"

import {
  DAY_DEFS,
  ASHORE_PORT,
  ASHORE_NONE,
  ashoreDefFor,
} from "../../../kit/data/trips/reference-trip-data.js"
import {
  buildEscapeDayDrafts,
  escapeDayBodies,
} from "../../tools/escape-timeline-drafts.mjs"
import { assertRowShape } from "../schema/row_shape.js"

/** Migration 013's seven, in field-table order. */
const ASHORE_KEYS = [
  "arrival",
  "gangway_open",
  "all_aboard",
  "tender",
  "tender_out_min",
  "tender_back_min",
  "gangway_queue_min",
]

/** The nine Escape calls. DAY_DEFS is the source; this is the expected read. */
const PORT_DATES = [
  "2026-09-28",
  "2026-09-29",
  "2026-10-04",
  "2026-10-06",
  "2026-10-07",
  "2026-10-08",
  "2026-10-09",
  "2026-10-10",
  "2026-10-11",
]

const OWNER = {
  scopeId: "scopeA0000000000",
  createdBy: "kelby00000000000",
  tripId: "trip000000000000",
}

describe("ashoreDefFor keys on kind, not on a date", () => {
  it("gives a port day the K13 window (expected)", () => {
    assert.deepEqual(ashoreDefFor("port"), {
      arrival: "08:00",
      gangway_open: "08:00",
      all_aboard: "16:30",
      tender: false,
      tender_out_min: 0,
      tender_back_min: 0,
      gangway_queue_min: 0,
    })
  })

  it("gives every other kind an empty window (edge)", () => {
    for (const kind of ["sea", "embark", "disembark", "drive", "rest"]) {
      assert.deepEqual(ashoreDefFor(kind), {
        arrival: "",
        gangway_open: "",
        all_aboard: "",
        tender: false,
        tender_out_min: 0,
        tender_back_min: 0,
        gangway_queue_min: 0,
      })
    }
  })

  it("hands back a fresh object each call (boundary)", () => {
    // A shared object would let one day's edit reach every other day, and the
    // seed maps over seventeen of them.
    const a = ashoreDefFor("port")
    const b = ashoreDefFor("port")
    assert.notEqual(a, b)
    assert.notEqual(a, ASHORE_PORT)
    a.all_aboard = "23:59"
    assert.equal(b.all_aboard, "16:30")
    assert.equal(ASHORE_PORT.all_aboard, "16:30")
    assert.equal(ASHORE_NONE.all_aboard, "")
  })

  it("answers an unknown or missing kind as no window (error)", () => {
    for (const kind of [undefined, null, "", "PORT", "harbour"]) {
      assert.equal(ashoreDefFor(kind).all_aboard, "")
    }
  })
})

describe("Escape day drafts carry the ashore window", () => {
  const drafts = buildEscapeDayDrafts()

  it("gives all nine port calls 08:00 to 16:30 (expected)", () => {
    const ports = drafts.filter((d) => d.kind === "port")
    assert.deepEqual(
      ports.map((d) => d.date),
      PORT_DATES
    )
    for (const day of ports) {
      assert.equal(day.arrival, "08:00", `${day.date} lost arrival`)
      assert.equal(day.gangway_open, "08:00", `${day.date} lost gangway_open`)
      assert.equal(day.all_aboard, "16:30", `${day.date} lost all_aboard`)
    }
  })

  it("leaves the eight non-port days empty (edge)", () => {
    const others = drafts.filter((d) => d.kind !== "port")
    assert.equal(others.length, 8)
    assert.deepEqual(
      [...new Set(others.map((d) => d.kind))].sort(),
      ["disembark", "embark", "sea"]
    )
    for (const day of others) {
      assert.equal(day.arrival, "", `${day.date} invented an arrival`)
      assert.equal(day.gangway_open, "", `${day.date} invented a gangway_open`)
      assert.equal(day.all_aboard, "", `${day.date} invented an all_aboard`)
    }
  })

  it("writes tender false and three zero durations on all 17 (boundary)", () => {
    assert.equal(drafts.length, 17)
    for (const day of drafts) {
      assert.equal(day.tender, false, `${day.date} is tender`)
      assert.equal(day.tender_out_min, 0)
      assert.equal(day.tender_back_min, 0)
      assert.equal(day.gangway_queue_min, 0)
    }
  })

  it("covers every DAY_DEFS anchor and invents no key days cannot hold (error)", () => {
    const dates = new Set(drafts.map((d) => d.date))
    for (const def of DAY_DEFS) {
      assert.ok(dates.has(def.date), `${def.date} fell out of the calendar`)
    }
    for (const day of drafts) assertRowShape("days", day)
  })
})

describe("Escape day seed bodies carry eight columns per row", () => {
  const bodies = escapeDayBodies(OWNER)

  it("rides the seven beside segment_time_offset_min in one body (expected)", () => {
    assert.equal(bodies.length, 17)
    for (const body of bodies) {
      for (const key of ASHORE_KEYS) {
        assert.ok(
          Object.prototype.hasOwnProperty.call(body, key),
          `${body.date} seed body drops ${key}`
        )
      }
      assert.equal(
        typeof body.segment_time_offset_min,
        "number",
        `${body.date} seed body drops the offset`
      )
    }
  })

  it("keeps the port window through the body mapping (edge)", () => {
    const halifax = bodies.find((b) => b.date === "2026-09-28")
    assert.equal(halifax.kind, "port")
    assert.equal(halifax.gangway_open, "08:00")
    assert.equal(halifax.all_aboard, "16:30")
    const sea = bodies.find((b) => b.date === "2026-09-27")
    assert.equal(sea.kind, "sea")
    assert.equal(sea.gangway_open, "")
    assert.equal(sea.all_aboard, "")
  })

  it("writes every key on every row, so a re-seed clears a stale window (boundary)", () => {
    // K13: the upsert body always carries all seven. Omitting the empty keys
    // would leave 16:30 on a day the itinerary turned into a sea day.
    const keySets = new Set(bodies.map((b) => Object.keys(b).sort().join(",")))
    assert.equal(keySets.size, 1, "the seed writes a different shape per row")
  })

  it("invents no column days cannot hold (error)", () => {
    for (const body of bodies) {
      assertRowShape("days", body)
      assert.equal(
        Object.prototype.hasOwnProperty.call(body, "queue_min"),
        false,
        "K10: gangway_queue_min is the only gangway-queue column"
      )
    }
  })
})
