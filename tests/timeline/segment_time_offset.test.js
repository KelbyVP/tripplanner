/**
 * Escape ship-time offset table (design brief 13 Q3 override).
 *
 * Product spec 6.4 derives ship time as UTC plus days.segment_time_offset_min.
 * A literal 0 makes every leave-by alarm compute against UTC. In Europe that
 * is two hours wrong. These tests pin the real table and both seed writers.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { DAY_DEFS } from "../fixtures/reference-trip-data.js"
import {
  ESCAPE_END,
  ESCAPE_SEGMENT_TIME_OFFSET_MIN,
  escapeSegmentTimeOffsetMin,
  escapeDayBodies,
  buildEscapeDayDrafts,
} from "../../tools/escape-timeline-drafts.mjs"

/** Real local UTC offset, in minutes, at each port on its call date. */
const PORT_LOCAL_OFFSET_MIN = [
  { date: "2026-09-26", port: "New York", offset: -240 },
  { date: "2026-09-28", port: "Halifax", offset: -180 },
  { date: "2026-09-29", port: "Sydney NS", offset: -180 },
  { date: "2026-10-04", port: "Ponta Delgada", offset: 0 },
  { date: "2026-10-06", port: "Madeira", offset: 60 },
  { date: "2026-10-07", port: "Gibraltar", offset: 120 },
  { date: "2026-10-08", port: "Motril", offset: 120 },
  { date: "2026-10-09", port: "Melilla", offset: 120 },
  { date: "2026-10-10", port: "Ibiza", offset: 120 },
  { date: "2026-10-11", port: "Palma de Mallorca", offset: 120 },
  { date: "2026-10-12", port: "Barcelona", offset: 120 },
]

/** Days that call at a port, in sailing order. */
const CALL_DATES = PORT_LOCAL_OFFSET_MIN.map((p) => p.date)

describe("Escape ship time offset table", () => {
  it("gives every one of the 17 days a finite offset", () => {
    const days = buildEscapeDayDrafts()
    assert.equal(days.length, 17)
    for (const day of days) {
      const offset = day.segment_time_offset_min
      assert.equal(
        typeof offset,
        "number",
        `${day.date} has no numeric segment_time_offset_min`
      )
      assert.ok(Number.isFinite(offset), `${day.date} offset is not finite`)
    }
  })

  it("matches the real local time at every port call", () => {
    for (const call of PORT_LOCAL_OFFSET_MIN) {
      assert.equal(
        escapeSegmentTimeOffsetMin(call.date),
        call.offset,
        `${call.port} on ${call.date} must read UTC${call.offset / 60}`
      )
    }
  })

  it("puts the Azores on summer time, UTC+0, not on UTC-1", () => {
    // Azores standard time (AZOT) is UTC-1. Azores summer time (AZOST) is
    // UTC+0. The European Union holds summer time until the last Sunday of
    // October, which is 2026-10-25. The call on 2026-10-04 is inside that
    // window, so Ponta Delgada reads UTC+0 and the offset is 0.
    assert.equal(escapeSegmentTimeOffsetMin("2026-10-04"), 0)
    assert.notEqual(escapeSegmentTimeOffsetMin("2026-10-04"), -60)
  })

  it("steps the last three sea nights before the Azores", () => {
    // Sydney NS leaves at -180 and Ponta Delgada arrives at 0. Three steps
    // fit four sea days. The steps land last, so the clock stays behind
    // local time and never runs ahead of the port the ship sails toward.
    assert.equal(escapeSegmentTimeOffsetMin("2026-09-30"), -180)
    assert.equal(escapeSegmentTimeOffsetMin("2026-10-01"), -120)
    assert.equal(escapeSegmentTimeOffsetMin("2026-10-02"), -60)
    assert.equal(escapeSegmentTimeOffsetMin("2026-10-03"), 0)
  })

  it("takes one step, not two, from the Azores to Madeira", () => {
    // One sea night, 10-05, carries the single hour from UTC+0 to UTC+1.
    const azores = escapeSegmentTimeOffsetMin("2026-10-04")
    const sea = escapeSegmentTimeOffsetMin("2026-10-05")
    const madeira = escapeSegmentTimeOffsetMin("2026-10-06")
    assert.equal(sea - azores, 60)
    assert.equal(madeira, sea)
  })

  it("names the same ports as the seed calendar", () => {
    for (const call of PORT_LOCAL_OFFSET_MIN) {
      const def = DAY_DEFS.find((d) => d.date === call.date)
      assert.ok(def, `no DAY_DEF for ${call.date}`)
      assert.equal(def.place_name, call.port)
    }
  })

  it("never moves the clock backward on an eastbound sailing", () => {
    const days = buildEscapeDayDrafts()
    for (let i = 1; i < days.length; i++) {
      assert.ok(
        days[i].segment_time_offset_min >= days[i - 1].segment_time_offset_min,
        `${days[i].date} moves the clock back`
      )
    }
  })

  it("advances 360 minutes in total, New York to Barcelona", () => {
    const days = buildEscapeDayDrafts()
    const first = days[0].segment_time_offset_min
    const last = days[days.length - 1].segment_time_offset_min
    assert.equal(first, -240)
    assert.equal(last, 120)
    assert.equal(last - first, 360)
  })

  it("keeps every sea day between the two ports it joins", () => {
    const days = buildEscapeDayDrafts()
    for (let i = 0; i < days.length; i++) {
      const day = days[i]
      if (CALL_DATES.includes(day.date)) continue
      const before = CALL_DATES.filter((d) => d < day.date).pop()
      const after = CALL_DATES.find((d) => d > day.date)
      assert.ok(
        day.segment_time_offset_min >= escapeSegmentTimeOffsetMin(before),
        `${day.date} sits behind the port it left`
      )
      assert.ok(
        day.segment_time_offset_min <= escapeSegmentTimeOffsetMin(after),
        `${day.date} runs ahead of the port it reaches`
      )
    }
  })

  it("holds one entry per sailing date, plus the one closing row", () => {
    // 17 sailing dates, then 2026-10-13. That last row is not a trip day.
    // It closes the last trip day, 2026-10-12. Nothing else may join it.
    const keys = Object.keys(ESCAPE_SEGMENT_TIME_OFFSET_MIN).sort()
    assert.equal(keys.length, 18)
    assert.equal(keys[0], "2026-09-26")
    assert.equal(keys[16], "2026-10-12")
    assert.equal(keys[17], "2026-10-13")
    const sailing = keys.filter((k) => k <= ESCAPE_END)
    assert.equal(sailing.length, 17)
  })

  it("resolves the morning after the last trip day", () => {
    // Gap C45. The table must reach one day past the sailing end. Barcelona
    // is UTC+2 in October and the ship has arrived, so the value is 120.
    const offset = escapeSegmentTimeOffsetMin("2026-10-13")
    assert.equal(typeof offset, "number")
    assert.equal(offset, 120)
  })

  it("closes the last trip day, 2026-10-12, with the offset of 2026-10-13", () => {
    // Design brief 15, gap C45, rule K38 Step B: the capture ladder closes
    // trip day D with offset(D+1). The last trip day is 2026-10-12, the
    // disembarkation day. Without the 2026-10-13 row this throws, and every
    // photograph taken on the last day of the trip resolves to no day.
    // Delete the 2026-10-13 row and this test fails.
    const closeDayWithNextOffset = (day) => {
      const next = new Date(day + "T00:00:00Z")
      next.setUTCDate(next.getUTCDate() + 1)
      return escapeSegmentTimeOffsetMin(next.toISOString().slice(0, 10))
    }
    assert.doesNotThrow(() => closeDayWithNextOffset(ESCAPE_END))
    assert.equal(ESCAPE_END, "2026-10-12")
    assert.equal(closeDayWithNextOffset("2026-10-12"), 120)
    assert.equal(
      closeDayWithNextOffset("2026-10-12"),
      escapeSegmentTimeOffsetMin("2026-10-12"),
      "the ship has arrived, so the closing offset holds Barcelona time"
    )
  })

  it("rejects a date outside the sailing", () => {
    assert.throws(
      () => escapeSegmentTimeOffsetMin("2026-12-25"),
      /ship time offset/
    )
  })
})

describe("Escape day seed bodies", () => {
  it("writes the offset into every seeded day row", () => {
    const bodies = escapeDayBodies({
      scopeId: "scopeA0000000000",
      createdBy: "kelby00000000000",
      tripId: "trip000000000000",
    })
    assert.equal(bodies.length, 17)
    for (const body of bodies) {
      assert.equal(body.scope, "scopeA0000000000")
      assert.equal(body.created_by, "kelby00000000000")
      assert.equal(body.trip, "trip000000000000")
      assert.equal(
        body.segment_time_offset_min,
        escapeSegmentTimeOffsetMin(body.date),
        `${body.date} seed row lost the offset`
      )
    }
  })

  it("never seeds a literal zero from Madeira onward", () => {
    // The Azores days are excluded on purpose. Azores summer time is UTC+0,
    // so 0 is the real offset there, not the "seed 0" placeholder. From
    // Madeira onward every port is UTC+1 or UTC+2, so a 0 is always wrong.
    const bodies = escapeDayBodies({
      scopeId: "scopeA0000000000",
      createdBy: "kelby00000000000",
      tripId: "trip000000000000",
    })
    const european = bodies.filter((b) => b.date >= "2026-10-06")
    assert.equal(european.length, 7)
    for (const body of european) {
      assert.notEqual(
        body.segment_time_offset_min,
        0,
        `${body.date} still seeds UTC`
      )
    }
  })

  it("keeps port name, country and currency from the calendar", () => {
    const bodies = escapeDayBodies({
      scopeId: "scopeA0000000000",
      createdBy: "kelby00000000000",
      tripId: "trip000000000000",
    })
    const gib = bodies.find((b) => b.date === "2026-10-07")
    assert.equal(gib.kind, "port")
    assert.equal(gib.place_name, "Gibraltar")
    assert.equal(gib.country, "UK territory")
    assert.equal(gib.currency, "GBP")
  })
})
