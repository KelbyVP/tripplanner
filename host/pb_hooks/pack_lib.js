/// <reference path="../pb_data/types.d.ts" />
/**
 * The shapes the cash planner and the entry-rules library both had (TDD step
 * 2b.3, gap S18).
 * No database, no network, no clock.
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

module.exports = {
  requirePack: requirePack,
  caseFoldIndex: caseFoldIndex,
  lookupFolded: lookupFolded,
  truncate: truncate,
  makeNotice: makeNotice,
  cmpDate: cmpDate,
}
