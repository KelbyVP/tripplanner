/**
 * golden hand-derived 2026-08-13, engine 2026.08.1
 *
 * Toy recommendPacking acceptance. Expectation written before the engine.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import {
  toyInput,
  TOY_INCLUDE_NAMES,
  TOY_LEAVE_OUT_COUNT,
  TOY_GAP_COUNT,
  TOY_ITEMS,
  TOY_OCCASIONS,
  TOY_DAYS,
} from "./toy_fixture.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const packing = require(join(root, "host/pb_hooks/packing/packing_lib.js"))

function planA(result) {
  assert.ok(result && Array.isArray(result.plans))
  assert.equal(result.plans.length, 1)
  return result.plans[0]
}

function includeNames(plan) {
  return (plan.lines || []).map((l) => l.name).sort()
}

describe("recommendPacking toy golden", () => {
  it("complete library matches the hand-derived include list", () => {
    const result = packing.recommendPacking(toyInput())
    const plan = planA(result)
    assert.equal(result.engine_version, "2026.08.1")
    assert.deepEqual(includeNames(plan), TOY_INCLUDE_NAMES)
    assert.equal((plan.leave_out || []).length, TOY_LEAVE_OUT_COUNT)
    assert.equal((plan.gaps || []).length, TOY_GAP_COUNT)
    const names = includeNames(plan)
    assert.ok(names.includes("Underwear pair 1"))
    assert.ok(names.includes("Sleep tee"))
    for (const line of plan.lines) {
      assert.ok(
        Array.isArray(line.covers_occasion_ids) &&
          line.covers_occasion_ids.length > 0,
        line.name + " missing covers"
      )
      assert.equal(
        line.covers_occasion_ids.includes("trip:all"),
        false,
        "no trip:all"
      )
    }
    assert.equal(plan.status, "draft")
    assert.equal(plan.user_edited, false)
    assert.equal(plan.prefs.color_base, "navy")
  })

  it("is deterministic across two runs", () => {
    const a = packing.recommendPacking(toyInput())
    const b = packing.recommendPacking(toyInput())
    assert.deepEqual(a, b)
  })
})

describe("recommendPacking empty inputs", () => {
  it("empty items: no throw, formality gaps, empty_library", () => {
    const plan = planA(packing.recommendPacking(toyInput({ items: [] })))
    assert.equal(plan.lines.length, 0)
    assert.equal(plan.leave_out.length, 0)
    assert.ok(plan.gaps.length >= 1)
    assert.ok(plan.stats.warnings.includes("empty_library"))
  })

  it("empty occasions: empty lines, leave_out library, empty_occasions", () => {
    const plan = planA(packing.recommendPacking(toyInput({ occasions: [] })))
    assert.equal(plan.lines.length, 0)
    assert.equal(plan.leave_out.length, TOY_ITEMS.length)
    assert.equal(plan.gaps.length, 0)
    assert.ok(plan.stats.warnings.includes("empty_occasions"))
    assert.equal(
      JSON.stringify(plan).includes("trip:all"),
      false,
      "no trip:all cover key"
    )
    assert.ok(
      plan.leave_out.every((x) => /No occasions to cover/i.test(x.reason))
    )
  })

  it("both empty (A8): empty lines, leave_out, gaps; both warnings", () => {
    const plan = planA(
      packing.recommendPacking(toyInput({ items: [], occasions: [] }))
    )
    assert.equal(plan.lines.length, 0)
    assert.equal(plan.leave_out.length, 0)
    assert.equal(plan.gaps.length, 0)
    assert.ok(plan.stats.warnings.includes("empty_library"))
    assert.ok(plan.stats.warnings.includes("empty_occasions"))
  })
})

describe("recommendPacking gappy and to_buy (A6)", () => {
  it("gappy library emits gaps >= 1", () => {
    const items = TOY_ITEMS.filter((i) => i.name === "Navy polo")
    const plan = planA(packing.recommendPacking(toyInput({ items })))
    assert.ok(plan.gaps.length >= 1)
  })

  it("to_buy item does not close a gap", () => {
    const gappy = TOY_ITEMS.filter((i) =>
      ["Navy polo", "Underwear pair 1"].includes(i.name)
    )
    const toBuy = {
      id: "i-buy-blazer",
      traveler: "toy-A",
      category: "jacket",
      name: "To-buy blazer",
      state: "to_buy",
      attributes: {
        color_family: "navy",
        formality: 3,
        layer: "outer",
        warmth: 3,
      },
    }
    const plan = planA(
      packing.recommendPacking(toyInput({ items: gappy.concat([toBuy]) }))
    )
    assert.ok(plan.gaps.some((g) => g.kind === "formality"))
    assert.equal(
      plan.lines.some((l) => l.item_id === "i-buy-blazer"),
      false
    )
  })
})

describe("recommendPacking stage edges", () => {
  it("Stage D re-scan: included blazer closes AC warmth without a second layer", () => {
    const plan = planA(packing.recommendPacking(toyInput()))
    const warmthLayers = plan.lines.filter((l) =>
      ["Navy blazer", "Merino sweater", "AC cardigan"].includes(l.name)
    )
    assert.ok(warmthLayers.some((l) => l.name === "Navy blazer"))
    assert.equal(
      plan.lines.filter((l) => l.category === "layer").length,
      0
    )
  })

  it("laundry true lowers spare bottoms target vs no laundry", () => {
    const no = planA(packing.recommendPacking(toyInput({ prefs: { laundry: false } })))
    const yes = planA(packing.recommendPacking(toyInput({ prefs: { laundry: true } })))
    assert.ok(no.stats.spare_bottoms_target > yes.stats.spare_bottoms_target)
    assert.equal(no.stats.spare_bottoms_target, 3)
    assert.equal(yes.stats.spare_bottoms_target, 2)
  })

  it("Stage B tie (A5) picks the alphabetically first color_family", () => {
    const items = [
      {
        id: "tie-navy",
        traveler: "toy-A",
        category: "shirt",
        name: "Navy tee",
        state: "owned",
        attributes: { color_family: "navy", formality: 1, layer: "base", warmth: 1 },
      },
      {
        id: "tie-grey",
        traveler: "toy-A",
        category: "bottom",
        name: "Grey pants",
        state: "owned",
        attributes: { color_family: "grey", formality: 1, layer: "bottom", warmth: 1 },
      },
    ]
    const a = planA(packing.recommendPacking(toyInput({ items, prefs: {} })))
    const b = planA(packing.recommendPacking(toyInput({ items, prefs: {} })))
    assert.equal(a.prefs.color_base, "grey")
    assert.deepEqual(a, b)
  })

  it("Stage B uses navy when no candidate has color_family", () => {
    const items = [
      {
        id: "plain",
        traveler: "toy-A",
        category: "shirt",
        name: "Plain shirt",
        state: "owned",
        attributes: { formality: 1, layer: "base", warmth: 1 },
      },
    ]
    const plan = planA(
      packing.recommendPacking(toyInput({ items, prefs: {} }))
    )
    assert.equal(plan.prefs.color_base, "navy")
  })

  it("band.port_tags water demands foot_water; precip false skips shell on that day", () => {
    const plan = planA(packing.recommendPacking(toyInput()))
    assert.ok(plan.lines.some((l) => l.name === "Water shoes"))
    const beachKey = packing.occasionNaturalKey(
      TOY_OCCASIONS.find((o) => o.label === "Beach time"),
      TOY_DAYS.find((d) => d.id === "d3")
    )
    const shell = plan.lines.find((l) => l.name === "Rain shell")
    assert.ok(shell)
    assert.equal(shell.covers_occasion_ids.includes(beachKey), false)
  })
})

describe("validatePlanDraft and private leak", () => {
  it("empty covers is not ok", () => {
    const r = packing.validatePlanDraft({
      lines: [
        {
          name: "Orphan",
          decision: "include",
          covers_occasion_ids: [],
        },
      ],
    })
    assert.equal(r.ok, false)
  })

  it("assertNoPrivateLeak throws on neckline keys", () => {
    assert.throws(
      () =>
        packing.assertNoPrivateLeak({
          notes: "",
          lines: [{ name: "Top", neckline: "low" }],
        }),
      /neckline/i
    )
  })

  it("mapOccasionKeysToIds replaces keys and fails closed on unknown", () => {
    const result = packing.recommendPacking(toyInput())
    const plan = planA(result)
    const keys = new Set()
    for (const line of plan.lines) {
      for (const k of line.covers_occasion_ids) keys.add(k)
    }
    const map = {}
    let n = 0
    for (const k of keys) {
      n++
      map[k] = "pbOcc" + n
    }
    const mapped = packing.mapOccasionKeysToIds(plan, map)
    assert.ok(mapped.lines[0].covers_occasion_ids.every((id) => /^pbOcc/.test(id)))
    assert.throws(
      () => packing.mapOccasionKeysToIds(plan, {}),
      /unknown occasion/
    )
  })

  it("mapOccasionKeysToIds leaves ids that already match map values", () => {
    const plan = {
      lines: [{ covers_occasion_ids: ["pbOcc1"] }],
      gaps: [{ closes_occasion_ids: ["pbOcc1"] }],
    }
    const out = packing.mapOccasionKeysToIds(plan, {
      "2026-09-01|dinner|18:30|Dinner onboard": "pbOcc1",
    })
    assert.deepEqual(out.lines[0].covers_occasion_ids, ["pbOcc1"])
  })
})
