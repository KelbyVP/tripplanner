/// <reference path="../../pb_data/types.d.ts" />
/**
 * Pure projection, key, and dirty helpers for the derivation engine.
 *
 * These replace the six byte-identical copies that lived in
 * days_artwork_lib.js and occasions_artwork_lib.js. Which fields a subject
 * projects, and which of them make it dirty, are catalog data (`project`,
 * `dirtyOn`) - never a per-subject function.
 *
 * No app, no clock, no console.
 */

/** Always projected, whatever the subject type is. */
var BASE_FIELDS = ["id", "kind", "scope", "created_by"]

function asId(val) {
  if (!val) return ""
  if (typeof val === "string") return val
  if (val.id) return String(val.id)
  return ""
}

/**
 * Read one field off a PocketBase Record or a plain object. A Record that
 * raises from get() falls back to the own property, which is how a fixture
 * with a throwing get() still yields its id.
 */
function fieldValue(record, name) {
  if (!record) return undefined
  if (name === "id" && record.id) return record.id
  if (typeof record.get === "function") {
    try {
      return record.get(name)
    } catch (err) {
      return record[name]
    }
  }
  return record[name]
}

/**
 * The value a subject key part takes. `id` is the one name that is not a
 * stored field: it unwraps a relation-shaped or getter-shaped id. Applied to
 * every subject, so it is a no-op wherever the key does not name "id".
 */
function valueOf(row, name) {
  if (name !== "id") return row && row[name]
  if (!row) return ""
  var raw = fieldValue(row, "id")
  if (raw && typeof raw === "object" && raw.id) return String(raw.id)
  if (raw) return String(raw)
  return ""
}

/**
 * A calendar day, however the field arrived: a PocketBase Date, a JSVM
 * DateTime (Stringer form `yyyy-mm-dd hh:mm:ss.sssZ`, no toISOString), an
 * ISO string with a time on it, or a number. Always yyyy-mm-dd, which is
 * what a day-keyed subject key needs (Brief 09 K6) and what the caption
 * facts snapshot hashes.
 */
function dateIso(value) {
  if (value == null || value === "") return ""
  if (typeof value === "string") return String(value).slice(0, 10)
  if (typeof value.toISOString === "function") {
    return String(value.toISOString()).slice(0, 10)
  }
  return String(value).slice(0, 10)
}

/**
 * Parent-merge coercer. Relations unwrap to an id. Dates — JS Date and
 * JSVM DateTime alike — go through `dateIso`. Other values pass through so
 * mergeParent can copy place_name without slicing it to ten characters.
 */
function coerceDate(value) {
  if (value && typeof value === "object" && value.id) return String(value.id)
  if (value == null || value === "") return value
  if (typeof value === "object") return dateIso(value)
  return value
}

/**
 * One field off a record or a plain row, with `id` and relation shapes
 * unwrapped. The one reader every projection uses, so a Record and a plain
 * object answer the same way.
 */
function readField(record, name) {
  if (name === "id") return valueOf(record, "id")
  var value = fieldValue(record, name)
  if (value && typeof value === "object" && value.id) return String(value.id)
  return value
}

/**
 * Subject record -> plain row. Base fields plus spec.project. A relation
 * reads back as { id }, so any projected value that is relation-shaped is
 * flattened to its id, and every name in spec.isoFields is narrowed to a
 * calendar day.
 */
function project(record, spec) {
  if (!record) return null
  var out = {
    id: asId(fieldValue(record, "id") || record.id),
    kind: fieldValue(record, "kind"),
    scope: asId(fieldValue(record, "scope")),
    created_by: asId(fieldValue(record, "created_by")),
  }
  var names = (spec && spec.project) || []
  for (var i = 0; i < names.length; i++) {
    var name = names[i]
    if (BASE_FIELDS.indexOf(name) >= 0) continue
    out[name] = readField(record, name)
  }
  var iso = (spec && spec.isoFields) || []
  for (var d = 0; d < iso.length; d++) {
    out[iso[d]] = dateIso(out[iso[d]])
  }
  return out
}

/** The facts the prompt reads, straight off a row, when no library owns it. */
function copyFacts(target, source, spec) {
  var dest = target || {}
  var names = (spec && spec.facts) || []
  for (var i = 0; i < names.length; i++) {
    dest[names[i]] = readField(source, names[i])
  }
  return dest
}

function textOf(row, name) {
  var value = row && row[name]
  return String(value != null ? value : "")
}

/**
 * Did anything the asset key or prompt depends on move? `dirtyOn` is a third
 * per-subject list, distinct from both `facts` and `subjectKey`: days re-enqueue
 * on country or place_name, not on a kind or date edit. A missing list reads as
 * dirty, so a half-built catalog row over-enqueues instead of going silent.
 */
function dirty(row, previous, dirtyOn) {
  if (!previous) return true
  if (!Array.isArray(dirtyOn) || dirtyOn.length < 1) return true
  for (var i = 0; i < dirtyOn.length; i++) {
    if (textOf(row, dirtyOn[i]) !== textOf(previous, dirtyOn[i])) return true
  }
  return false
}

module.exports = {
  BASE_FIELDS: BASE_FIELDS,
  asId: asId,
  fieldValue: fieldValue,
  valueOf: valueOf,
  readField: readField,
  coerceDate: coerceDate,
  dateIso: dateIso,
  project: project,
  copyFacts: copyFacts,
  dirty: dirty,
}
