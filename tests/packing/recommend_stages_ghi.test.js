/**
 * Isolation for stages G/H/I (and J, leave-out, public API).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { toyInput, TOY_ITEMS, TOY_DAYS } from "./toy_fixture.js"
import {
  helpers,
  packing,
  planA,
  stages,
  travelerState,
  EVENING_GALA,
  NARROW_PACK,
  JACKET,
  CASUAL_TEE,
} from "./recommend_harness.js"

describe("named packing stages G/H/I", () => {
  it("stageG emits a swim gap for a pool occasion with no swim item", () => {
    const state = travelerState({
      occasions: [
        {
          day: "d1",
          kind: "pool",
          start: "10:00",
          label: "Pool deck",
          dress_code: "casual",
          exposure: "outdoor",
          activity_level: "low",
        },
      ],
      items: TOY_ITEMS.filter((i) => i.category !== "swim"),
    })
    stages.stageB(state)
    stages.stageC(state)
    stages.stageD(state)
    stages.stageE(state)
    stages.stageF(state)
    stages.stageG(state)
    assert.ok(state.gaps.some((g) => g.kind === "swim"))
  })

  it("stageH records leftovers after C–G", () => {
    const state = travelerState()
    stages.stageB(state)
    stages.stageC(state)
    stages.stageD(state)
    stages.stageE(state)
    stages.stageF(state)
    stages.stageG(state)
    stages.stageH(state)
    assert.ok(state.leaveOut.length >= 1)
    assert.ok(state.leaveOut.every((row) => row.reason))
  })

  it("stageI writes reasons and formality_anchor on C includes", () => {
    const state = travelerState()
    stages.stageB(state)
    stages.stageC(state)
    stages.stageI(state)
    assert.ok(state.lines.length >= 1)
    for (const line of state.lines) {
      assert.ok(line.reason.length >= 1)
      assert.ok(line.reason.length <= 200)
      assert.equal(line._staple, undefined)
    }
    assert.ok(state.lines.some((l) => l.roles.indexOf("formality_anchor") >= 0))
    assert.ok(state.lines.some((l) => /formality_anchor/.test(l.reason)))
  })

  it("stageJ emits a formality gap when C found nothing", () => {
    const state = travelerState({
      items: [CASUAL_TEE],
      occasions: EVENING_GALA,
      days: [{ id: "d1", date: "2026-09-01", kind: "sea" }],
      climatePack: NARROW_PACK,
    })
    stages.stageB(state)
    stages.stageC(state)
    stages.stageJ(state)
    assert.ok(state.gaps.some((g) => g.kind === "formality"))
  })
})

describe("recommendPacking stage G swim", () => {
  it("pool kind demands swim; missing swim is a gap", () => {
    const occ = [
      {
        day: "d1",
        kind: "pool",
        start: "10:00",
        label: "Pool deck",
        dress_code: "casual",
        exposure: "outdoor",
        activity_level: "low",
      },
    ]
    const plan = planA(
      toyInput({
        occasions: occ,
        items: TOY_ITEMS.filter((i) => i.category !== "swim"),
      })
    )
    assert.ok(plan.gaps.some((g) => g.kind === "swim"))
  })

  it("already-included swim layer is reused in Stage G", () => {
    const items = [
      {
        id: "i-swtop",
        traveler: "toy-A",
        category: "top",
        name: "Swim shirt",
        state: "owned",
        attributes: {
          color_family: "navy",
          formality: 1,
          layer: "swim",
          warmth: 0,
        },
      },
    ]
    const occ = [
      {
        day: "d1",
        kind: "pool",
        start: "10:00",
        label: "Pool deck",
        dress_code: "casual",
        exposure: "outdoor",
        activity_level: "low",
      },
    ]
    const plan = planA(toyInput({ items, occasions: occ }))
    assert.ok(plan.lines.some((l) => l.name === "Swim shirt"))
    assert.equal(plan.gaps.filter((g) => g.kind === "swim").length, 0)
  })

  it("mixed water day does not demand swim", () => {
    const occ = [
      {
        day: "d3",
        kind: "excursion",
        start: "10:00",
        label: "Harbor walk",
        dress_code: "casual",
        exposure: "mixed",
        activity_level: "high",
      },
    ]
    const plan = planA(
      toyInput({
        occasions: occ,
        days: [TOY_DAYS[2]],
        items: TOY_ITEMS.filter((i) => i.category !== "swim"),
      })
    )
    assert.equal(plan.gaps.some((g) => g.kind === "swim"), false)
  })
})

describe("recommendPacking leave-out reasons", () => {
  it("spare-cap reason for extra underwear and off-color leftover", () => {
    const extra = [
      {
        id: "i-undies-2",
        traveler: "toy-A",
        category: "underwear",
        name: "Underwear pair 2",
        state: "owned",
        attributes: { formality: 0, layer: "base", warmth: 0 },
      },
      {
        id: "i-undies-3",
        traveler: "toy-A",
        category: "underwear",
        name: "Underwear pair 3",
        state: "owned",
        attributes: { formality: 0, layer: "base", warmth: 0 },
      },
      {
        id: "i-undies-4",
        traveler: "toy-A",
        category: "underwear",
        name: "Underwear pair 4",
        state: "owned",
        attributes: { formality: 0, layer: "base", warmth: 0 },
      },
      {
        id: "i-red",
        traveler: "toy-A",
        category: "top",
        name: "Coral polo",
        state: "owned",
        attributes: {
          color_family: "coral",
          formality: 1,
          layer: "base",
          warmth: 1,
        },
      },
      {
        id: "i-amulet",
        traveler: "toy-A",
        category: "accessory",
        name: "Lucky charm",
        state: "owned",
        attributes: { formality: 0, layer: "accessory", warmth: 0 },
      },
    ]
    const plan = planA(toyInput({ items: TOY_ITEMS.concat(extra) }))
    const extraUndies = plan.leave_out.find((x) => x.name === "Underwear pair 4")
    assert.ok(extraUndies)
    assert.match(extraUndies.reason, /Spare cap/)
    const red = plan.leave_out.find((x) => x.name === "Coral polo")
    assert.ok(red)
    assert.match(red.reason, /Off color/)
    const charm = plan.leave_out.find((x) => x.name === "Lucky charm")
    assert.ok(charm)
    assert.match(charm.reason, /No occasion needs this formality/)
  })
})

describe("recommendPacking stage I reasons", () => {
  it("truncates a reason over 200 chars and accepts a shoe-only item", () => {
    const long = "X".repeat(180)
    const items = [
      {
        id: "long",
        traveler: "toy-A",
        category: "jacket",
        name: long,
        state: "owned",
        attributes: {
          color_family: "navy",
          formality: 3,
          layer: "outer",
          warmth: 3,
          roles: ["evening_anchor", "ac_layer", "rain"],
        },
      },
      {
        id: "shoe",
        traveler: "toy-A",
        category: "shoe",
        name: "Closed shoe",
        state: "owned",
        attributes: { layer: "accessory", shoe_type: "closed", warmth: 0 },
      },
    ]
    const plan = planA(
      toyInput({
        items,
        occasions: [
          {
            day: "d2",
            kind: "excursion",
            start: "10:00",
            label: "Hike",
            dress_code: "evening",
            exposure: "outdoor",
            activity_level: "high",
          },
        ],
      })
    )
    const line = plan.lines.find((l) => l.item_id === "long")
    assert.ok(line)
    assert.ok(line.reason.length <= 200)
  })
})

describe("packing_lib does not re-export stage internals", () => {
  it("public API omits stageB–stageJ and prepareTravelerState", () => {
    assert.equal(packing.stageB, undefined)
    assert.equal(packing.stageC, undefined)
    assert.equal(packing.stageD, undefined)
    assert.equal(packing.stageE, undefined)
    assert.equal(packing.stageF, undefined)
    assert.equal(packing.stageG, undefined)
    assert.equal(packing.stageH, undefined)
    assert.equal(packing.stageI, undefined)
    assert.equal(packing.stageJ, undefined)
    assert.equal(packing.prepareTravelerState, undefined)
    assert.equal(packing.itemCoversNamedFacet, undefined)
    assert.equal(packing.ENGINE_VERSION, undefined)
    assert.equal(packing.CANDIDATE_STATES, undefined)
    assert.equal(packing.PRIVATE_KEY_RE, undefined)
    assert.equal(packing.findWrapped, undefined)
    assert.equal(packing.isClimateBase, undefined)
    assert.equal(typeof packing.recommendPacking, "function")
    assert.equal(typeof packing.mergePackingPlan, "function")
    assert.equal(typeof packing.ACTIVE_PACKING_ENGINE_VERSION, "string")
    assert.equal(typeof stages.stageC, "function")
    assert.equal(typeof helpers.loadClimatePack, "function")
  })
})

describe("K14 weight_g and NCL stub", () => {
  it("sums weight_g when any candidate has it", () => {
    const plan = planA(
      toyInput({
        items: [
          {
            ...JACKET,
            attributes: { ...JACKET.attributes, weight_g: 400 },
          },
        ],
        occasions: EVENING_GALA,
        days: [{ id: "d1", date: "2026-09-01", kind: "sea" }],
        climatePack: NARROW_PACK,
      })
    )
    assert.equal(typeof plan.stats.weight_g, "number")
    assert.ok(plan.stats.weight_g >= 400)
  })

  it("omits weight_g when no candidate has it", () => {
    const plan = planA(
      toyInput({
        items: [JACKET],
        occasions: EVENING_GALA,
        days: [{ id: "d1", date: "2026-09-01", kind: "sea" }],
        climatePack: NARROW_PACK,
      })
    )
    assert.equal(plan.stats.weight_g, undefined)
  })

  it("pushes ncl_prohibited on a stub name match and stays silent otherwise", () => {
    const hit = planA(
      toyInput({
        items: [
          JACKET,
          {
            id: "i-drone",
            traveler: "toy-A",
            category: "accessory",
            name: "Pocket drone",
            state: "owned",
            attributes: { formality: 0, layer: "accessory", warmth: 0 },
          },
        ],
        occasions: EVENING_GALA,
        days: [{ id: "d1", date: "2026-09-01", kind: "sea" }],
        climatePack: NARROW_PACK,
      })
    )
    assert.ok(hit.stats.warnings.some((w) => /ncl_prohibited:Pocket drone/.test(w)))
    const clean = planA(
      toyInput({
        items: [JACKET],
        occasions: EVENING_GALA,
        days: [{ id: "d1", date: "2026-09-01", kind: "sea" }],
        climatePack: NARROW_PACK,
      })
    )
    assert.equal(clean.stats.warnings.some((w) => /ncl_prohibited/.test(w)), false)
  })
})
