/**
 * Isolation for stages C/D (expected / edge / error).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { toyInput } from "./toy_fixture.js"
import {
  planA,
  stages,
  travelerState,
} from "./recommend_harness.js"

describe("named packing stages C/D", () => {
  it("prepareTravelerState wraps the traveler library and occasions", () => {
    const state = travelerState()
    assert.equal(state.emptyLibrary, false)
    assert.equal(state.emptyOccasions, false)
    assert.ok(state.wrapped.length >= 1)
    assert.ok(state.occasions.length >= 1)
    assert.equal(state.lines.length, 0)
  })

  it("stageC includes a formality cover without running later stages", () => {
    const state = travelerState()
    stages.stageB(state)
    stages.stageC(state)
    assert.ok(state.lines.length >= 1)
    assert.ok(state.occasions.some((o) => o.covered.formality))
    assert.equal(state.leaveOut.length, 0)
    assert.equal(state.gaps.length, 0)
  })

  it("stageD closes warmth on an indoor dinner when a mid layer exists", () => {
    const state = travelerState({
      items: [
        {
          id: "i-tr",
          traveler: "toy-A",
          category: "bottom",
          name: "Navy trousers",
          state: "owned",
          attributes: { color_family: "navy", formality: 3, layer: "bottom", warmth: 1 },
        },
        {
          id: "i-mid",
          traveler: "toy-A",
          category: "layer",
          name: "AC sweater",
          state: "owned",
          attributes: { color_family: "grey", formality: 2, layer: "mid", warmth: 2 },
        },
      ],
      occasions: [
        {
          day: { date: "2026-09-01" },
          kind: "dinner",
          start: "18:30",
          label: "Dinner",
          dress_code: "evening",
          exposure: "indoor",
          activity_level: "low",
        },
      ],
      days: [],
    })
    stages.stageB(state)
    stages.stageC(state)
    stages.stageD(state)
    assert.ok(state.lines.some((l) => l.name === "AC sweater"))
  })
})

describe("stage D facet table", () => {
  const occ = {
    need_formality: 3,
    need_warmth: 2,
    need_shell: true,
    need_foot_closed: true,
    need_foot_water: true,
    covered: {
      formality: false,
      warmth: false,
      shell: false,
      foot_closed: false,
      foot_water: false,
    },
  }
  const jacket = {
    category: "jacket",
    attributes: { warmth: 3, layer: "outer", waterproof: true, shoe_type: "closed" },
    roles: ["rain"],
  }
  const shoe = {
    category: "shoe",
    attributes: { layer: "shoe", shoe_type: "water", wet_ok: true, warmth: 0 },
    roles: [],
  }

  it("covers each named facet and the unknown default", () => {
    assert.equal(stages.itemCoversNamedFacet(jacket, occ, "warmth"), true)
    assert.equal(stages.itemCoversNamedFacet(jacket, occ, "shell"), true)
    assert.equal(stages.itemCoversNamedFacet(shoe, occ, "foot_closed"), false)
    assert.equal(stages.itemCoversNamedFacet(shoe, occ, "foot_water"), true)
    assert.equal(stages.itemCoversNamedFacet(jacket, occ, "nope"), false)
    assert.equal(stages.facetStillOpen(occ, "warmth"), true)
    assert.equal(stages.facetStillOpen(occ, "shell"), true)
    assert.equal(stages.facetStillOpen(occ, "foot_closed"), true)
    assert.equal(stages.facetStillOpen(occ, "foot_water"), true)
    assert.equal(stages.facetStillOpen(occ, "nope"), false)
    const closed = {
      need_warmth: 0,
      need_shell: false,
      need_foot_closed: false,
      need_foot_water: false,
      covered: { warmth: true, shell: true, foot_closed: true, foot_water: true },
    }
    assert.equal(stages.facetStillOpen(closed, "warmth"), false)
    assert.equal(stages.facetStillOpen(closed, "shell"), false)
    assert.equal(stages.facetStillOpen(closed, "foot_closed"), false)
    assert.equal(stages.facetStillOpen(closed, "foot_water"), false)
  })

  it("formality lives on FACETS with covers and stillOpen", () => {
    assert.equal(stages.itemCoversNamedFacet(jacket, occ, "formality"), true)
    assert.equal(stages.facetStillOpen(occ, "formality"), true)
    const covered = {
      need_formality: 3,
      covered: { formality: true },
    }
    assert.equal(stages.facetStillOpen(covered, "formality"), false)
    const tee = {
      category: "top",
      attributes: { formality: 1, layer: "base", warmth: 1 },
      roles: [],
    }
    assert.equal(stages.itemCoversNamedFacet(tee, occ, "formality"), false)
  })
})

describe("recommendPacking stage C formality", () => {
  it("applies same-category score penalty and duplicate leave-out", () => {
    const shirts = [1, 2, 3].map((n) => ({
      id: "sh" + n,
      traveler: "toy-A",
      category: "shirt",
      name: "Shirt " + n,
      state: "owned",
      attributes: { color_family: "navy", formality: 2, layer: "base", warmth: 1 },
    }))
    const tops = [
      {
        id: "t1",
        traveler: "toy-A",
        category: "top",
        name: "Polo 1",
        state: "owned",
        attributes: { color_family: "navy", formality: 1, layer: "base", warmth: 1 },
      },
      {
        id: "t2",
        traveler: "toy-A",
        category: "top",
        name: "Polo 2",
        state: "owned",
        attributes: { color_family: "navy", formality: 1, layer: "base", warmth: 1 },
      },
    ]
    const plan = planA(
      toyInput({
        items: shirts.concat(tops),
        trip: { start: "2026-09-01", end: "2026-09-20" },
        occasions: [
          {
            day: "d1",
            kind: "lunch",
            start: "12:00",
            label: "Lunch",
            dress_code: "casual",
            exposure: "indoor",
            activity_level: "low",
          },
          {
            day: "d1",
            kind: "dinner",
            start: "18:30",
            label: "Gala",
            dress_code: "evening",
            exposure: "indoor",
            activity_level: "low",
          },
        ],
      })
    )
    const leftoverShirt = plan.leave_out.find((x) => /Shirt/.test(x.name))
    assert.ok(plan.lines.length >= 1)
    if (leftoverShirt) {
      assert.match(leftoverShirt.reason, /Duplicate|Not required|Off color/)
    }
  })

  it("formality 4 item is allowed on the item side", () => {
    const items = [
      {
        id: "i-tux",
        traveler: "toy-A",
        category: "jacket",
        name: "Tux",
        state: "owned",
        attributes: { color_family: "black", formality: 4, layer: "outer", warmth: 2 },
      },
    ]
    const plan = planA(
      toyInput({
        items,
        occasions: [
          {
            day: "d1",
            kind: "dinner",
            start: "19:00",
            label: "Gala",
            dress_code: "evening",
            exposure: "indoor",
            activity_level: "low",
          },
        ],
      })
    )
    assert.ok(plan.lines.some((l) => l.name === "Tux"))
  })

  it("two identical names still pick a stable include", () => {
    const items = [
      {
        id: "z-id",
        traveler: "toy-A",
        category: "shirt",
        name: "Twin shirt",
        state: "owned",
        attributes: { color_family: "navy", formality: 2, layer: "base", warmth: 1 },
      },
      {
        id: "a-id",
        traveler: "toy-A",
        category: "shirt",
        name: "Twin shirt",
        state: "owned",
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
    const a = planA(toyInput({ items, occasions: occ }))
    const b = planA(toyInput({ items, occasions: occ }))
    assert.deepEqual(
      a.lines.map((l) => l.item_id),
      b.lines.map((l) => l.item_id)
    )
  })
})

describe("recommendPacking stage D facets", () => {
  it("rain role without waterproof covers shell", () => {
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
        id: "i-rainj",
        traveler: "toy-A",
        category: "jacket",
        name: "Rain jacket",
        state: "owned",
        attributes: {
          color_family: "grey",
          formality: 1,
          layer: "outer",
          warmth: 2,
          roles: ["rain"],
        },
      },
    ]
    const occ = [
      {
        day: "d2",
        kind: "excursion",
        start: "10:00",
        label: "Wet walk",
        dress_code: "casual",
        exposure: "outdoor",
        activity_level: "high",
      },
    ]
    const plan = planA(toyInput({ items, occasions: occ }))
    assert.ok(plan.lines.some((l) => l.name === "Rain jacket"))
  })

  it("uses occ.day object and a mid layer for AC warmth", () => {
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
        id: "i-mid",
        traveler: "toy-A",
        category: "layer",
        name: "AC sweater",
        state: "owned",
        attributes: { color_family: "grey", formality: 2, layer: "mid", warmth: 2 },
      },
    ]
    const occ = [
      {
        day: { date: "2026-09-01" },
        kind: "dinner",
        start: "18:30",
        label: "Dinner",
        dress_code: "evening",
        exposure: "indoor",
        activity_level: "low",
      },
    ]
    const plan = planA(toyInput({ items, occasions: occ, days: [] }))
    assert.ok(plan.lines.some((l) => l.name === "AC sweater"))
  })

  it("covers warmth via layer=jacket and climate-base category=base", () => {
    const items = [
      {
        id: "i-j",
        traveler: "toy-A",
        category: "other",
        name: "Fleece",
        state: "owned",
        attributes: { color_family: "navy", formality: 2, layer: "jacket", warmth: 3 },
      },
      {
        id: "i-b",
        traveler: "toy-A",
        category: "base",
        name: "Base tee",
        state: "owned",
        attributes: { color_family: "white", formality: 1, layer: "base", warmth: 1 },
      },
    ]
    const occ = [
      {
        day: "d2",
        kind: "dinner",
        start: "18:30",
        label: "Dinner",
        dress_code: "smart casual",
        exposure: "mixed",
        activity_level: "low",
      },
    ]
    const plan = planA(toyInput({ items, occasions: occ }))
    assert.ok(plan.lines.some((l) => l.name === "Fleece"))
  })
})
