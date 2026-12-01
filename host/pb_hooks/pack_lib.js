/// <reference path="../pb_data/types.d.ts" />
/**
 * Packing item states, plus the re-exports of the generic helpers that
 * used to live in this file.
 *
 * The helpers moved to host/pb_hooks/shared/ so a pack loader, a notice,
 * a truncation, and a record reader each have one home. Callers that
 * already require pack_lib.js keep working: the exports are the same
 * function objects.
 */
var load = require("./shared/pack_load_lib.js")
var text = require("./shared/text_lib.js")
var notice = require("./shared/notice_lib.js")
var dates = require("./shared/date_lib.js")
var record = require("./shared/record_lib.js")

/**
 * The per-trip packing states (TDD step 1.20, gap S12).
 *
 * These were `items.state`, a select column that said ONE thing for every trip:
 * an item packed for the Escape read as packed for the next trip too. Migration
 * 020 drops the column and `packing_plans.item_states` carries the answer at
 * the grain that owns it, (trip, scope, traveler).
 *
 * This list is the one home for the four values. There is no twinned
 * vocabulary pack entry, because a pack entry is twinned AGAINST a select
 * column and there is no longer a select column to twin it against.
 */
var PACKING_ITEM_STATES = ["owned", "to_buy", "packed", "worn"]

/**
 * Why a `packing_plans.item_states` map may not be saved. Empty is the pass.
 * Pure; after_write_lib.assertPackingItemStates turns the list into the 400.
 */
function decideItemStates(values) {
  var v = values && typeof values === "object" ? values : {}
  var map = record.normalizeJson(v.item_states)
  if (map == null) return []
  if (typeof map !== "object" || Array.isArray(map)) {
    return ["packing_plans.item_states must be an object of item id to state"]
  }
  var errors = []
  var keys = Object.keys(map)
  for (var i = 0; i < keys.length; i++) {
    var state = String(map[keys[i]])
    if (PACKING_ITEM_STATES.indexOf(state) < 0) {
      errors.push(
        "packing_plans.item_states." + keys[i] + " is '" + state +
          "', not one of " + PACKING_ITEM_STATES.join(", ")
      )
    }
  }
  return errors
}

module.exports = {
  normalizeJson: record.normalizeJson,
  recordValue: record.recordValue,
  isJsonField: record.isJsonField,
  collectionFieldNames: record.collectionFieldNames,
  PACKING_ITEM_STATES: PACKING_ITEM_STATES,
  decideItemStates: decideItemStates,
  requirePack: load.requirePack,
  caseFoldIndex: load.caseFoldIndex,
  lookupFolded: load.lookupFolded,
  truncate: text.truncate,
  makeNotice: notice.makeNotice,
  cmpDate: dates.cmpDate,
  DETAIL_LIMIT: text.DETAIL_LIMIT,
}
