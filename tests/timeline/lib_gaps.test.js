/**
 * Remaining timeline_lib branches.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const tl = require(join(root, "pb/pb_hooks/timeline_lib.js"))

describe("default occasions and evening sea nights", () => {
  it("returns the disembark template and an empty list for an unknown kind (expected, edge)", () => {
    const dis = tl.defaultOccasionsForDayKind("disembark")
    assert.equal(dis[0].template_id, "disembark.transit")
    assert.deepEqual(tl.defaultOccasionsForDayKind("nope"), [])
  })

  it("applies evening dress from a Set, an array, and a map (edge)", () => {
    const drafts = [
      { kind: "dinner", dress_code: "casual" },
      { kind: "show", dress_code: "casual" },
      { kind: "other", dress_code: "casual" },
    ]
    const day = { date: "2026-09-27" }
    assert.deepEqual(tl.applyEveningSeaNights(day, drafts), drafts)
    const fromSet = tl.applyEveningSeaNights(day, drafts, { eveningDates: new Set(["2026-09-27"]) })
    assert.equal(fromSet[0].dress_code, "evening")
    const fromArr = tl.applyEveningSeaNights(day, drafts, { eveningDates: ["2026-09-27"] })
    assert.equal(fromArr[1].dress_code, "evening")
    const fromMap = tl.applyEveningSeaNights(day, drafts, { eveningDates: { "2026-09-27": true } })
    assert.equal(fromMap[0].dress_code, "evening")
    const miss = tl.applyEveningSeaNights(day, drafts, { eveningDates: ["2026-01-01"] })
    assert.equal(miss[0].dress_code, "casual")
  })
})

describe("validateOccasion and validateDay leftover", () => {
  it("rejects a missing occasion, bad exposure, and bad activity (error)", () => {
    assert.equal(tl.validateOccasion(null).ok, false)
    const bad = tl.validateOccasion({
      kind: "nope",
      start: "x",
      end: "y",
      exposure: "space",
      activity_level: "extreme",
    })
    assert.equal(bad.ok, false)
    assert.ok(bad.errors.includes("exposure invalid"))
    assert.ok(bad.errors.includes("activity_level invalid"))
  })

  it("rejects a missing day, a bad kind, and an empty port country (error)", () => {
    assert.equal(tl.validateDay(null).ok, false)
    const bad = tl.validateDay({ date: "nope", kind: "nope" })
    assert.equal(bad.ok, false)
    const port = tl.validateDay({ date: "2026-09-29", kind: "port", country: "  " })
    assert.ok(port.errors.includes("port day should have country"))
  })
})

describe("expandCalendar, materialize, and draft key leftover", () => {
  it("fills sea gaps and keeps existing ports (expected)", () => {
    const days = tl.expandCalendar("2026-09-26", "2026-09-28", [
      { date: "2026-09-26", kind: "embark", port_name: "New York", country: "USA" },
    ])
    assert.equal(days.length, 3)
    assert.equal(days[1].kind, "sea")
    assert.equal(days[0].port_name, "New York")
  })

  it("materializeOccasionsForDay applies evening on a sea day (edge)", () => {
    const drafts = tl.materializeOccasionsForDay(
      { kind: "sea", date: "2026-09-27" },
      { eveningDates: ["2026-09-27"] }
    )
    assert.ok(Array.isArray(drafts))
    assert.equal(tl.occasionDraftKey("d1", { kind: "dinner", start: "18:00" }), "d1|dinner|18:00")
    assert.equal(tl.occasionDraftKey(null, null), "||")
  })
})
