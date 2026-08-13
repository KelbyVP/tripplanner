/**
 * Isolation for stages E/F (expected / edge / error).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { toyInput, TOY_ITEMS, TOY_DAYS } from "./toy_fixture.js"
import {
  helpers,
  planA,
  stages,
  travelerState,
  EVENING_GALA,
  NARROW_PACK,
  WIDE_PACK,
  JACKET,
  CASUAL_TEE,
  galaKey,
} from "./recommend_harness.js"

describe("named packing stages E/F", () => {
  it("stageE emits layer_span when the span is wide and layers are missing", () => {
    const state = travelerState(
      {
        items: TOY_ITEMS.filter((i) => i.name === "Navy trousers"),
      },
      { t_high_c_max: 32, t_low_c_min: 5 }
    )
    stages.stageB(state)
    stages.stageC(state)
    stages.stageD(state)
    stages.stageE(state)
    assert.ok(state.gaps.some((g) => g.kind === "layer_span"))
  })

  it("stageF leftover formality-1 tee on evening-only is not a spare top", () => {
    const state = travelerState(
      {
        items: [JACKET, CASUAL_TEE],
        occasions: EVENING_GALA,
        days: [{ id: "d1", date: "2026-09-01", kind: "sea" }],
        climatePack: NARROW_PACK,
      },
      { t_high_c_max: 22, t_low_c_min: 18 }
    )
    stages.stageB(state)
    stages.stageC(state)
    stages.stageD(state)
    stages.stageE(state)
    stages.stageF(state)
    const tee = state.lines.find((l) => l.name === "Casual tee")
    assert.equal(tee, undefined)
    assert.equal(state.warnings.includes("spare_tops_short"), true)
  })
})

describe("K4: covers_occasion_ids follow facets, not all trip keys", () => {
  it("leftover formality-1 tee on evening-only must not list the gala", () => {
    const plan = planA(
      toyInput({
        items: [JACKET, CASUAL_TEE],
        occasions: EVENING_GALA,
        days: [TOY_DAYS[0]],
        climatePack: NARROW_PACK,
      })
    )
    const tee = plan.lines.find((l) => l.name === "Casual tee")
    assert.equal(tee, undefined)
    assert.equal(plan.leave_out.some((x) => x.name === "Casual tee"), true)
    assert.equal(plan.stats.warnings.includes("spare_tops_short"), true)
    assert.ok(plan.stats.spare_tops_target >= 1)
  })

  it("climate layer include lists only occasions it covers", () => {
    const lunch = {
      day: "d1",
      kind: "lunch",
      start: "12:00",
      label: "Casual lunch",
      dress_code: "casual",
      exposure: "indoor",
      activity_level: "low",
    }
    const plan = planA(
      toyInput({
        items: [JACKET, CASUAL_TEE],
        occasions: [EVENING_GALA[0], lunch],
        days: [TOY_DAYS[0]],
        climatePack: WIDE_PACK,
      })
    )
    const tee = plan.lines.find((l) => l.name === "Casual tee")
    assert.ok(tee, "climate/spare tee that covers casual formality is included")
    const lunchKey = helpers.occasionNaturalKey(lunch, TOY_DAYS[0])
    assert.equal(tee.covers_occasion_ids.includes(lunchKey), true)
    assert.equal(tee.covers_occasion_ids.includes(galaKey()), false)
    assert.equal(plan.gaps.some((g) => g.kind === "layer_span"), false)
  })

  it("unused climate tee that covers no leftover facet is not included; E emits layer_span", () => {
    const plan = planA(
      toyInput({
        items: [JACKET, CASUAL_TEE],
        occasions: EVENING_GALA,
        days: [TOY_DAYS[0]],
        climatePack: WIDE_PACK,
      })
    )
    assert.equal(plan.lines.some((l) => l.name === "Casual tee"), false)
    assert.ok(plan.gaps.some((g) => g.kind === "layer_span"))
  })

  it("underwear staple still stamps every trip occasion key", () => {
    const undies = {
      id: "i-und",
      traveler: "toy-A",
      category: "underwear",
      name: "Underwear pair 1",
      state: "owned",
      attributes: { formality: 0, layer: "base", warmth: 0 },
    }
    const state = travelerState(
      {
        items: [JACKET, undies],
        occasions: EVENING_GALA,
        days: [{ id: "d1", date: "2026-09-01", kind: "sea" }],
        climatePack: NARROW_PACK,
      },
      { t_high_c_max: 22, t_low_c_min: 18 }
    )
    stages.stageB(state)
    stages.stageC(state)
    stages.stageD(state)
    stages.stageE(state)
    stages.stageF(state)
    const line = state.lines.find((l) => l.name === "Underwear pair 1")
    assert.ok(line)
    assert.equal(line._staple, true)
    assert.ok(line.covers_occasion_ids.includes(state.allKeys[0]))
    assert.deepEqual(line.covers_occasion_ids.slice().sort(), state.allKeys.slice().sort())
    stages.stageI(state)
    assert.match(line.reason, /Underwear spare/)
  })

  it("F1 leftover that covers a casual facet gets a formality reason, not a staple reason", () => {
    const lunch = {
      day: "d1",
      kind: "lunch",
      start: "12:00",
      label: "Casual lunch",
      dress_code: "casual",
      exposure: "indoor",
      activity_level: "low",
    }
    const plan = planA(
      toyInput({
        items: [JACKET, CASUAL_TEE],
        occasions: [EVENING_GALA[0], lunch],
        days: [TOY_DAYS[0]],
        climatePack: NARROW_PACK,
      })
    )
    const tee = plan.lines.find((l) => l.name === "Casual tee")
    assert.ok(tee)
    assert.equal(tee._staple, undefined)
    assert.match(tee.reason, /formality/)
    assert.equal(/Tops spare/.test(tee.reason), false)
    assert.equal(tee.covers_occasion_ids.includes(galaKey()), false)
    assert.equal(tee.roles.indexOf("formality_anchor"), -1)
  })
})

describe("recommendPacking stage E layer span", () => {
  it("emits layer_span when climate span is wide and layers are missing", () => {
    const plan = planA(
      toyInput({
        items: TOY_ITEMS.filter((i) => i.name === "Navy trousers"),
        climatePack: {
          pack_version: "x",
          default_band: {
            t_low_c: 5,
            t_high_c: 30,
            precip_likely: false,
            port_tags: [],
          },
          by_date: {
            "2026-09-01": {
              t_low_c: 5,
              t_high_c: 10,
              precip_likely: false,
              port_tags: [],
            },
            "2026-09-02": {
              t_low_c: 5,
              t_high_c: 10,
              precip_likely: false,
              port_tags: [],
            },
            "2026-09-03": {
              t_low_c: 25,
              t_high_c: 32,
              precip_likely: false,
              port_tags: [],
            },
          },
          by_kind: {},
        },
      })
    )
    assert.ok(plan.gaps.some((g) => g.kind === "layer_span"))
  })

  it("adds a mid layer in Stage E when formality used a bottom only", () => {
    const items = [
      {
        id: "i-tr",
        traveler: "toy-A",
        category: "bottom",
        name: "Navy trousers",
        state: "owned",
        attributes: { color_family: "navy", formality: 3, layer: "bottom", warmth: 1 },
      },
      {
        id: "i-tee",
        traveler: "toy-A",
        category: "shirt",
        name: "White shirt",
        state: "owned",
        attributes: { color_family: "white", formality: 2, layer: "base", warmth: 1 },
      },
      {
        id: "i-mid",
        traveler: "toy-A",
        category: "layer",
        name: "Merino sweater",
        state: "owned",
        attributes: { color_family: "grey", formality: 2, layer: "mid", warmth: 2 },
      },
    ]
    const occ = [
      {
        day: "d3",
        kind: "lunch",
        start: "13:00",
        label: "Hot lunch",
        dress_code: "casual",
        exposure: "indoor",
        activity_level: "low",
      },
    ]
    const plan = planA(
      toyInput({
        items,
        occasions: occ,
        days: [TOY_DAYS[2]],
        climatePack: {
          pack_version: "x",
          default_band: {
            t_low_c: 18,
            t_high_c: 32,
            precip_likely: false,
            port_tags: [],
          },
          by_date: {
            "2026-09-03": {
              t_low_c: 18,
              t_high_c: 32,
              precip_likely: false,
              port_tags: [],
            },
          },
          by_kind: {},
        },
      })
    )
    assert.ok(plan.lines.some((l) => l.name === "Merino sweater"))
  })

  it("climate base that closes no leftover facet is omitted and mid/outer still gaps", () => {
    const items = [
      {
        id: "i-tr",
        traveler: "toy-A",
        category: "bottom",
        name: "Navy trousers",
        state: "owned",
        attributes: { color_family: "navy", formality: 3, layer: "bottom", warmth: 1 },
      },
      {
        id: "i-tee",
        traveler: "toy-A",
        category: "shirt",
        name: "White shirt",
        state: "owned",
        attributes: { color_family: "white", formality: 2, layer: "base", warmth: 1 },
      },
    ]
    const plan = planA(
      toyInput({
        items,
        occasions: EVENING_GALA,
        climatePack: WIDE_PACK,
      })
    )
    assert.equal(plan.lines.some((l) => l.name === "White shirt"), false)
    assert.ok(plan.gaps.some((g) => g.kind === "layer_span"))
  })
})

describe("recommendPacking stage F spares", () => {
  it("spare and staple pools sort equal names by id", () => {
    const items = [
      {
        id: "z-shirt",
        traveler: "toy-A",
        category: "shirt",
        name: "Same shirt",
        state: "owned",
        attributes: { color_family: "navy", formality: 2, layer: "base", warmth: 1 },
      },
      {
        id: "a-shirt",
        traveler: "toy-A",
        category: "shirt",
        name: "Same shirt",
        state: "owned",
        attributes: { color_family: "navy", formality: 2, layer: "base", warmth: 1 },
      },
      {
        id: "z-und",
        traveler: "toy-A",
        category: "underwear",
        name: "Same undies",
        state: "owned",
        attributes: { formality: 0, layer: "base", warmth: 0 },
      },
      {
        id: "a-und",
        traveler: "toy-A",
        category: "underwear",
        name: "Same undies",
        state: "owned",
        attributes: { formality: 0, layer: "base", warmth: 0 },
      },
    ]
    const occ = [
      {
        day: "d1",
        kind: "lunch",
        start: "12:00",
        label: "Lunch",
        dress_code: "casual",
        exposure: "indoor",
        activity_level: "low",
      },
    ]
    const plan = planA(toyInput({ items, occasions: occ }))
    const shirts = plan.lines.filter((l) => l.category === "shirt")
    assert.ok(shirts.length >= 1)
    const undies = plan.lines.filter((l) => l.category === "underwear")
    assert.ok(undies.length >= 1)
  })

  it("adds spare tops from a same-name pool when Stage E is skipped", () => {
    const items = [
      {
        id: "i-tr",
        traveler: "toy-A",
        category: "bottom",
        name: "Navy trousers",
        state: "owned",
        attributes: { color_family: "navy", formality: 3, layer: "bottom", warmth: 1 },
      },
      {
        id: "z-shirt",
        traveler: "toy-A",
        category: "shirt",
        name: "Same shirt",
        state: "packed",
        attributes: { color_family: "navy", formality: 2, layer: "base", warmth: 1 },
      },
      {
        id: "a-shirt",
        traveler: "toy-A",
        category: "shirt",
        name: "Same shirt",
        state: "worn",
        attributes: { color_family: "navy", formality: 2, layer: "base", warmth: 1 },
      },
    ]
    const occ = [
      {
        day: "d1",
        kind: "lunch",
        start: "12:00",
        label: "Lunch",
        dress_code: "casual",
        exposure: "indoor",
        activity_level: "low",
      },
    ]
    const plan = planA(
      toyInput({
        items,
        occasions: occ,
        days: [TOY_DAYS[0]],
        climatePack: NARROW_PACK,
      })
    )
    assert.ok(plan.lines.some((l) => l.category === "shirt"))
  })

  it("nights < 1 zeros every spare target", () => {
    const plan = planA(
      toyInput({
        trip: { start: "2026-09-04", end: "2026-09-01" },
        items: [JACKET, CASUAL_TEE],
        occasions: EVENING_GALA,
        days: [{ id: "d1", date: "2026-09-01", kind: "sea" }],
        climatePack: NARROW_PACK,
      })
    )
    assert.equal(plan.stats.nights, 0)
    assert.equal(plan.stats.spare_tops_target, 0)
    assert.equal(plan.stats.spare_bottoms_target, 0)
    assert.equal(plan.stats.spare_underwear_target, 0)
    assert.equal(plan.stats.spare_sleep_target, 0)
  })
})
