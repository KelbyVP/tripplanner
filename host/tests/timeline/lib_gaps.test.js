/**
 * Timeline validator and calendar branches the Escape-day suite skips.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const timeline = require(join(root, "host/pb_hooks/shared/timeline_lib.js"))

describe("timeline validators", () => {
  it("validateOccasion rejects a missing body and invalid fields (error)", () => {
    assert.equal(timeline.validateOccasion(null).ok, false)
    assert.ok(timeline.validateOccasion({ kind: "nope" }).errors.includes("kind invalid"))
    const badTime = timeline.validateOccasion({
      kind: "dinner",
      start: "9:00",
      end: "25:00",
      exposure: "wet",
      activity_level: "extreme",
    })
    assert.equal(badTime.ok, false)
    assert.ok(badTime.errors.some((e) => /start must be zero-padded/.test(e)))
    assert.ok(badTime.errors.some((e) => /end must be zero-padded/.test(e)))
    assert.ok(badTime.errors.includes("exposure invalid"))
    assert.ok(badTime.errors.includes("activity_level invalid"))
    const order = timeline.validateOccasion({
      kind: "dinner",
      start: "19:00",
      end: "18:00",
    })
    assert.ok(order.errors.includes("start must be before end"))
    assert.equal(
      timeline.validateOccasion({ kind: "dinner", start: "18:00", end: "19:00" }).ok,
      true
    )
    for (const kind of timeline.OCCASION_KINDS) {
      timeline.validateOccasion({ kind, start: "08:00", end: "09:00", exposure: "indoor", activity_level: "low" })
      timeline.validateOccasion({ kind, exposure: "outdoor", activity_level: "high" })
    }
    for (const kind of timeline.DAY_KINDS) {
      timeline.validateDay({ date: "2026-09-29", kind, country: "Canada" })
      timeline.validateDay({ date: "2026-09-29", kind, country: "  " })
    }
  })

  it("validateDay rejects a missing date, kind, or port country (error)", () => {
    assert.equal(timeline.validateDay(null).ok, false)
    assert.ok(timeline.validateDay({}).errors.some((e) => /date required/.test(e)))
    assert.ok(timeline.validateDay({ date: "2026-09-29" }).errors.includes("kind invalid"))
    assert.ok(
      timeline
        .validateDay({ date: "2026-09-29", kind: "port", country: "" })
        .errors.includes("day should have country")
    )
    assert.ok(
      timeline.validateDay({ date: "2026-09-29", kind: "embark" }).errors.includes(
        "day should have country"
      )
    )
    assert.equal(
      timeline.validateDay({ date: "2026-09-29", kind: "port", country: "Canada" }).ok,
      true
    )
  })
})

describe("timeline drafts and sort", () => {
  it("only kinds no column allows return no templates (boundary)", () => {
    // `drive` used to answer [] here, and the assertion pinned that as
    // behaviour. It is a legal `days.kind`, so the empty answer was gap S19,
    // not a boundary: TDD step 2b.2 gives every legal kind templates and
    // sync-timeline.mjs refuses a pack that leaves one out.
    assert.ok(timeline.defaultOccasionsForDayKind("drive").length > 0)
    assert.ok(timeline.defaultOccasionsForDayKind("rest").length > 0)
    assert.deepEqual(timeline.defaultOccasionsForDayKind("nope"), [])
    assert.ok(timeline.defaultOccasionsForDayKind("port").length > 0)
    assert.ok(timeline.defaultOccasionsForDayKind("embark").length > 0)
    assert.ok(timeline.defaultOccasionsForDayKind("disembark").length > 0)
    assert.ok(timeline.defaultOccasionsForDayKind("sea").length > 0)
    assert.ok(timeline.materializeOccasionsForDay({ kind: "port", date: "2026-09-29" }).length > 0)
  })

  it("applyEveningSeaNights accepts a Set, array, or map (expected)", () => {
    const drafts = [
      { kind: "dinner", dress_code: "casual" },
      { kind: "show", dress_code: "casual" },
      { kind: "other", dress_code: "casual" },
    ]
    const day = { date: "2026-09-27", kind: "sea" }
    assert.equal(timeline.applyEveningSeaNights(day, drafts).length, 3)
    const fromSet = timeline.applyEveningSeaNights(day, drafts, {
      eveningDates: new Set(["2026-09-27"]),
    })
    assert.equal(fromSet[0].dress_code, "evening")
    const fromArr = timeline.applyEveningSeaNights(day, drafts, {
      eveningDates: ["2026-09-27"],
    })
    assert.equal(fromArr[1].dress_code, "evening")
    const fromMap = timeline.applyEveningSeaNights(day, drafts, {
      eveningDates: { "2026-09-27": true },
    })
    assert.equal(fromMap[0].dress_code, "evening")
    const miss = timeline.applyEveningSeaNights(day, drafts, {
      eveningDates: ["2026-01-01"],
    })
    assert.equal(miss[0].dress_code, "casual")
  })

  it("sortOccasions orders missing times last and breaks ties by label then id (edge)", () => {
    const sorted = timeline.sortOccasions([
      { id: "b", start: "09:00", label: "B" },
      { id: "a", start: "09:00", label: "A" },
      { id: "z", start: null, label: "Z" },
      { id: "y", start: null, label: "Y" },
      { id: "y2", start: null, label: "Y" },
      { id: "c", start: "08:00", label: "C" },
    ])
    assert.equal(sorted[0].id, "c")
    assert.equal(sorted[1].id, "a")
    assert.equal(sorted[2].id, "b")
    assert.equal(sorted[3].label, "Y")
    assert.equal(timeline.sortOccasions(null).length, 0)
  })

  it("buildTripTimeline and activitiesForCash skip empty inputs (boundary)", () => {
    assert.deepEqual(timeline.buildTripTimeline(null, [], []), [])
    const ordered = timeline.buildTripTimeline(
      [
        { date: "2026-09-28", kind: "port" },
        { date: "2026-09-26", kind: "embark" },
      ],
      [],
      []
    )
    assert.equal(ordered[0].day.date, "2026-09-26")
    assert.equal(timeline.resolveActivityCountry(null, {}, {}), "")
    assert.equal(
      timeline.resolveActivityCountry({ occasion_id: "missing" }, {}, {}),
      ""
    )
    assert.deepEqual(timeline.activitiesForCash(null, null, null), [])
    const acts = timeline.activitiesForCash(
      [
        { id: "a1", cash_required: true, occasion_id: "o1", name: "taxi", cost: 10 },
        { id: "a2", cash_required: false },
      ],
      [{ id: "o1", day_id: "d1" }],
      [{ id: "d1", country: "Canada" }]
    )
    assert.equal(acts.length, 1)
    assert.equal(acts[0].country, "Canada")
  })

  it("expandCalendar fills a gap as sea and occasionDraftKey uses kind+start (expected)", () => {
    const filled = timeline.expandCalendar("2026-09-26", "2026-09-28", [
      { date: "2026-09-26", kind: "embark", country: "USA" },
    ], "cruise")
    assert.equal(filled.length, 3)
    assert.equal(filled[1].kind, "sea")
    assert.equal(filled[1].country, "")
    assert.equal(timeline.occasionDraftKey("d1", { kind: "dinner", start: "18:00" }), "d1|dinner|18:00")
    assert.equal(timeline.occasionDraftKey("", null), "||")
    assert.equal(timeline.parseShipTime("24:00"), null)
    assert.equal(timeline.parseShipTime("12:60"), null)
    assert.equal(timeline.parseShipTime(" 12:00 "), 12 * 60)
    assert.equal(timeline.parseShipTime(""), null)
    assert.deepEqual(timeline.daysBetweenInclusive("2026-10-01", "2026-09-01"), [])
    assert.deepEqual(timeline.daysBetweenInclusive("", "2026-09-01"), [])
    assert.deepEqual(timeline.daysBetweenInclusive("2026-09-26", "2026-09-26"), ["2026-09-26"])
    for (const kind of timeline.DAY_KINDS.concat(["", null])) {
      timeline.defaultOccasionsForDayKind(kind)
      timeline.materializeOccasionsForDay({ kind, date: "2026-09-27" }, { eveningDates: null })
    }
    timeline.sortOccasions([{ start: "08:00", label: "A", id: "1" }, { start: "08:00", label: "A", id: "2" }])
    timeline.occasionsForDay({ id: "d1" }, [{ day: "d1" }, { day_id: "d1" }, { day: "x" }])
    timeline.buildDayTimeline({ id: "d1", date: "2026-09-29" }, [{ day: "d1", id: "o1", start: "09:00" }], [{ occasion: "o1", cash_required: true }])
    timeline.resolveActivityCountry({ occasion: "o1" }, { o1: { day: "d1" } }, { d1: { country: "Canada" } })
    timeline.activitiesForCash([{ cash_required: true, occasion: "o1", id: { id: "a" } }], [{ id: "o1", day: "d1" }], [{ id: "d1", country: "USA" }])
    const sea = timeline.materializeOccasionsForDay(
      { kind: "sea", date: "2026-09-27" },
      { eveningDates: ["2026-09-27"] }
    )
    assert.ok(sea.some((d) => d.kind === "dinner" && d.dress_code === "evening"))
    assert.equal(timeline.parseShipTime(null), null)
    assert.equal(timeline.parseShipTime("00:00"), 0)
    assert.equal(timeline.parseShipTime("23:59"), 23 * 60 + 59)
    assert.equal(timeline.parseShipTime("23:59:00"), null)
    timeline.sortOccasions([{ start: "09:00" }, { start: null, label: "Z" }, null])
    timeline.sortOccasions([{ start: "09:00", label: "A" }, { start: "09:00", label: "B" }])
    assert.equal(timeline.validateDay({ date: "2026-09-29", kind: "sea" }).ok, true)
    assert.equal(timeline.validateDay({ date: "2026-09-29", kind: "drive" }).ok, true)
    // A rest day sits at a place, so it needs a country and a blank one is not
    // one. It read `ok` while the check named the three cruise kinds (C43).
    assert.equal(timeline.validateDay({ date: "2026-09-29", kind: "rest", country: "  " }).ok, false)
    assert.equal(timeline.validateDay({ date: "2026-09-29", kind: "rest", country: "USA" }).ok, true)
    assert.equal(timeline.validateOccasion({ kind: "dinner", start: "18:00" }).ok, true)
    assert.equal(timeline.validateOccasion({ kind: "dinner", end: "19:00", exposure: "", activity_level: "" }).ok, true)
    assert.deepEqual(timeline.expandCalendar("2026-10-11", "2026-10-12", null, "cruise").map((d) => d.date), [
      "2026-10-11",
      "2026-10-12",
    ])
    timeline.applyEveningSeaNights({ date: "2026-09-27", kind: "sea" }, [{ kind: "pool" }])
    timeline.materializeOccasionsForDay({ kind: "sea", date: "2026-09-27" })
    timeline.buildDayTimeline({ date: "2026-09-29" }, [], null)
    timeline.occasionsForDay("", [{ day: "" }])
    timeline.resolveActivityCountry({ occasion_id: "o1" }, { o1: { day_id: "d1" } }, {})
    timeline.activitiesForCash([{ cash_required: true, label: "taxi", occasion_id: "o1" }], [{ id: "o1", day_id: "d1" }], [{ id: "d1", country: "" }])
    timeline.buildTripTimeline([{ date: "2026-09-29" }, { date: "" }], null, null)
  })
})
