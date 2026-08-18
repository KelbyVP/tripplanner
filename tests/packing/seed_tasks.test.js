/**
 * Pack-task seed must use saved plans, not engine drafts.
 * A user_edited row is kept; task detail must follow that row.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFile } from "node:fs/promises"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import {
  asId,
  buildKeyToIdMap,
  itemBodies,
  recommendMappedPlans,
  plansForPackTasks,
  upsertPackingPlans,
  upsertPackTasks,
  occasionsForSeededDays,
  occasionFilterForDays,
  rejectGappyDrafts,
} from "../../tools/escape-packing.mjs"
import { toyInput, TOY_DAYS, TOY_OCCASIONS, TOY_ITEMS } from "./toy_fixture.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const packing = require(join(root, "pb/pb_hooks/packing_lib.js"))

const trip = { id: "escape1", start: "2026-09-26" }
const packOpts = { pack_scope_id: "scope-B" }

const saved = [
  {
    user_edited: true,
    traveler_id: "trav-kelby",
    lines: [{ name: "navy blazer" }],
    gaps: [],
    stats: { gap_count: 0 },
  },
]

const drafts = [
  {
    traveler_id: "trav-kelby",
    lines: [{ name: "engine top" }],
    gaps: [{ kind: "formality", reason: "need dinner jacket" }],
    stats: { gap_count: 1 },
  },
]

const planResult = { saved, drafts, log: { skipped: 1 } }

describe("plansForPackTasks", () => {
  it("uses saved plans when drafts still have gaps", () => {
    const chosen = plansForPackTasks(planResult)
    assert.equal(chosen, saved)
    assert.notEqual(chosen, drafts)
  })

  it("omits packing_gaps when the preserved plan has gap_count 0", () => {
    const chosen = plansForPackTasks(planResult)
    const sum = packing.summarizeForPackTask(chosen, {})
    assert.equal(sum.gap_count, 0)
    assert.deepEqual(
      packing.buildPackingGapsPrompt(trip, chosen, packOpts),
      []
    )
    assert.equal(
      packing.buildPackingGapsPrompt(trip, drafts, packOpts).length,
      1
    )
  })

  it("returns an empty list when saved is missing", () => {
    assert.deepEqual(plansForPackTasks(null), [])
    assert.deepEqual(plansForPackTasks({}), [])
    assert.deepEqual(plansForPackTasks({ drafts }), [])
    assert.deepEqual(plansForPackTasks({ saved: "nope" }), [])
  })
})

describe("escape-packing helpers", () => {
  it("asId and itemBodies map a def to a row (expected)", () => {
    assert.equal(asId("abc"), "abc")
    assert.equal(asId({ id: "xyz" }), "xyz")
    assert.equal(asId(null), "")
    const rows = itemBodies(
      [{ category: "shirt", name: "Polo", attributes: { formality: 1 } }],
      { scopeId: "s1", createdBy: "u1", travelerId: "t1" }
    )
    assert.equal(rows.length, 1)
    assert.equal(rows[0].scope, "s1")
    assert.equal(rows[0].created_by, "u1")
    assert.equal(rows[0].traveler, "t1")
    assert.equal(Object.prototype.hasOwnProperty.call(rows[0], "state"), false)
    assert.deepEqual(itemBodies(null, { scopeId: "s", createdBy: "u", travelerId: "t" }), [])
    const bare = itemBodies(
      [{ category: "top", name: "Tee", state: "packed" }],
      { scopeId: "s", createdBy: "u", travelerId: "t" }
    )
    assert.deepEqual(bare[0].attributes, {})
    assert.equal(Object.prototype.hasOwnProperty.call(bare[0], "state"), false)
  })

  it("buildKeyToIdMap keys each occasion by the natural key (expected)", () => {
    const days = [
      { id: "d1", date: "2026-09-01" },
      { id: "", date: "skip" },
    ]
    const occasions = [
      { id: "o1", day: "d1", kind: "lunch", start: "12:00", label: "Lunch" },
      { id: "o2", day: "missing", date: "2026-09-02", kind: "dinner", start: "18:00", label: "Dinner" },
    ]
    const map = buildKeyToIdMap(days, occasions)
    assert.equal(map["2026-09-01|lunch|12:00|Lunch"], "o1")
    assert.equal(map["2026-09-02|dinner|18:00|Dinner"], "o2")
    assert.deepEqual(buildKeyToIdMap(null, null), {})
  })

  it("recommendMappedPlans remaps occasion keys to ids (expected)", () => {
    const occ = TOY_OCCASIONS.map((o, i) => ({ ...o, id: "occ-" + (i + 1) }))
    const plans = recommendMappedPlans({
      trip: toyInput().trip,
      days: TOY_DAYS,
      occasions: occ,
      items: TOY_ITEMS,
      travelers: [{ id: "toy-A" }],
      scopeId: "scope-B",
    })
    assert.ok(plans.length >= 1)
    const ids = new Set(occ.map((o) => o.id))
    for (const line of plans[0].lines || []) {
      for (const id of line.covers_occasion_ids || []) {
        assert.ok(ids.has(id), "unmapped " + id)
      }
    }
    const keyed = recommendMappedPlans({
      trip: toyInput().trip,
      days: TOY_DAYS,
      occasions: occ,
      items: TOY_ITEMS,
      travelers: [{ id: "toy-A" }],
      scopeId: "scope-B",
      prefs: { laundry: true },
      keyToIdMap: Object.fromEntries(
        occ.map((o) => [packing.occasionNaturalKey(o, TOY_DAYS.find((d) => d.id === o.day) || {}), o.id])
      ),
    })
    assert.ok(keyed.length >= 1)
  })

  it("recommendMappedPlans treats items without state as owned (expected)", () => {
    const occ = TOY_OCCASIONS.map((o, i) => ({ ...o, id: o.id || "occ-" + (i + 1) }))
    const stripped = TOY_ITEMS.map((it) => {
      const copy = { ...it }
      delete copy.state
      return copy
    })
    const owned = TOY_ITEMS.map((it) => ({ ...it, state: "owned" }))
    const args = {
      trip: toyInput().trip,
      days: TOY_DAYS,
      occasions: occ,
      travelers: [{ id: "toy-A" }],
      scopeId: "scope-B",
    }
    const a = recommendMappedPlans({ ...args, items: stripped })
    const b = recommendMappedPlans({ ...args, items: owned })
    assert.ok(a.length >= 1)
    assert.equal(a[0].lines.length, b[0].lines.length)
    assert.equal((a[0].gaps || []).length, (b[0].gaps || []).length)
  })
})

function fakePlanPb(rows) {
  return {
    filter() {
      return "f"
    },
    collection(name) {
      assert.equal(name, "packing_plans")
      return {
        getFullList: async () => rows.slice(),
        create: async (body) => {
          const rec = { id: "new-" + rows.length, ...body }
          rows.push(rec)
          return rec
        },
        update: async (id, body) => {
          const rec = rows.find((r) => r.id === id)
          Object.assign(rec, body)
          return rec
        },
      }
    },
  }
}

describe("upsertPackingPlans", () => {
  const draft = {
    traveler_id: "trav-k",
    status: "draft",
    engine_version: "2026.08.1",
    climate_pack_version: "2026.08.1",
    prefs: { laundry: false },
    lines: [{ name: "navy blazer", covers_occasion_ids: ["o1"] }],
    leave_out: [],
    gaps: [],
    stats: { gap_count: 0 },
    notes: "",
  }

  it("creates when no row exists (expected)", async () => {
    const rows = []
    const result = await upsertPackingPlans(fakePlanPb(rows), {
      tripId: "trip1",
      scopeId: "scope-B",
      createdBy: "user1",
      plans: [draft],
    })
    assert.equal(result.log.created, 1)
    assert.equal(result.log.updated, 0)
    assert.equal(result.saved[0].traveler, "trav-k")
  })

  it("updates an unedited row and skips a user_edited row (edge)", async () => {
    const live = [
      {
        id: "p1",
        traveler: "trav-k",
        trip: "trip1",
        scope: "scope-B",
        status: "draft",
        user_edited: false,
        engine_version: "old",
        climate_pack_version: "old",
        prefs: {},
        lines: [],
        leave_out: [],
        gaps: [],
        stats: {},
        notes: "",
      },
    ]
    const updated = await upsertPackingPlans(fakePlanPb(live), {
      tripId: "trip1",
      scopeId: "scope-B",
      createdBy: "user1",
      plans: [draft],
    })
    assert.equal(updated.log.updated, 1)
    assert.equal(live[0].engine_version, "2026.08.1")

    live[0].user_edited = true
    live[0].notes = "keep"
    const skipped = await upsertPackingPlans(fakePlanPb(live), {
      tripId: "trip1",
      scopeId: "scope-B",
      createdBy: "user1",
      plans: [draft],
    })
    assert.equal(skipped.log.skipped, 1)
    assert.equal(live[0].notes, "keep")

    const forced = await upsertPackingPlans(fakePlanPb(live), {
      tripId: "trip1",
      scopeId: "scope-B",
      createdBy: "user1",
      plans: [draft],
      forcePack: true,
    })
    assert.equal(forced.log.updated, 1)
    assert.equal(live[0].user_edited, false)
  })

  it("creates from a traveler field and fills omitted merged body keys (edge)", async () => {
    const rows = []
    const result = await upsertPackingPlans(fakePlanPb(rows), {
      tripId: "trip1",
      scopeId: "scope-B",
      createdBy: "user1",
      plans: [{ traveler: "trav-j" }],
    })
    assert.equal(result.log.created, 1)
    assert.equal(result.saved[0].traveler, "trav-j")
    assert.equal(result.saved[0].status, "draft")
    assert.deepEqual(result.saved[0].prefs, {})
    assert.deepEqual(result.saved[0].lines, [])

    const existing = [
      {
        id: "p2",
        traveler: "trav-j",
        trip: "trip1",
        scope: "scope-B",
        user_edited: false,
      },
    ]
    const updated = await upsertPackingPlans(fakePlanPb(existing), {
      tripId: "trip1",
      scopeId: "scope-B",
      createdBy: "user1",
      plans: [{ traveler: "trav-j" }],
    })
    assert.equal(updated.log.updated, 1)
    assert.equal(existing[0].notes, "")
  })

  it("throws PACKING_PLAN_DUP when two rows share a traveler (error)", async () => {
    const rows = [
      { id: "a", traveler: "trav-k" },
      { id: "b", traveler: "trav-k" },
    ]
    await assert.rejects(
      () =>
        upsertPackingPlans(fakePlanPb(rows), {
          tripId: "trip1",
          scopeId: "scope-B",
          createdBy: "user1",
          plans: [draft],
        }),
      (err) => {
        assert.equal(err.code, "PACKING_PLAN_DUP")
        assert.deepEqual(err.ids, ["a", "b"])
        return true
      }
    )
  })
})

function fakeTaskPb(store) {
  return {
    filter(_q, p) {
      return p && p.k ? p.k : ""
    },
    collection(name) {
      assert.equal(name, "tasks")
      return {
        getList: async (_page, _per, opts) => {
          const key = opts && opts.filter
          const row = store.byKey[key]
          return { items: row ? [row] : [] }
        },
        create: async (body) => {
          const rec = { id: "task-" + (store.created.length + 1), ...body }
          store.created.push(rec)
          store.byKey[body.concern_key] = rec
          return rec
        },
        update: async (id, body) => {
          store.updated.push({ id, body })
          return { id, ...body }
        },
      }
    },
  }
}

describe("upsertPackTasks", () => {
  const tripPlain = {
    id: "escape1",
    start: "2026-09-26",
    scope: "scope-A",
  }
  const gappy = [
    {
      traveler_id: "trav-kelby",
      lines: [{ name: "navy blazer" }],
      gaps: [{ kind: "formality" }],
      stats: { gap_count: 1 },
    },
  ]

  it("creates suitcase and gap tasks through a fake pb (expected)", async () => {
    const store = { byKey: {}, created: [], updated: [] }
    const n = await upsertPackTasks(fakeTaskPb(store), {
      tripPlain,
      plans: gappy,
      packScopeId: "scope-B",
      createdBy: "user1",
    })
    assert.equal(n, 2)
    assert.equal(store.created.length, 2)
    assert.ok(store.created.some((r) => /pack_suitcase/.test(r.concern_key)))
    assert.ok(store.created.some((r) => /packing_gaps/.test(r.concern_key)))
    assert.ok(store.created.every((r) => r.created_by === "user1"))
  })

  it("skips confirmed tasks and counts only writes (edge)", async () => {
    const store = {
      byKey: {
        "trip:escape1:pack_suitcase": {
          id: "old-s",
          concern_key: "trip:escape1:pack_suitcase",
          state: "confirmed",
          scope: "scope-B",
        },
        "trip:escape1:packing_gaps": {
          id: "old-g",
          concern_key: "trip:escape1:packing_gaps",
          state: "dismissed",
          scope: "scope-B",
        },
      },
      created: [],
      updated: [],
    }
    const n = await upsertPackTasks(fakeTaskPb(store), {
      tripPlain: { ...tripPlain, scope_id: "scope-A" },
      plans: gappy,
      packScopeId: "scope-B",
      createdBy: "user1",
    })
    assert.equal(n, 0)
    assert.equal(store.created.length, 0)
  })

  it("writes nothing when pack_scope_id is missing (boundary)", async () => {
    const store = { byKey: {}, created: [], updated: [] }
    const n = await upsertPackTasks(fakeTaskPb(store), {
      tripPlain,
      plans: gappy,
      packScopeId: "",
      createdBy: "user1",
    })
    assert.equal(n, 0)
    assert.equal(store.created.length, 0)
  })
})

describe("seed-escape-packing", () => {
  it("passes saved plans into upsertPackTasks, not drafts", async () => {
    const src = await readFile(
      join(root, "tools/seed-escape-packing.mjs"),
      "utf8"
    )
    const taskCall = src.slice(src.indexOf("upsertPackTasks("))
    assert.match(
      taskCall,
      /plans:\s*(planResult\.saved|plansForPackTasks\(planResult\))/
    )
    assert.equal(taskCall.includes("plans: drafts"), false)
  })

  it("loads occasions from seeded days, not trip.scope alone", async () => {
    const src = await readFile(
      join(root, "tools/seed-escape-packing.mjs"),
      "utf8"
    )
    assert.match(src, /occasionFilterForDays|occasionsForSeededDays/)
    assert.equal(
      /occasions[\s\S]*filter:\s*pb\.filter\("scope = \{:s\}"/.test(src),
      false
    )
  })

  it("loads packing_plans and packing_item_states before recommendMappedPlans", async () => {
    const src = await readFile(
      join(root, "tools/seed-escape-packing.mjs"),
      "utf8"
    )
    const recAt = src.indexOf("recommendMappedPlans(")
    assert.ok(recAt > 0)
    const before = src.slice(0, recAt)
    assert.match(before, /packing_plans/)
    assert.match(before, /packing_item_states/)
  })

  it("refuses gappy drafts before upsertPackingPlans unless --force-pack", async () => {
    const src = await readFile(
      join(root, "tools/seed-escape-packing.mjs"),
      "utf8"
    )
    const upsertAt = src.indexOf("upsertPackingPlans(")
    assert.ok(upsertAt > 0)
    const before = src.slice(0, upsertAt)
    assert.match(before, /rejectGappyDrafts/)
  })
})

describe("occasionsForSeededDays", () => {
  it("drops leftover occasions on the same scope but another trip", () => {
    const days = [{ id: "d-escape", date: "2026-09-26" }]
    const occEscape = {
      id: "o-escape",
      day: "d-escape",
      kind: "lunch",
      start: "12:00",
      label: "Escape lunch",
      dress_code: "casual",
      exposure: "indoor",
      activity_level: "low",
    }
    const occOther = {
      id: "o-other",
      day: "d-other",
      date: "2026-10-01",
      kind: "dinner",
      start: "18:00",
      label: "Other trip dinner",
      dress_code: "evening",
      exposure: "indoor",
      activity_level: "low",
    }
    const filtered = occasionsForSeededDays([occEscape, occOther], days)
    assert.deepEqual(
      filtered.map((o) => o.id),
      ["o-escape"]
    )
    const plans = recommendMappedPlans({
      trip: toyInput().trip,
      days,
      occasions: filtered,
      items: TOY_ITEMS,
      travelers: [{ id: "toy-A" }],
      scopeId: "scope-B",
    })
    const otherKey = packing.occasionNaturalKey(occOther, { date: "2026-10-01" })
    for (const line of plans[0].lines || []) {
      assert.equal((line.covers_occasion_ids || []).includes(otherKey), false)
      assert.equal((line.covers_occasion_ids || []).includes("o-other"), false)
    }
  })

  it("returns empty when days or occasions are missing (boundary)", () => {
    assert.deepEqual(occasionsForSeededDays(null, [{ id: "d1" }]), [])
    assert.deepEqual(occasionsForSeededDays([{ day: "d1" }], null), [])
    assert.deepEqual(occasionsForSeededDays([{ day: { id: "d1" } }], [{ id: "d1" }]).length, 1)
  })

  it("occasionFilterForDays builds a day-id filter and skips empty days", () => {
    const params = []
    const pb = {
      filter(expr, p) {
        params.push({ expr, p })
        return "FILTER"
      },
    }
    assert.equal(occasionFilterForDays(pb, []), null)
    assert.equal(occasionFilterForDays(pb, null), null)
    assert.equal(occasionFilterForDays(pb, [{ id: "" }]), null)
    const f = occasionFilterForDays(pb, [{ id: "d1" }, { id: "d2" }])
    assert.equal(f, "FILTER")
    assert.equal(params[0].expr, "day = {:d0} || day = {:d1}")
    assert.deepEqual(params[0].p, { d0: "d1", d1: "d2" })
  })
})

describe("rejectGappyDrafts", () => {
  it("throws before write when a draft has gaps and force-pack is off", () => {
    const logs = []
    assert.throws(
      () =>
        rejectGappyDrafts(
          [{ traveler_id: "trav-k", gaps: [{ kind: "formality" }] }],
          { log: (m) => logs.push(m) }
        ),
      (err) => err && err.code === "SEED_PACKING_GAPS"
    )
    assert.match(logs[0], /gaps for traveler trav-k/)
  })

  it("logs gaps but does not throw when force-pack is set (edge)", () => {
    const logs = []
    assert.equal(
      rejectGappyDrafts(
        [{ traveler_id: "trav-j", gaps: [{ kind: "swim" }] }],
        { forcePack: true, log: (m) => logs.push(m) }
      ),
      true
    )
    assert.match(logs[0], /gaps for traveler trav-j/)
  })

  it("skips a gappy draft when that traveler is user_edited and force is off", () => {
    assert.equal(
      rejectGappyDrafts(
        [
          { traveler_id: "trav-k", gaps: [{ kind: "formality" }] },
          { traveler_id: "trav-j", gaps: [] },
        ],
        {
          existing: [{ traveler: "trav-k", user_edited: true }],
        }
      ),
      false
    )
    assert.throws(
      () =>
        rejectGappyDrafts(
          [
            { traveler_id: "trav-k", gaps: [{ kind: "formality" }] },
            { traveler_id: "trav-j", gaps: [{ kind: "swim" }] },
          ],
          {
            existing: [{ traveler: "trav-k", user_edited: true }],
          }
        ),
      (err) => err && err.code === "SEED_PACKING_GAPS"
    )
  })

  it("accepts empty drafts and empty gaps (boundary)", () => {
    assert.equal(rejectGappyDrafts([], {}), false)
    assert.equal(rejectGappyDrafts([{ traveler_id: "t", gaps: [] }], {}), false)
    assert.equal(rejectGappyDrafts(null, {}), false)
    assert.equal(rejectGappyDrafts([{ traveler_id: "t", gaps: null }]), false)
    assert.equal(rejectGappyDrafts([{ traveler_id: "t" }]), false)
    assert.equal(rejectGappyDrafts([{ traveler_id: "t", gaps: "nope" }]), false)
  })

  it("uses console.error when opts.log is omitted (edge)", () => {
    const orig = console.error
    const logs = []
    console.error = (m) => logs.push(m)
    try {
      assert.equal(
        rejectGappyDrafts(
          [{ traveler_id: "t", gaps: [{ kind: "swim" }] }],
          { forcePack: true }
        ),
        true
      )
      assert.match(logs[0], /gaps for traveler t/)
    } finally {
      console.error = orig
    }
  })
})

describe("ops-brief07-packing", () => {
  it("fails closed when stored packing_plans still have gaps", async () => {
    const src = await readFile(
      join(root, "tools/ops-brief07-packing.ps1"),
      "utf8"
    )
    assert.match(src, /@\(\$p\.gaps\)\.Count/)
    assert.match(src, /force-pack|forcePack|has gaps/)
    assert.match(src, /Clint/)
    assert.match(src, /getOne|covers_occasion_ids|cover id/)
  })
})

describe("upsertPackingPlans skip merge", () => {
  it("skips merge when user_edited is set and forcePack is off", async () => {
    const src = await readFile(join(root, "tools/escape-packing.mjs"), "utf8")
    const skipAt = src.indexOf("matches[0].user_edited === true && !forcePack")
    const mergeAt = src.indexOf("packing.mergePackingPlan")
    assert.ok(skipAt > 0)
    assert.ok(mergeAt > skipAt)
  })
})
