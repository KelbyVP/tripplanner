/**
 * packing_item_states is T1. Grain is (packing_plan, item).
 * Each trip reads its own state. items has no state field.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readdirSync, readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  hasPb,
  authAdmin,
  authUser,
  createUser,
  createScope,
  createTrip,
  makeStamp,
  errStatus,
  errText,
} from "../support/harness.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const { RULES } = require(join(root, "pb/pb_hooks/collection_rules.js"))
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))

const password = "TestPass-PackingItemStates-2026!"

const RULE_KEYS = [
  "listRule",
  "viewRule",
  "createRule",
  "updateRule",
  "deleteRule",
]

function fieldByName(col, name) {
  return (col.fields || []).find((f) => f.name === name) || null
}

function sameRule(live, expected) {
  const closed = (v) => v == null || v === ""
  if (closed(expected)) return closed(live)
  return live === expected
}

function migrationTemplates() {
  const dir = join(root, "pb/pb_migrations")
  const rows = new Map()
  for (const file of readdirSync(dir).sort()) {
    if (!file.endsWith(".js")) continue
    const text = readFileSync(join(dir, file), "utf8")
    const re =
      /^\s*(?:const \w+ = )?define\(app, users, scopes, "([a-z_]+)", "(T\d)"/gm
    let m
    while ((m = re.exec(text))) rows.set(m[1], m[2])
  }
  return rows
}

function contractTemplate(name) {
  const section =
    readFileSync(join(root, "docs/access-control-contract.md"), "utf8").split(
      "## 5. Collection inventory"
    )[1] || ""
  const until = section.split("## 6.")[0] || section
  const re = /^\|\s*`([a-z_]+)`\s*\|\s*([^|]+?)\s*\|/gm
  let m
  while ((m = re.exec(until))) {
    if (m[1] === name) return m[2].trim()
  }
  return null
}

function relationId(value) {
  if (value == null || value === "") return null
  if (typeof value === "string") return value
  return value.id || null
}

function indexList(col) {
  const raw = col && col.indexes
  if (Array.isArray(raw)) return raw
  return []
}

describe("packing_item_states inventory", () => {
  it("define() ships packing_item_states as T1", () => {
    assert.equal(migrationTemplates().get("packing_item_states"), "T1")
  })

  it("contract §5 names T1", () => {
    assert.equal(contractTemplate("packing_item_states"), "T1")
  })

  it("PARENT_OF copies scope from packing_plan", () => {
    assert.deepEqual(catalog.PARENT_OF.packing_item_states, {
      field: "packing_plan",
      collection: "packing_plans",
    })
  })

  it("AFTER_WRITE names assertPackingItemStateRefsExist", () => {
    assert.equal(
      catalog.AFTER_WRITE.packing_item_states,
      "assertPackingItemStateRefsExist"
    )
  })

  it("EXPORT_OF class is scoped-only", () => {
    assert.equal(catalog.EXPORT_OF.packing_item_states, "scoped-only")
  })

  it("is absent from ARTWORK_OF, CAPTION_OF, and TRYON_OF", () => {
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.ARTWORK_OF, "packing_item_states"),
      false
    )
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.CAPTION_OF, "packing_item_states"),
      false
    )
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.TRYON_OF, "packing_item_states"),
      false
    )
  })
})

describe("packing_item_states live schema", { skip: !hasPb }, () => {
  let states
  let items

  before(async () => {
    const pb = await authAdmin()
    const cols = await pb.collections.getFullList()
    states = cols.find((c) => c.name === "packing_item_states")
    items = cols.find((c) => c.name === "items")
  })

  it("exists and its list/view/create/update/delete rules match RULES.T1", () => {
    assert.ok(states, "packing_item_states collection missing")
    assert.ok(RULES.T1, "RULES.T1 missing")
    for (const key of RULE_KEYS) {
      assert.equal(
        sameRule(states[key], RULES.T1[key]),
        true,
        key +
          " live " +
          JSON.stringify(states[key]) +
          " != " +
          JSON.stringify(RULES.T1[key])
      )
    }
    assert.ok(fieldByName(states, "scope"), "scope missing")
    assert.ok(fieldByName(states, "created_by"), "created_by missing")
  })

  it("carries packing_plan, item, and required state", () => {
    assert.ok(states, "packing_item_states collection missing")
    const plan = fieldByName(states, "packing_plan")
    assert.ok(plan, "packing_plan missing")
    assert.equal(plan.type, "relation")
    assert.equal(!!plan.required, true)

    const item = fieldByName(states, "item")
    assert.ok(item, "item missing")
    assert.equal(item.type, "relation")
    assert.equal(!!item.required, true)

    const state = fieldByName(states, "state")
    assert.ok(state, "state missing")
    assert.equal(state.type, "select")
    assert.equal(!!state.required, true)
    const values = state.values || state.options?.values || []
    for (const want of ["owned", "to_buy", "packed", "worn"]) {
      assert.ok(values.includes(want), "state values missing " + want)
    }
  })

  it("ships a unique index on (packing_plan, item)", () => {
    assert.ok(states, "packing_item_states collection missing")
    const indexes = indexList(states)
    const hit = indexes.find(
      (ix) =>
        /unique/i.test(String(ix)) &&
        /packing_plan/i.test(String(ix)) &&
        /item/i.test(String(ix))
    )
    assert.ok(
      hit,
      "unique (packing_plan, item) missing from " + JSON.stringify(indexes)
    )
  })

  it("items has no state field", () => {
    assert.ok(items, "items collection missing")
    assert.equal(fieldByName(items, "state"), null)
  })
})

describe("packing_item_states two-trip Then-cell", { skip: !hasPb, concurrency: false }, () => {
  let admin
  let owner
  let member
  let clint
  let scope
  let otherScope
  let traveler
  let otherTraveler
  let tripA
  let tripB
  let item
  let stampItem
  let otherItem
  let otherTravelerItem
  let planA
  let planB
  let otherPlan
  let rowA
  let rowB

  before(async () => {
    admin = await authAdmin()
    const stamp = makeStamp()
    owner = await createUser(admin, {
      email: `pis-owner-${stamp}@tripplanner.test`,
      password,
      displayName: "PIS Owner",
    })
    member = await createUser(admin, {
      email: `pis-mem-${stamp}@tripplanner.test`,
      password,
      displayName: "PIS Member",
    })
    clint = await createUser(admin, {
      email: `pis-clint-${stamp}@tripplanner.test`,
      password,
      displayName: "PIS Clint",
    })
    const otherOwner = await createUser(admin, {
      email: `pis-other-${stamp}@tripplanner.test`,
      password,
      displayName: "PIS Other",
    })
    scope = await createScope(admin, {
      label: `pis-scope-${stamp}`,
      members: [owner.id, member.id],
      editors: [owner.id],
      owners: [owner.id],
    })
    otherScope = await createScope(admin, {
      label: `pis-other-${stamp}`,
      members: [otherOwner.id, owner.id],
      editors: [otherOwner.id, owner.id],
      owners: [otherOwner.id],
    })
    tripA = await createTrip(admin, {
      scope: scope.id,
      created_by: owner.id,
      type: "cruise",
      name: `pis-trip-a-${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    tripB = await createTrip(admin, {
      scope: scope.id,
      created_by: owner.id,
      type: "cruise",
      name: `pis-trip-b-${stamp}`,
      start: "2026-11-01",
      end: "2026-11-10",
    })
    traveler = await admin.collection("travelers").create({
      scope: scope.id,
      created_by: owner.id,
      user: owner.id,
    })
    otherTraveler = await admin.collection("travelers").create({
      scope: scope.id,
      created_by: owner.id,
      user: member.id,
    })
    item = await admin.collection("items").create({
      scope: scope.id,
      created_by: owner.id,
      traveler: traveler.id,
      category: "shirt",
      name: "PIS navy shirt " + stamp,
    })
    stampItem = await admin.collection("items").create({
      scope: scope.id,
      created_by: owner.id,
      traveler: traveler.id,
      category: "shirt",
      name: "PIS stamp shirt " + stamp,
    })
    otherItem = await admin.collection("items").create({
      scope: otherScope.id,
      created_by: otherOwner.id,
      category: "shirt",
      name: "PIS other shirt " + stamp,
    })
    otherTravelerItem = await admin.collection("items").create({
      scope: scope.id,
      created_by: owner.id,
      traveler: otherTraveler.id,
      category: "shirt",
      name: "PIS member shirt " + stamp,
    })
    planA = await admin.collection("packing_plans").create({
      scope: scope.id,
      created_by: owner.id,
      trip: tripA.id,
      traveler: traveler.id,
      status: "draft",
      user_edited: false,
    })
    planB = await admin.collection("packing_plans").create({
      scope: scope.id,
      created_by: owner.id,
      trip: tripB.id,
      traveler: traveler.id,
      status: "draft",
      user_edited: false,
    })
    const otherTrip = await createTrip(admin, {
      scope: otherScope.id,
      created_by: otherOwner.id,
      type: "cruise",
      name: `pis-other-trip-${stamp}`,
      start: "2026-12-01",
      end: "2026-12-08",
    })
    const otherScopeTraveler = await admin.collection("travelers").create({
      scope: otherScope.id,
      created_by: otherOwner.id,
      user: otherOwner.id,
    })
    otherPlan = await admin.collection("packing_plans").create({
      scope: otherScope.id,
      created_by: otherOwner.id,
      trip: otherTrip.id,
      traveler: otherScopeTraveler.id,
      status: "draft",
    })
  })

  it("writes packed on trip A and owned on trip B; each trip reads its own state", async () => {
    const pb = await authUser(owner.email, password)
    rowA = await pb.collection("packing_item_states").create({
      packing_plan: planA.id,
      item: item.id,
      state: "packed",
      scope: scope.id,
    })
    rowB = await pb.collection("packing_item_states").create({
      packing_plan: planB.id,
      item: item.id,
      state: "owned",
      scope: scope.id,
    })
    const listedA = await pb.collection("packing_item_states").getFullList({
      filter: pb.filter("packing_plan = {:p}", { p: planA.id }),
    })
    const listedB = await pb.collection("packing_item_states").getFullList({
      filter: pb.filter("packing_plan = {:p}", { p: planB.id }),
    })
    assert.equal(listedA.length, 1)
    assert.equal(listedA[0].state, "packed")
    assert.equal(listedB.length, 1)
    assert.equal(listedB[0].state, "owned")
    assert.equal(relationId(listedA[0].item), item.id)
    assert.equal(relationId(listedB[0].item), item.id)
  })

  it("refuses a second row for the same plan and item (edge)", async () => {
    const pb = await authUser(owner.email, password)
    await assert.rejects(
      () =>
        pb.collection("packing_item_states").create({
          packing_plan: planA.id,
          item: item.id,
          state: "worn",
          scope: scope.id,
        }),
      (err) => {
        const s = errStatus(err)
        assert.equal(s, 400, "duplicate expected 400, got " + s + " " + errText(err))
        return true
      }
    )
  })

  it("lists nothing for Clint and getOne of a B id is 404 (expected)", async () => {
    const pb = await authUser(clint.email, password)
    const listed = await pb.collection("packing_item_states").getFullList()
    assert.equal(listed.length, 0)
    await assert.rejects(
      () => pb.collection("packing_item_states").getOne(rowA.id),
      (err) => {
        const s = errStatus(err)
        assert.equal(s, 404, "Clint getOne expected 404, got " + s)
        return true
      }
    )
  })

  it("refuses a write from a member who is not an editor (error)", async () => {
    const pb = await authUser(member.email, password)
    await assert.rejects(
      () =>
        pb.collection("packing_item_states").create({
          packing_plan: planB.id,
          item: stampItem.id,
          state: "packed",
          scope: scope.id,
        }),
      (err) => {
        const s = errStatus(err)
        assert.ok(
          s === 403 || s === 400,
          "non-editor create expected 403/400, got " + s + " " + errText(err)
        )
        return true
      }
    )
    const listed = await admin.collection("packing_item_states").getFullList({
      filter: admin.filter("packing_plan = {:p} && item = {:i}", {
        p: planB.id,
        i: stampItem.id,
      }),
    })
    assert.equal(listed.length, 0, "non-editor must not persist a row")
  })

  it("PARENT_OF stamps the plan scope when the client sends none or a wrong one (expected)", async () => {
    const pb = await authUser(owner.email, password)
    const stamped = await pb.collection("packing_item_states").create({
      packing_plan: planA.id,
      item: stampItem.id,
      state: "worn",
      scope: otherScope.id,
    })
    assert.equal(relationId(stamped.scope), scope.id)
    await admin.collection("packing_item_states").delete(stamped.id)
  })

  it("AFTER_WRITE refuses a missing plan (error)", async () => {
    await assert.rejects(
      () =>
        admin.collection("packing_item_states").create({
          scope: scope.id,
          created_by: owner.id,
          packing_plan: "nopkxxxxxxxxxx",
          item: item.id,
          state: "packed",
        }),
      (err) => {
        const s = errStatus(err)
        assert.equal(s, 400, "missing plan expected 400, got " + s)
        assert.match(errText(err), /packing_plan/)
        return true
      }
    )
  })

  it("AFTER_WRITE refuses a missing item (error)", async () => {
    await assert.rejects(
      () =>
        admin.collection("packing_item_states").create({
          scope: scope.id,
          created_by: owner.id,
          packing_plan: planA.id,
          item: "noitxxxxxxxxxx",
          state: "packed",
        }),
      (err) => {
        const s = errStatus(err)
        assert.equal(s, 400, "missing item expected 400, got " + s)
        assert.match(errText(err), /item/)
        return true
      }
    )
  })

  it("AFTER_WRITE refuses an item whose scope does not match the plan (error)", async () => {
    await assert.rejects(
      () =>
        admin.collection("packing_item_states").create({
          scope: scope.id,
          created_by: owner.id,
          packing_plan: otherPlan.id,
          item: item.id,
          state: "packed",
        }),
      (err) => {
        const s = errStatus(err)
        assert.equal(s, 400, "scope mismatch expected 400, got " + s)
        return true
      }
    )
  })

  it("AFTER_WRITE refuses an item whose traveler does not match the plan (error)", async () => {
    await assert.rejects(
      () =>
        admin.collection("packing_item_states").create({
          scope: scope.id,
          created_by: owner.id,
          packing_plan: planA.id,
          item: otherTravelerItem.id,
          state: "packed",
        }),
      (err) => {
        const s = errStatus(err)
        assert.equal(s, 400, "traveler mismatch expected 400, got " + s)
        return true
      }
    )
  })

  it("check-off does not set packing_plans.user_edited (expected)", async () => {
    const before = await admin.collection("packing_plans").getOne(planA.id)
    assert.equal(!!before.user_edited, false)
    const pb = await authUser(owner.email, password)
    const listed = await pb.collection("packing_item_states").getFullList({
      filter: pb.filter("packing_plan = {:p}", { p: planA.id }),
    })
    assert.ok(listed.length >= 1, "Then-cell must have written plan A first")
    const after = await admin.collection("packing_plans").getOne(planA.id)
    assert.equal(!!after.user_edited, false)
    assert.equal(after.notes, before.notes)
  })
})
