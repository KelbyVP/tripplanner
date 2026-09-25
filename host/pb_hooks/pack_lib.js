/// <reference path="../pb_data/types.d.ts" />
/**
 * The shapes the cash planner and the entry-rules library both had (TDD step
 * 2b.3, gap S18).
 * No database, no network, no clock. `recordValue` reads a live record's own
 * field, which is a value read and not a query.
 *
 * S18 read: "`cash_planner_lib.js` and `entry_rules_lib.js` are the same
 * program twice", and listed the pieces - a pack-loading validator, a country
 * map with a case-fold index, a `normalize*` over it, a 1000-character
 * truncation, and a `cmpDate` byte-identical in two more files. Each copy was
 * small enough to sit under the jscpd floor and large enough to drift, which is
 * how a shape stays duplicated with a duplication gate running.
 *
 * Each function here is the one home for one of those shapes. The callers keep
 * their own names and their own error text: what is shared is the shape, not
 * the vocabulary, and a message that named the wrong library would be worse
 * than the copy was.
 */

/**
 * Throw unless the pack is an object carrying every key the caller needs.
 *
 * `name` is the caller's own function name, so the message still reads
 * "loadCashPack: countries object required" rather than naming this file.
 */
function requirePack(pack, spec) {
  var name = (spec && spec.name) || "loadPack"
  if (!pack || typeof pack !== "object") {
    throw new Error(name + ": pack object required")
  }
  if (!pack.pack_version) {
    throw new Error(name + ": pack_version required")
  }
  var arrays = (spec && spec.arrays) || []
  var i
  for (i = 0; i < arrays.length; i++) {
    if (!Array.isArray(pack[arrays[i]])) {
      throw new Error(name + ": " + arrays[i] + " array required")
    }
  }
  var objects = (spec && spec.objects) || []
  for (i = 0; i < objects.length; i++) {
    var value = pack[objects[i]]
    // An array IS an object to typeof, and a keyed table that arrived as a
    // list would then pass and read back empty on every lookup.
    if (!value || typeof value !== "object" || Array.isArray(value)) {
      throw new Error(name + ": " + objects[i] + " object required")
    }
  }
  var numbers = (spec && spec.numbers) || []
  for (i = 0; i < numbers.length; i++) {
    var n = pack[numbers[i]]
    if (n == null || typeof n !== "number" || !isFinite(n)) {
      throw new Error(name + ": " + numbers[i] + " number required")
    }
  }
  return pack
}

/** Lowercased keys of a map, for a case-insensitive lookup. */
function caseFoldIndex(map) {
  var index = {}
  var keys = Object.keys(map || {})
  for (var i = 0; i < keys.length; i++) {
    index[keys[i].toLowerCase()] = map[keys[i]]
  }
  return index
}

/**
 * Look a value up in a map, exactly first and then case-folded.
 *
 * `missing` is what a miss answers with, because the two callers disagree on
 * that and the disagreement is real: an unknown entry country is "" (no
 * regime), and an unknown cash country is "" too, but a caller that wanted a
 * canonical key back would want the trimmed input.
 */
function lookupFolded(value, map, missing) {
  var s = value == null ? "" : String(value).trim()
  if (!s) return missing
  if (Object.prototype.hasOwnProperty.call(map, s)) return map[s]
  var index = caseFoldIndex(map)
  var lower = s.toLowerCase()
  if (Object.prototype.hasOwnProperty.call(index, lower)) return index[lower]
  return missing
}

/**
 * Cut a prompt detail to the column width.
 *
 * Two shapes were in the tree and both are kept, because the difference is
 * visible to a reader: the entry library cut hard at the limit, and the cash
 * and packing libraries cut at limit-3 and appended an ellipsis so a truncated
 * sentence reads as truncated. `ellipsis` picks which.
 */
function truncate(text, limit, ellipsis) {
  var s = text == null ? "" : String(text)
  if (s.length <= limit) return s
  if (!ellipsis) return s.slice(0, limit)
  return s.slice(0, limit - ellipsis.length) + ellipsis
}

/**
 * The one declared shape of a notice (gap S18).
 *
 * Nine notice literals sat in four libraries, each spelling the same keys in
 * its own order, and nothing said what a notice must carry. Every one of them
 * feeds `reminders_lib.noticeToTaskFields`, which reads `remediation_days` and
 * `buffer_days` as numbers and defaults them - so a literal that omitted one
 * looked deliberate and was not.
 *
 * The three keys below are required because a notice without them cannot
 * become a task: `concern_key` is the unique key the upsert keys on, `title` is
 * what a person reads, and `module` is which screen it belongs to. Everything
 * else the caller supplies is carried through untouched.
 */
function makeNotice(fields) {
  var f = fields || {}
  var missing = []
  var required = ["concern_key", "title", "module"]
  for (var i = 0; i < required.length; i++) {
    if (!f[required[i]]) missing.push(required[i])
  }
  if (missing.length) {
    throw new Error("makeNotice: notice needs " + missing.join(", "))
  }
  var out = {}
  var keys = Object.keys(f)
  for (var k = 0; k < keys.length; k++) out[keys[k]] = f[keys[k]]
  if (out.remediation_days == null) out.remediation_days = 0
  if (out.buffer_days == null) out.buffer_days = 0
  return out
}

/** ISO date compare. -1, 0, 1. Empty sorts before any date. */
function cmpDate(a, b) {
  if (a < b) return -1
  if (a > b) return 1
  return 0
}

/**
 * A stored json column, as a plain object, or null when there is nothing there.
 *
 * PocketBase hands a json column back in more than one shape depending on the
 * path: a plain object, the JSON text, or the raw bytes as an array. An UNSET
 * column is any of the empty ones.
 *
 * It lives here rather than beside either caller because two of them appeared
 * within one change - `packing_plans.item_states` and `conflicts.versions` -
 * and both got it wrong the same way, reading a stored list as "not an object"
 * and refusing rows the seed had always written. A third json column will
 * arrive; it reads from here.
 */
function normalizeJson(value) {
  if (value == null || value === "") return null
  if (typeof value === "string") {
    var text = value.trim()
    if (!text || text === "null") return null
    try {
      return JSON.parse(text)
    } catch (err) {
      return value
    }
  }
  if (Array.isArray(value)) {
    if (!value.length) return null
    var chars = ""
    for (var i = 0; i < value.length; i++) {
      if (typeof value[i] !== "number") return value
      chars += String.fromCharCode(value[i])
    }
    try {
      return JSON.parse(chars)
    } catch (err) {
      return value
    }
  }
  return value
}

/**
 * The plain value of one field of a LIVE record. The one reader.
 *
 * Measured on PocketBase 0.39.5, not assumed: the JSVM is handed the BYTES of
 * a json column's text, and `Array.isArray` answers true for them. So
 * `documents.watch_rule` written as `[180, 90, 30]` reads back as
 * `[91, 49, 56, ...]`, and a caller that looks at the value is reading
 * character codes. That is not a corner case - it silently gave the reminder
 * engine eight offsets on wrong dates for a document that named three, and it
 * made a contest on `packing_plans.item_states` impossible to settle.
 *
 * The type comes from the record's own collection, never from sniffing the
 * value: normalizing a TEXT column would parse the label "42" into the number
 * 42 and make an equal value compare unequal - the same defect, one column
 * over. A stand-in record with no live collection normalizes nothing, which is
 * right: it holds plain values already.
 *
 * `host/tests/schema/stored_json.test.js` sweeps `host/pb_hooks` for any other
 * reader and fails the gate on one.
 */
function recordValue(record, field) {
  if (!record || typeof record.get !== "function") return undefined
  var value = record.get(field)
  return isJsonField(record, field) ? normalizeJson(value) : value
}

/** Is `field` declared json on the record's own collection? */
function isJsonField(record, field) {
  try {
    var rules = require("./collection_rules.js")
    var collection = record.collection()
    return rules.fieldType(collection.fields.getByName(field)) === "json"
  } catch (err) {
    return false
  }
}

/**
 * The names of the fields a collection declares, in declaration order.
 *
 * `fields.get(i)` does not exist on the live `FieldsList` (collection_rules
 * measured that), but indexing the list and reading `fields[i].name` does -
 * the same reading `after_write_lib.collectionFieldNames` has made against the
 * live JSVM on every boot and every save since it shipped. This is that shape
 * named once, so the second reader of it delegates instead of copying.
 *
 * A stand-in collection with no fields list answers [], and a caller that
 * projects a row with it answers a row with no values - which is the honest
 * answer for a collection it cannot read the shape of.
 */
function collectionFieldNames(col) {
  if (!col) return []
  if (Array.isArray(col.fieldNames)) return col.fieldNames.slice()
  var names = []
  var fields = col.fields
  var n = fields && fields.length
  if (!n) return names
  for (var i = 0; i < n; i++) {
    var name = fields[i] && fields[i].name
    if (name) names.push(name)
  }
  return names
}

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
  var map = normalizeJson(v.item_states)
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
  normalizeJson: normalizeJson,
  recordValue: recordValue,
  isJsonField: isJsonField,
  collectionFieldNames: collectionFieldNames,
  PACKING_ITEM_STATES: PACKING_ITEM_STATES,
  decideItemStates: decideItemStates,
  requirePack: requirePack,
  caseFoldIndex: caseFoldIndex,
  lookupFolded: lookupFolded,
  truncate: truncate,
  makeNotice: makeNotice,
  cmpDate: cmpDate,
}
