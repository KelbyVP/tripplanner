/**
 * Pure timeline tests — Brief 05 PR1.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import { DAY_DEFS } from "../../../kit/data/trips/reference-trip-data.js"
import { repoRoot } from "../support/repo-root.js"
import {
  buildEscapeDayDrafts,
  buildEscapeOccasionDrafts,
  ESCAPE_ACTIVITY_SPECS,
  ESCAPE_EVENING_SEA_DATES,
} from "../../tools/escape-timeline-drafts.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const timeline = require(join(root, "host/pb_hooks/shared/timeline_lib.js"))
const cash = require(join(root, "host/pb_hooks/cash/cash_planner_lib.js"))

const START = "2026-09-26"
const END = "2026-10-12"

describe("expandCalendar", () => {
  it("fills Escape to 17 days without inventing ports", () => {
    const expanded = timeline.expandCalendar(START, END, DAY_DEFS, "cruise")
    assert.equal(expanded.length, 17)
    assert.equal(expanded[0].date, START)
    assert.equal(expanded[16].date, END)
    const pd = expanded.find((d) => d.date === "2026-10-04")
    assert.ok(pd)
    assert.equal(pd.kind, "port")
    assert.equal(pd.country, "Portugal")
    assert.equal(pd.place_name, "Ponta Delgada")
    const sea = expanded.find((d) => d.date === "2026-09-27")
    assert.ok(sea)
    assert.equal(sea.kind, "sea")
  })

  it("cashDaysByCountry bit-identical to sparse DAY_DEFS (Brief 04 K18)", () => {
    const expanded = timeline.expandCalendar(START, END, DAY_DEFS, "cruise")
    const sparse = cash.cashDaysByCountry(DAY_DEFS)
    const dense = cash.cashDaysByCountry(expanded)
    assert.equal(dense.Canada, sparse.Canada)
    assert.equal(dense.Portugal, sparse.Portugal)
    assert.equal(dense["UK territory"], sparse["UK territory"])
    assert.equal(dense.Spain, sparse.Spain)
    assert.equal(sparse.Canada, 2)
    assert.equal(sparse.Portugal, 2)
    assert.equal(sparse["UK territory"], 1)
    assert.equal(sparse.Spain, 5)
  })
})

describe("parseShipTime", () => {
  it("accepts zero-padded HH:MM only", () => {
    assert.equal(timeline.parseShipTime("09:00"), 9 * 60)
    assert.equal(timeline.parseShipTime("00:00"), 0)
    assert.equal(timeline.parseShipTime("23:59"), 23 * 60 + 59)
    assert.equal(timeline.parseShipTime("9:00"), null)
    assert.equal(timeline.parseShipTime("9:0"), null)
    assert.equal(timeline.parseShipTime("24:00"), null)
    assert.equal(timeline.parseShipTime(""), null)
  })
})

describe("templates", () => {
  it("port template times are zero-padded and valid with template_id", () => {
    const drafts = timeline.defaultOccasionsForDayKind("port")
    assert.ok(drafts.length >= 5)
    for (const d of drafts) {
      assert.ok(d.template_id, "stable template_id required")
      assert.ok(timeline.parseShipTime(d.start) != null, d.start)
      assert.ok(timeline.parseShipTime(d.end) != null, d.end)
      assert.equal(timeline.validateOccasion(d).ok, true)
    }
  })

  it("disembark is transit only", () => {
    const d = timeline.defaultOccasionsForDayKind("disembark")
    assert.equal(d.length, 1)
    assert.equal(d[0].kind, "transit")
    assert.equal(d[0].template_id, "disembark.transit")
  })

  it("evening sea nights come from opts, not pure hardcode", () => {
    const plain = timeline.materializeOccasionsForDay(
      { date: "2026-10-01", kind: "sea" },
      {}
    )
    assert.equal(
      plain.find((x) => x.kind === "dinner").dress_code,
      "smart casual"
    )
    const evening = timeline.materializeOccasionsForDay(
      { date: "2026-10-01", kind: "sea" },
      { eveningDates: new Set(ESCAPE_EVENING_SEA_DATES) }
    )
    assert.equal(
      evening.find((x) => x.kind === "dinner").dress_code,
      "evening"
    )
  })
})

describe("shared Escape drafts", () => {
  it("day drafts are 17 and occasion drafts use template_id", () => {
    const days = buildEscapeDayDrafts()
    assert.equal(days.length, 17)
    const occs = buildEscapeOccasionDrafts(days)
    assert.ok(occs.length >= 40)
    assert.ok(occs.every((o) => o.template_id && o.date))
    assert.ok(ESCAPE_ACTIVITY_SPECS.every((s) => s.template_id && s.date))
  })
})

describe("sortOccasions", () => {
  it("orders by start minutes; empty last", () => {
    const sorted = timeline.sortOccasions([
      { id: "b", start: "18:30", label: "dinner" },
      { id: "a", start: "09:00", label: "ex" },
      { id: "c", start: "", label: "no time" },
    ])
    assert.equal(sorted[0].id, "a")
    assert.equal(sorted[1].id, "b")
    assert.equal(sorted[2].id, "c")
  })

  it("allows overlapping excursion and lunch", () => {
    const drafts = timeline.defaultOccasionsForDayKind("port")
    const ex = drafts.find((d) => d.kind === "excursion")
    const lunch = drafts.find((d) => d.kind === "lunch")
    assert.ok(ex && lunch)
    const sm = timeline.parseShipTime(ex.start)
    const em = timeline.parseShipTime(ex.end)
    const ls = timeline.parseShipTime(lunch.start)
    assert.ok(ls > sm && ls < em)
    assert.equal(timeline.validateOccasion(ex).ok, true)
    assert.equal(timeline.validateOccasion(lunch).ok, true)
  })
})

describe("validateOccasion", () => {
  it("rejects unpadded start", () => {
    const r = timeline.validateOccasion({
      kind: "dinner",
      start: "9:00",
      end: "21:00",
    })
    assert.equal(r.ok, false)
  })

  it("rejects start >= end", () => {
    const r = timeline.validateOccasion({
      kind: "dinner",
      start: "21:00",
      end: "18:00",
    })
    assert.equal(r.ok, false)
  })
})

describe("activitiesForCash", () => {
  it("resolves country via cash normalize (Gibraltar → UK territory)", () => {
    const days = [
      {
        id: "d1",
        date: "2026-10-07",
        kind: "port",
        country: "UK territory",
      },
    ]
    const occasions = [{ id: "o1", day: "d1", kind: "transit" }]
    const activities = [
      {
        id: "a1",
        occasion: "o1",
        name: "Taxi buffer",
        cash_required: true,
        cost: 20,
      },
    ]
    const rows = timeline.activitiesForCash(activities, occasions, days)
    assert.equal(rows.length, 1)
    assert.equal(rows[0].country, "UK territory")
    assert.equal(rows[0].name, "Taxi buffer")
  })

  it("does not invent second country helper (cash normalize used)", () => {
    assert.equal(cash.normalizeCashCountry("Gibraltar"), "UK territory")
    assert.equal(
      timeline.resolveActivityCountry(
        { occasion: "o1" },
        { o1: { day: "d1" } },
        { d1: { country: "Gibraltar" } }
      ),
      "UK territory"
    )
  })
})

describe("buildTripTimeline", () => {
  it("nests activities under occasions", () => {
    const days = [{ id: "d1", date: "2026-10-04", kind: "port" }]
    const occasions = [
      { id: "o1", day: "d1", kind: "excursion", start: "09:00", label: "A" },
      { id: "o2", day: "d1", kind: "dinner", start: "18:30", label: "B" },
    ]
    const activities = [
      { id: "a1", occasion: "o1", name: "walk" },
      { id: "a2", occasion: "o2", name: "eat" },
    ]
    const tl = timeline.buildTripTimeline(days, occasions, activities)
    assert.equal(tl.length, 1)
    assert.equal(tl[0].occasions.length, 2)
    assert.equal(tl[0].occasions[0].activities[0].name, "walk")
  })
})

describe("validateDay", () => {
  it("rejects a port day whose country field is absent", () => {
    const r = timeline.validateDay({
      date: "2026-10-04",
      kind: "port",
    })
    assert.equal(r.ok, false)
    assert.ok(r.errors.includes("day should have country"))
  })

  it("rejects a port day whose country is null", () => {
    const r = timeline.validateDay({
      date: "2026-10-04",
      kind: "port",
      country: null,
    })
    assert.equal(r.ok, false)
    assert.ok(r.errors.includes("day should have country"))
  })

  it("rejects embark and disembark days whose country is empty", () => {
    const embark = timeline.validateDay({
      date: "2026-09-26",
      kind: "embark",
      country: "",
    })
    const disembark = timeline.validateDay({
      date: "2026-10-12",
      kind: "disembark",
      country: "",
    })
    assert.equal(embark.ok, false)
    assert.equal(disembark.ok, false)
    assert.ok(embark.errors.includes("day should have country"))
    assert.ok(disembark.errors.includes("day should have country"))
  })
})

describe("assertParentScope is gone (S35)", () => {
  it("leaves the child-parent scope rule with one home (expected)", () => {
    // It was a pure copy of after_write_lib.assertChildParentScopeEqual, which
    // IS wired - AFTER_WRITE.occasions and AFTER_WRITE.activities both run it.
    // Nothing called this one, so it read as a second enforcement point that
    // did not exist. TDD step 2b, gap S35: call it or delete it.
    assert.equal(timeline.assertParentScope, undefined)
  })
})
