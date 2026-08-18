/// <reference path="../pb_data/types.d.ts" />
/**
 * packing_item_states is T1. Grain is (packing_plan, item).
 * Copy live items.state onto matching plans, then drop the field.
 * Re-apply must not recreate; field ids stay on the existing collection.
 */

function loadAll(app, name) {
  var rows
  try {
    rows = app.findAllRecords(name)
  } catch (err) {
    rows = null
  }
  if (rows) return rows || []
  var out = []
  var offset = 0
  var page
  do {
    page = app.findRecordsByFilter(name, "id != ''", "", 500, offset)
    if (!page || !page.length) break
    for (var i = 0; i < page.length; i++) out.push(page[i])
    offset += page.length
  } while (page.length === 500)
  return out
}

function itemsHasState(col) {
  try {
    return !!col.fields.getByName("state")
  } catch (err) {
    return false
  }
}

function failMessage(fails) {
  var parts = []
  for (var i = 0; i < fails.length; i++) {
    var f = fails[i]
    var msg = String(f.itemId || "")
    if (f.planIds && f.planIds.length) msg += " plans " + f.planIds.join(",")
    parts.push(msg)
  }
  return (
    "025_packing_item_states: to_buy/packed/worn item has no matching plan: " +
    parts.join("; ")
  )
}

migrate((app) => {
  try {
    app.findCollectionByNameOrId("packing_item_states")
  } catch (err) {
    const { define, rel } = require(`${__hooks}/collection_rules.js`)
    const users = app.findCollectionByNameOrId("users")
    const scopes = app.findCollectionByNameOrId("scopes")
    const packingPlans = app.findCollectionByNameOrId("packing_plans")
    const itemsCol = app.findCollectionByNameOrId("items")
    define(app, users, scopes, "packing_item_states", "T1", [
      rel("packing_plan", packingPlans.id, { required: true, onDelete: "cascade" }),
      rel("item", itemsCol.id, { required: true, onDelete: "cascade" }),
      {
        type: "select",
        name: "state",
        required: true,
        maxSelect: 1,
        values: ["owned", "to_buy", "packed", "worn"],
      },
    ], {
      migration: "025",
      indexes: [
        "CREATE UNIQUE INDEX idx_packing_item_states_plan_item ON packing_item_states (packing_plan, item)",
      ],
    })
  }

  var itemsCol
  try {
    itemsCol = app.findCollectionByNameOrId("items")
  } catch (err) {
    return
  }
  if (!itemsHasState(itemsCol)) return

  var lib = require(`${__hooks}/packing_state_lib.js`)
  var items = loadAll(app, "items")
  var plans = loadAll(app, "packing_plans")
  var existing = []
  try {
    existing = loadAll(app, "packing_item_states")
  } catch (err) {
    existing = []
  }
  var col = app.findCollectionByNameOrId("packing_item_states")
  var fails = []
  for (var i = 0; i < items.length; i++) {
    var item = items[i]
    var decision = lib.planMigrateCopies(item, plans)
    if (decision.fail) {
      fails.push(decision)
      continue
    }
    if (decision.skip) {
      if (decision.reason === "owned-no-plan") {
        console.log(
          "025_packing_item_states skip owned with no plan: " + decision.itemId
        )
      }
      continue
    }
    var copies = decision.copies || []
    for (var c = 0; c < copies.length; c++) {
      var copy = copies[c]
      var payload = lib.migrateCreatePayload(copy, copy.plan, item)
      if (lib.hasExistingPair(existing, payload.packing_plan, payload.item)) {
        continue
      }
      var rec = new Record(col)
      rec.set("packing_plan", payload.packing_plan)
      rec.set("item", payload.item)
      rec.set("state", payload.state)
      rec.set("scope", payload.scope)
      rec.set("created_by", payload.created_by)
      app.save(rec)
      existing.push({
        packing_plan: payload.packing_plan,
        item: payload.item,
      })
    }
  }
  if (fails.length) {
    throw new Error(failMessage(fails))
  }

  itemsCol.fields.removeByName("state")
  app.save(itemsCol)
}, (app) => {
  try { app.delete(app.findCollectionByNameOrId("packing_item_states")) } catch (e) {}
})
