/// <reference path="../../pb_data/types.d.ts" />
/**
 * The only part of the derivation pipeline that reads the database.
 *
 * Failure policy is per step, not per file, because the two steps want
 * opposite answers:
 *
 *   loadParent   fails OPEN when the catalog says onMissing "open". An
 *                occasion whose day has gone still enqueues; the prompt just
 *                omits the port.
 *   loadLiveRows fails CLOSED (gap C4). An empty list means "no live row"; a
 *                raise means the lookup failed. Returning [] for both read a
 *                database error as "no duplicate" and enqueued a second asset
 *                for a key that already had one.
 *
 * No console: the caller owns the log line and the tag that goes on it.
 */

var resolve = require("./resolve.js")

/**
 * The parent row named by spec.parent, or null. rel.onMissing "closed"
 * rethrows instead, for a subject whose parent facts are not optional.
 */
function loadParent(app, row, rel) {
  if (!rel) return null
  var parentId = resolve.asId(resolve.fieldValue(row, rel.field))
  if (!app || !parentId || typeof app.findRecordById !== "function") {
    if (rel.onMissing === "closed") {
      throw new Error("pipeline: " + rel.collection + " parent is unreachable")
    }
    return null
  }
  try {
    return app.findRecordById(rel.collection, parentId)
  } catch (err) {
    if (rel.onMissing === "closed") throw err
    return null
  }
}

/** Fold the named parent fields into the facts, skipping empty values. */
function mergeParent(target, parentRecord, fields) {
  var dest = target || {}
  if (!parentRecord || !Array.isArray(fields)) return dest
  for (var i = 0; i < fields.length; i++) {
    var name = fields[i]
    var value = resolve.coerceDate(resolve.fieldValue(parentRecord, name))
    if (value == null || value === "") continue
    dest[name] = value
  }
  return dest
}

/**
 * Every row of `collection` whose `field` names this value. The one list read
 * the trip-wide context needs: sibling days keyed on the trip, a day's
 * occasions keyed on the day.
 *
 * Failure policy is the caller's, declared per source in the catalog. Brief 09
 * needs both answers on one path: a failed sibling-day list must raise, because
 * a short list silently changes `days_in_trip` and the derived token without
 * moving anything a reader would notice; a failed occasion list may return
 * empty, because a caption with no occasion facts is still a caption.
 */
function loadRelated(app, collection, field, value, onMissing) {
  var open = onMissing === "open"
  if (!app || typeof app.findAllRecords !== "function") {
    if (open) return []
    throw new Error("pipeline: findAllRecords unavailable for " + collection)
  }
  var all
  try {
    all = app.findAllRecords(collection)
  } catch (err) {
    if (open) return []
    throw err
  }
  var wanted = String(value == null ? "" : value)
  var out = []
  for (var i = 0; all && i < all.length; i++) {
    if (resolve.asId(resolve.fieldValue(all[i], field)) !== wanted) continue
    out.push(all[i])
  }
  return out
}

function liveStatusFilter(statuses) {
  var parts = []
  for (var i = 0; i < statuses.length; i++) {
    parts.push("status = '" + statuses[i] + "'")
  }
  return "subject_key = {:k} && role = {:r} && (" + parts.join(" || ") + ")"
}

/**
 * The comparable shape of one derived-asset row. Reads through
 * resolve.fieldValue, not record.get, so a collection that does not carry
 * facts_hash (artworks) answers "" instead of raising. `extras` are the
 * descriptor's own row fields - the caption partition (`trip`) and its
 * last-good `text` - so no field name in this file belongs to one asset type.
 */
function thinRow(record, extras) {
  if (!record) return null
  var out = {
    id: resolve.asId(resolve.fieldValue(record, "id")),
    subject_key: String(resolve.fieldValue(record, "subject_key") || ""),
    role: String(resolve.fieldValue(record, "role") || ""),
    status: String(resolve.fieldValue(record, "status") || ""),
    facts_hash: String(resolve.fieldValue(record, "facts_hash") || ""),
  }
  var list = extras || []
  for (var i = 0; i < list.length; i++) {
    var value = resolve.fieldValue(record, list[i])
    out[list[i]] =
      value && typeof value === "object"
        ? resolve.asId(value)
        : String(value == null ? "" : value)
  }
  return out
}

function partitionHolds(row, opts) {
  var field = opts && opts.partitionField
  if (!field || !opts.partition) return true
  if (!row[field]) return true
  return row[field] === opts.partition
}

/**
 * Live rows for one subject key. mode "filter" lets SQL do the work;
 * mode "all" reads the collection and filters in JS, which is what a
 * partial-index collection needs. Both fail closed.
 *
 * `statuses` is the whole set the coalescer reasons about, not only the
 * pending ones: Brief 09 K25 needs the last-good row in hand to supersede it.
 */
function loadLiveRows(app, collection, key, role, statuses, mode, opts) {
  var rows = []
  var live = statuses || []
  var o = opts || {}
  var found
  var i
  if (mode === "all") {
    if (!app || typeof app.findAllRecords !== "function") {
      throw new Error("pipeline: findAllRecords unavailable for " + collection)
    }
    found = app.findAllRecords(collection)
    for (i = 0; found && i < found.length; i++) {
      var candidate = thinRow(found[i], o.extras)
      if (!candidate) continue
      if (candidate.subject_key !== key) continue
      if (candidate.role !== role) continue
      if (live.indexOf(candidate.status) < 0) continue
      if (!partitionHolds(candidate, o)) continue
      rows.push(candidate)
    }
    return rows
  }
  if (!app || typeof app.findRecordsByFilter !== "function") {
    throw new Error("pipeline: findRecordsByFilter unavailable for " + collection)
  }
  found = app.findRecordsByFilter(collection, liveStatusFilter(live), "", 1, 0, {
    k: key,
    r: role,
  })
  for (i = 0; found && i < found.length; i++) {
    var row = thinRow(found[i], o.extras)
    if (row) rows.push(row)
  }
  return rows
}

module.exports = {
  loadParent: loadParent,
  loadRelated: loadRelated,
  mergeParent: mergeParent,
  liveStatusFilter: liveStatusFilter,
  thinRow: thinRow,
  loadLiveRows: loadLiveRows,
}
