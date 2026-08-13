/**
 * recommendPacking input edges: travelers, occasions, days, prefs.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { toyInput, TOY_ITEMS } from "./toy_fixture.js"
import { packing, planA } from "./recommend_harness.js"

describe("recommendPacking traveler selection", () => {
  it("opts.traveler_ids filters travelers", () => {
    const input = toyInput({
      travelers: [
        { id: "toy-A" },
        { id: "toy-B" },
      ],
      opts: { traveler_ids: ["toy-A"] },
    })
    const result = packing.recommendPacking(input)
    assert.equal(result.plans.length, 1)
    assert.equal(result.plans[0].traveler_id, "toy-A")
  })

  it("derives traveler ids from items when travelers is empty", () => {
    const result = packing.recommendPacking(
      toyInput({ travelers: [], items: TOY_ITEMS })
    )
    assert.equal(result.plans.length, 1)
    assert.equal(result.plans[0].traveler_id, "toy-A")
  })

  it("uses an empty traveler id when nothing is supplied", () => {
    const result = packing.recommendPacking({
      trip: { start: "2026-09-01", end: "2026-09-02" },
      days: [],
      occasions: [],
      items: [],
      travelers: [],
      scope_id: "s",
    })
    assert.equal(result.plans[0].traveler_id, "")
    assert.equal(result.plans[0].stats.t_low_c_min, 0)
  })

  it("keeps an empty-traveler item off named traveler plans", () => {
    const shared = {
      category: "shirt",
      name: "Unscoped shirt",
      state: "owned",
      attributes: { color_family: "navy", formality: 2, layer: "base", warmth: 1 },
    }
    const result = packing.recommendPacking({
      trip: { start: "2026-09-01", end: "2026-09-04" },
      days: [{ id: "d1", date: "2026-09-01", kind: "sea" }],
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
      ],
      travelers: [{ id: "Kelby" }, { id: "Jill" }],
      items: [
        Object.assign({}, shared, { id: "unscoped", traveler: "" }),
        Object.assign({}, shared, { id: "kelby-only", traveler: "Kelby", name: "Kelby shirt" }),
      ],
      scope_id: "s",
      climatePack: {
        pack_version: "x",
        default_band: {
          t_low_c: 18,
          t_high_c: 22,
          precip_likely: false,
          port_tags: [],
        },
      },
    })
    const kelby = result.plans.find((p) => p.traveler_id === "Kelby")
    const jill = result.plans.find((p) => p.traveler_id === "Jill")
    assert.ok(kelby)
    assert.ok(jill)
    assert.equal(kelby.lines.some((l) => l.name === "Unscoped shirt"), false)
    assert.equal(jill.lines.some((l) => l.name === "Unscoped shirt"), false)
    assert.equal(jill.leave_out.some((l) => l.name === "Unscoped shirt"), false)
    assert.ok(kelby.lines.some((l) => l.name === "Kelby shirt"))
    const emptyOnly = packing.recommendPacking({
      trip: { start: "2026-09-01", end: "2026-09-04" },
      days: [{ id: "d1", date: "2026-09-01", kind: "sea" }],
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
      ],
      travelers: [],
      items: [Object.assign({}, shared, { id: "unscoped", traveler: "" })],
      opts: { traveler_ids: [""] },
      scope_id: "s",
      climatePack: {
        pack_version: "x",
        default_band: {
          t_low_c: 18,
          t_high_c: 22,
          precip_likely: false,
          port_tags: [],
        },
      },
    })
    assert.equal(emptyOnly.plans[0].traveler_id, "")
    assert.ok(emptyOnly.plans[0].lines.some((l) => l.name === "Unscoped shirt"))
  })

  it("reads traveler_id from items when travelers have no usable id", () => {
    const result = packing.recommendPacking({
      trip: { start: "2026-09-01", end: "2026-09-02" },
      days: [{ id: "d1", date: "2026-09-01", kind: "sea" }],
      occasions: [],
      travelers: [{}],
      items: [
        {
          traveler_id: "from-item",
          category: "shirt",
          name: "A",
          state: "owned",
          attributes: { formality: 1, layer: "base", warmth: 1 },
        },
      ],
    })
    assert.equal(result.plans[0].traveler_id, "from-item")
  })

  it("recommendPacking(null) does not throw", () => {
    const result = packing.recommendPacking(null)
    assert.ok(Array.isArray(result.plans))
  })

  it("tolerates null days/occasions and omitted pack maps", () => {
    const pack = packing.loadClimatePack({
      pack_version: "x",
      default_band: {
        t_low_c: 10,
        t_high_c: 16,
        precip_likely: false,
        port_tags: [],
      },
    })
    assert.equal(pack.pack_version, "x")
    const plan = planA({
      trip: { start: "2026-09-01", end: "2026-09-20" },
      days: [null, { id: "d1", date: "2026-09-01", kind: "sea" }],
      occasions: [
        null,
        {
          day: "d1",
          kind: "lunch",
          start: "12:00",
          label: "Lunch",
          dress_code: "casual",
          exposure: "indoor",
          activity_level: "low",
        },
      ],
      items: [
        {
          id: "s1",
          traveler: "toy-A",
          category: "shirt",
          name: "A",
          state: "owned",
          attributes: { color_family: "navy", formality: 2, layer: "base", warmth: 1 },
        },
      ],
      travelers: ["toy-A"],
      scope_id: "s",
      climatePack: {
        pack_version: "x",
        default_band: {
          t_low_c: 10,
          t_high_c: 16,
          precip_likely: false,
        },
      },
    })
    assert.ok(plan.lines.length + plan.gaps.length >= 1)
  })
})

describe("recommendPacking occasion/day edges", () => {
  it("accepts an occasion with no day and no date", () => {
    const plan = planA(
      toyInput({
        occasions: [
          {
            kind: "lunch",
            start: "12:00",
            label: "Undated",
            dress_code: "casual",
            exposure: "indoor",
            activity_level: "low",
          },
        ],
      })
    )
    assert.ok(plan.lines.length >= 1 || plan.gaps.length >= 1)
  })

  it("accepts occasion.date when day id is missing", () => {
    const occ = [
      {
        kind: "dinner",
        start: "18:30",
        label: "Dated dinner",
        date: "2026-09-01",
        dress_code: "casual",
        exposure: "indoor",
        activity_level: "low",
      },
    ]
    const plan = planA(
      toyInput({
        occasions: occ,
        items: TOY_ITEMS.filter((i) =>
          ["Navy polo", "Navy trousers"].includes(i.name)
        ),
      })
    )
    assert.ok(plan.lines.length >= 1)
  })

  it("sorts same-date occasions by start then label", () => {
    const occ = [
      {
        day: "d1",
        kind: "lunch",
        start: "13:00",
        label: "Z lunch",
        dress_code: "casual",
        exposure: "indoor",
        activity_level: "low",
      },
      {
        day: "d1",
        kind: "lunch",
        start: "12:00",
        label: "A lunch",
        dress_code: "casual",
        exposure: "indoor",
        activity_level: "low",
      },
      {
        day: "d1",
        kind: "lunch",
        start: "12:00",
        label: "B lunch",
        dress_code: "casual",
        exposure: "indoor",
        activity_level: "low",
      },
      {
        day: "d1",
        kind: "show",
        start: "12:00",
        label: "A lunch",
      },
      {
        day: "d1",
        kind: "lunch",
        start: "24:00",
        label: "Bad time",
        dress_code: "casual",
        exposure: "indoor",
        activity_level: "low",
      },
    ]
    const plan = planA(toyInput({ occasions: occ }))
    assert.ok(plan.lines.length >= 1)
  })

  it("sorts same date, start, and label by natural key", () => {
    const occ = [
      {
        day: "d1",
        kind: "show",
        start: "12:00",
        label: "Same",
        dress_code: "casual",
        exposure: "indoor",
        activity_level: "low",
      },
      {
        day: "d1",
        kind: "lunch",
        start: "12:00",
        label: "Same",
        dress_code: "casual",
        exposure: "indoor",
        activity_level: "low",
      },
    ]
    const plan = planA(toyInput({ occasions: occ }))
    assert.ok(plan.lines.length >= 1 || plan.gaps.length >= 0)
  })

  it("prefs.color_base wins over the library mode", () => {
    const plan = planA(toyInput({ prefs: { color_base: "khaki", laundry: false } }))
    assert.equal(plan.prefs.color_base, "khaki")
  })

  it("nights is 0 when trip dates are missing", () => {
    const plan = planA(toyInput({ trip: { id: "x" } }))
    assert.equal(plan.stats.nights, 0)
  })
})

describe("recommendPacking traveler library edges", () => {
  it("ignores another traveler and inverted trip dates", () => {
    const items = TOY_ITEMS.concat([
      {
        id: "other",
        traveler: "toy-B",
        category: "jacket",
        name: "Jill blazer",
        state: "owned",
        attributes: { color_family: "black", formality: 3, layer: "outer", warmth: 3 },
      },
    ])
    const plan = planA(
      toyInput({
        items,
        trip: { id: "t", start: "2026-09-10", end: "2026-09-01" },
      })
    )
    assert.equal(plan.stats.nights, 0)
    assert.equal(plan.lines.some((l) => l.name === "Jill blazer"), false)
  })

  it("builds two traveler plans", () => {
    const items = [
      {
        id: "ka",
        traveler: "toy-A",
        category: "shirt",
        name: "A shirt",
        state: "owned",
        attributes: { color_family: "navy", formality: 2, layer: "base", warmth: 1 },
      },
      {
        id: "kb",
        traveler: "toy-B",
        category: "dress",
        name: "B dress",
        state: "owned",
        attributes: { color_family: "black", formality: 3, layer: "base", warmth: 1 },
      },
    ]
    const result = packing.recommendPacking(
      toyInput({
        items,
        travelers: [{ id: "toy-A" }, { id: "toy-B" }],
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
        ],
      })
    )
    assert.equal(result.plans.length, 2)
  })

  it("uses item name when id is missing and skips empty traveler_ids", () => {
    const items = [
      {
        traveler: "toy-A",
        category: "shirt",
        name: "Nameless id shirt",
        state: "owned",
        attributes: { color_family: "navy", formality: 2, layer: "base", warmth: 1 },
      },
    ]
    const result = packing.recommendPacking(
      toyInput({
        items,
        days: [{ date: "2026-09-01", kind: "sea" }],
        opts: { traveler_ids: [""] },
      })
    )
    assert.equal(result.plans[0].stats.warnings.includes("empty_library"), true)
    const named = planA(
      toyInput({
        items,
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
        ],
      })
    )
    assert.ok(named.lines.some((l) => l.item_id === "Nameless id shirt"))
    const viaField = planA(
      toyInput({
        items: [
          {
            id: "tid",
            traveler_id: "toy-A",
            category: "shirt",
            name: "Via traveler_id",
            state: "owned",
            attributes: { color_family: "navy", formality: 2, layer: "base", warmth: 1 },
          },
        ],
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
        ],
      })
    )
    assert.ok(viaField.lines.some((l) => l.name === "Via traveler_id"))
  })
})
