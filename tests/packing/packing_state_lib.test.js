/**
 * Pure migrate / resolve / overlay rules for packing_item_states.
 */
import { describe, it, beforeEach } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const libPath = join(root, "pb/pb_hooks/packing_state_lib.js")

describe("packing_state_lib", () => {
  let lib

  beforeEach(() => {
    delete require.cache[require.resolve(libPath)]
    lib = require(libPath)
  })

  it("resolveState(null) is owned (expected)", () => {
    assert.equal(lib.resolveState(null), "owned")
    assert.equal(lib.resolveState(undefined), "owned")
    assert.equal(lib.resolveState({}), "owned")
    assert.equal(lib.resolveState({ state: "" }), "owned")
    assert.equal(lib.resolveState({ state: "nope" }), "owned")
  })

  it("resolveState returns a known state (expected)", () => {
    assert.equal(lib.resolveState({ state: "owned" }), "owned")
    assert.equal(lib.resolveState({ state: "to_buy" }), "to_buy")
    assert.equal(lib.resolveState({ state: "packed" }), "packed")
    assert.equal(lib.resolveState({ state: "worn" }), "worn")
  })

  it("migrate: one plan, packed, yields one copy (expected)", () => {
    const item = {
      id: "i1",
      scope: "sB",
      traveler: "trK",
      state: "packed",
    }
    const plans = [{ id: "p1", scope: "sB", traveler: "trK" }]
    const out = lib.planMigrateCopies(item, plans)
    assert.equal(out.fail, undefined)
    assert.equal(out.skip, undefined)
    assert.equal(out.copies.length, 1)
    assert.equal(out.copies[0].state, "packed")
    assert.equal(out.copies[0].plan.id, "p1")
  })

  it("migrate: two plans, traveler set, packed, yields two copies (expected)", () => {
    const item = {
      id: "i1",
      scope: "sB",
      traveler: "trK",
      state: "packed",
    }
    const plans = [
      { id: "pA", scope: "sB", traveler: "trK" },
      { id: "pB", scope: "sB", traveler: "trK" },
      { id: "pJ", scope: "sB", traveler: "trJ" },
    ]
    const out = lib.planMigrateCopies(item, plans)
    assert.deepEqual(
      out.copies.map((c) => c.plan.id).sort(),
      ["pA", "pB"]
    )
  })

  it("migrate: no plan, owned, skips (edge)", () => {
    const out = lib.planMigrateCopies(
      { id: "i1", scope: "sB", traveler: "trK", state: "owned" },
      []
    )
    assert.equal(out.skip, true)
    assert.equal(out.fail, undefined)
    assert.equal(out.itemId, "i1")
  })

  it("migrate: no plan, to_buy, fails (error)", () => {
    const out = lib.planMigrateCopies(
      { id: "i2", scope: "sB", traveler: "trK", state: "to_buy" },
      []
    )
    assert.equal(out.fail, true)
    assert.equal(out.itemId, "i2")
  })

  it("migrate: no plan, packed, fails (error)", () => {
    const out = lib.planMigrateCopies(
      { id: "i3", scope: "sB", traveler: "trK", state: "packed" },
      [{ id: "pX", scope: "sOther", traveler: "trK" }]
    )
    assert.equal(out.fail, true)
    assert.equal(out.itemId, "i3")
  })

  it("migrate: unowned plus two plans, worn, fails (error)", () => {
    const out = lib.planMigrateCopies(
      { id: "i4", scope: "sB", traveler: "", state: "worn" },
      [
        { id: "pK", scope: "sB", traveler: "trK" },
        { id: "pJ", scope: "sB", traveler: "trJ" },
      ]
    )
    assert.equal(out.fail, true)
    assert.equal(out.itemId, "i4")
    assert.ok(Array.isArray(out.planIds))
    assert.deepEqual(out.planIds.slice().sort(), ["pJ", "pK"])
  })

  it("migrate: empty state skips (edge)", () => {
    const out = lib.planMigrateCopies(
      { id: "i5", scope: "sB", traveler: "trK", state: "" },
      [{ id: "p1", scope: "sB", traveler: "trK" }]
    )
    assert.equal(out.skip, true)
    assert.equal(out.copies, undefined)
  })

  it("migrate: unowned owned plus two plans skips (edge)", () => {
    const out = lib.planMigrateCopies(
      { id: "i6", scope: "sB", traveler: "", state: "owned" },
      [
        { id: "pK", scope: "sB", traveler: "trK" },
        { id: "pJ", scope: "sB", traveler: "trJ" },
      ]
    )
    assert.equal(out.skip, true)
    assert.equal(out.fail, undefined)
  })

  it("migrateCreatePayload always has scope and created_by (expected)", () => {
    const item = { id: "i1", created_by: "u1", scope: "sWrong" }
    const plan = { id: "p1", scope: "sB", traveler: "trK" }
    const payload = lib.migrateCreatePayload(
      { state: "packed", plan, item },
      plan,
      item
    )
    assert.equal(payload.packing_plan, "p1")
    assert.equal(payload.item, "i1")
    assert.equal(payload.state, "packed")
    assert.equal(payload.scope, "sB")
    assert.equal(payload.created_by, "u1")
  })

  it("hasExistingPair is true for a stored pair (edge)", () => {
    assert.equal(
      lib.hasExistingPair(
        [{ packing_plan: "p1", item: "i1", state: "owned" }],
        "p1",
        "i1"
      ),
      true
    )
    assert.equal(
      lib.hasExistingPair(
        [{ packing_plan: "p1", item: "i1" }],
        "p1",
        "i2"
      ),
      false
    )
    assert.equal(lib.hasExistingPair([], "p1", "i1"), false)
    assert.equal(lib.hasExistingPair(null, "p1", "i1"), false)
  })

  it("overlayItemStates with no rows sets every item to owned (expected)", () => {
    const items = [
      { id: "i1", traveler: "trK", name: "shirt" },
      { id: "i2", traveler: "trJ", name: "dress" },
    ]
    const out = lib.overlayItemStates(items, [], [])
    assert.equal(out[0].state, "owned")
    assert.equal(out[1].state, "owned")
    assert.equal(items[0].state, undefined)
  })

  it("collapse: item with traveler A gets A's state; shared item stays owned (expected)", () => {
    const items = [
      { id: "i1", traveler: "trK", name: "shirt" },
      { id: "i1-shared", traveler: "", name: "adapter" },
    ]
    const plans = [
      { id: "pK", traveler: "trK" },
      { id: "pJ", traveler: "trJ" },
    ]
    const stateRows = [
      { packing_plan: "pK", item: "i1", state: "packed" },
      { packing_plan: "pJ", item: "i1", state: "worn" },
      { packing_plan: "pK", item: "i1-shared", state: "to_buy" },
      { packing_plan: "pJ", item: "i1-shared", state: "packed" },
    ]
    const out = lib.overlayItemStates(items, stateRows, plans)
    assert.equal(out[0].state, "packed")
    assert.equal(out[1].state, "owned")
  })

  it("overlay defaults missing stateRows and plans to empty (expected)", () => {
    const out = lib.overlayItemStates([{ id: "i1", traveler: "trK" }])
    assert.equal(out[0].state, "owned")
    assert.deepEqual(lib.overlayItemStates(null), [])
  })

  it("asId and fieldOf cover object and get() edges", () => {
    assert.equal(lib.asId({ foo: 1 }), "")
    assert.equal(lib.asId({ id: "x" }), "x")
    assert.equal(
      lib.resolveState({
        get(name) {
          return name === "state" ? "to_buy" : ""
        },
      }),
      "to_buy"
    )
    const recItem = {
      get(name) {
        return { id: "i8", scope: "sB", traveler: "trK", state: "packed" }[name]
      },
    }
    const recPlan = {
      get(name) {
        return { id: "p8", scope: "sB", traveler: "trK" }[name]
      },
    }
    const copied = lib.planMigrateCopies(recItem, [recPlan])
    assert.equal(copied.copies.length, 1)
    assert.equal(copied.copies[0].state, "packed")
    assert.deepEqual(lib.matchPlansForItem({ scope: "sB" }, null), [])
    assert.equal(lib.hasExistingPair([{ packing_plan: "", item: "i1" }], "", "i1"), false)
    const skippedPlan = lib.overlayItemStates(
      [{ id: "i1", traveler: "trK" }],
      [{ packing_plan: "pMissing", item: "i1", state: "packed" }],
      [{ id: "pOther", traveler: "trJ" }]
    )
    assert.equal(skippedPlan[0].state, "owned")
    assert.equal(
      lib.resolveState({
        get() {
          return null
        },
      }),
      "owned"
    )
    assert.equal(
      lib.resolveState({
        get() {
          return undefined
        },
      }),
      "owned"
    )
    assert.equal(lib.asId(""), "")
    assert.equal(lib.hasExistingPair([{ packing_plan: "p1", item: "i1" }], "p1", ""), false)
    assert.deepEqual(lib.overlayItemStates(undefined), [])
    const getOnly = {
      get(name) {
        if (name === "id") return "i11"
        if (name === "traveler") return "trK"
        return ""
      },
    }
    assert.equal(lib.overlayItemStates([getOnly], [], [])[0].state, "owned")
    const emptyGet = {
      get() {
        return ""
      },
      id: "i9",
      traveler: "trK",
    }
    const throwingGet = {
      get() {
        throw new Error("no field")
      },
      id: "i10",
      traveler: "trK",
      state: "worn",
    }
    assert.equal(lib.resolveState(throwingGet), "worn")
    const out = lib.overlayItemStates([emptyGet, throwingGet], [], [])
    assert.equal(out[0].state, "owned")
    assert.equal(out[1].state, "owned")
  })

  it("overlay keys PocketBase-shaped ids with asId (edge)", () => {
    const items = [
      {
        get(name) {
          if (name === "id") return "i1"
          if (name === "traveler") return { id: "trK" }
          return ""
        },
        id: "i1",
        traveler: { id: "trK" },
      },
    ]
    const plans = [{ id: "pK", traveler: { id: "trK" } }]
    const stateRows = [
      { packing_plan: { id: "pK" }, item: { id: "i1" }, state: "worn" },
    ]
    const out = lib.overlayItemStates(items, stateRows, plans)
    assert.equal(out[0].state, "worn")
  })
})
