/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure resolve, migrate, and overlay rules for packing_item_states.
 * Missing row means owned. A to_buy/packed/worn item with no plan fails migrate.
 */

var STATES = { owned: true, to_buy: true, packed: true, worn: true }

function asId(val) {
  if (!val) return ""
  if (typeof val === "string") return val
  if (val.id) return String(val.id)
  return ""
}

function fieldOf(row, name) {
  if (!row) return undefined
  if (typeof row.get === "function") {
    try {
      var got = row.get(name)
      if (got !== undefined && got !== null && got !== "") return got
    } catch (err) {}
  }
  if (name === "id" && row.id) return row.id
  return row[name]
}

function resolveState(stateRow) {
  var s = stateRow && fieldOf(stateRow, "state")
  if (s && STATES[s]) return s
  return "owned"
}

function matchPlansForItem(item, plans) {
  var itemScope = asId(fieldOf(item, "scope"))
  var itemTrav = asId(fieldOf(item, "traveler"))
  var out = []
  var list = plans || []
  for (var i = 0; i < list.length; i++) {
    var plan = list[i]
    if (asId(fieldOf(plan, "scope")) !== itemScope) continue
    if (itemTrav && asId(fieldOf(plan, "traveler")) !== itemTrav) continue
    out.push(plan)
  }
  return out
}

function planMigrateCopies(item, plans) {
  var state = fieldOf(item, "state")
  if (!state) return { skip: true, reason: "empty" }
  var matches = matchPlansForItem(item, plans)
  var itemId = asId(fieldOf(item, "id"))
  var traveler = asId(fieldOf(item, "traveler"))
  if (matches.length === 0) {
    if (state === "owned") {
      return { skip: true, reason: "owned-no-plan", itemId: itemId }
    }
    return { fail: true, reason: "no-plan", itemId: itemId }
  }
  if (!traveler && matches.length >= 2) {
    var planIds = []
    for (var i = 0; i < matches.length; i++) {
      planIds.push(asId(fieldOf(matches[i], "id")))
    }
    if (state === "owned") {
      return { skip: true, reason: "unowned-multi-plan", itemId: itemId }
    }
    return {
      fail: true,
      reason: "unowned-multi-plan",
      itemId: itemId,
      planIds: planIds,
    }
  }
  var copies = []
  for (var j = 0; j < matches.length; j++) {
    copies.push({ plan: matches[j], item: item, state: state })
  }
  return { copies: copies }
}

function migrateCreatePayload(copy, plan, item) {
  return {
    packing_plan: asId(fieldOf(plan, "id")),
    item: asId(fieldOf(item, "id")),
    state: copy && copy.state,
    scope: asId(fieldOf(plan, "scope")),
    created_by: asId(fieldOf(item, "created_by")),
  }
}

function hasExistingPair(existingRows, planId, itemId) {
  var p = asId(planId)
  var i = asId(itemId)
  if (!p || !i) return false
  var rows = existingRows || []
  for (var n = 0; n < rows.length; n++) {
    if (
      asId(fieldOf(rows[n], "packing_plan")) === p &&
      asId(fieldOf(rows[n], "item")) === i
    ) {
      return true
    }
  }
  return false
}

function copyItem(item) {
  if (!item) return {}
  var out = {}
  for (var key in item) {
    if (!Object.prototype.hasOwnProperty.call(item, key)) continue
    if (typeof item[key] === "function") continue
    out[key] = item[key]
  }
  if (!out.id) out.id = fieldOf(item, "id")
  if (out.traveler == null) out.traveler = fieldOf(item, "traveler")
  return out
}

function overlayItemStates(items, stateRows, plans) {
  if (!items || !items.length) return []
  stateRows = stateRows || []
  plans = plans || []
  var planById = {}
  for (var i = 0; i < plans.length; i++) {
    var pid = asId(fieldOf(plans[i], "id"))
    if (pid) planById[pid] = plans[i]
  }
  var rowsByItem = {}
  for (var j = 0; j < stateRows.length; j++) {
    var itemId = asId(fieldOf(stateRows[j], "item"))
    if (!itemId) continue
    if (!rowsByItem[itemId]) rowsByItem[itemId] = []
    rowsByItem[itemId].push(stateRows[j])
  }
  var out = []
  for (var k = 0; k < items.length; k++) {
    var raw = items[k]
    var item = copyItem(raw)
    var id = asId(fieldOf(item, "id") || fieldOf(raw, "id"))
    var trav = asId(fieldOf(item, "traveler") || fieldOf(raw, "traveler"))
    if (!trav) {
      item.state = resolveState(null)
      out.push(item)
      continue
    }
    var chosen = null
    var candidates = rowsByItem[id] || []
    for (var r = 0; r < candidates.length; r++) {
      var sr = candidates[r]
      var planId = asId(fieldOf(sr, "packing_plan"))
      var plan = planById[planId]
      if (!plan) continue
      if (asId(fieldOf(plan, "traveler")) === trav) {
        chosen = sr
        break
      }
    }
    item.state = resolveState(chosen)
    out.push(item)
  }
  return out
}

module.exports = {
  STATES: STATES,
  asId: asId,
  resolveState: resolveState,
  matchPlansForItem: matchPlansForItem,
  planMigrateCopies: planMigrateCopies,
  migrateCreatePayload: migrateCreatePayload,
  hasExistingPair: hasExistingPair,
  overlayItemStates: overlayItemStates,
}
