/// <reference path="../../pb_data/types.d.ts" />
/**
 * The derivation-pipeline contract (invariant I3, tdd-01-architecture 6.3).
 *
 * One engine, N descriptors. A descriptor is a promise about a collection and
 * a catalog table. This file turns a broken promise into a BOOT failure rather
 * than a review miss, which is the ruled root cause of the caption autodate
 * defect: `export-caption-bundle-lib.mjs` sorted on `created`/`updated`, the
 * `captions` collection had neither, every comparison tied, and nothing said so.
 * `assertAgainstSchema` is the check that would have refused to boot.
 *
 * Pure. No app, no clock, no console.
 */

/**
 * The two autodate field names, read from the one place that declares them
 * (`collection_rules.TIMESTAMPS`, which `define()` appends to every collection
 * and `012_autodate.js` backfills). Never a second copy of the names.
 */
function timestampNames() {
  var declared = require("../collection_rules.js").TIMESTAMPS
  var out = []
  for (var i = 0; i < declared.length; i++) out.push(declared[i].name)
  return out
}

var REQUIRED_STRINGS = [
  "name",
  "collection",
  "catalogTable",
  "role",
  "packModule",
  "packField",
  "packBucket",
  "packArg",
  "promptModule",
  "fill",
  "contextShape",
  "contextFn",
  "logTag",
  "coalescePolicy",
  "liveQuery",
]

/** Lists that must name at least one field. */
var REQUIRED_LISTS = ["liveStatuses", "stampFields", "identityFields", "provenanceFields"]

/** Lists that must be present and may be empty: absence is still a failure. */
var OPTIONAL_LISTS = [
  "optionalStampFields",
  "lastGoodStatuses",
  "requiredValues",
  "bodyFields",
  "rowFields",
  "contextFallbackFields",
]

var POLICIES = { "skip-if-live": true, "restamp-and-supersede": true }
var QUERY_MODES = { filter: true, all: true }
var DIRECTIONS = { asc: true, desc: true }
var ON_MISSING = { open: true, closed: true }
var CONTEXT_SHAPES = { subject: true, envelope: true }
var PACK_ARGS = { entry: true, module: true }
var SOURCE_KINDS = { one: true, many: true }

/** Closed vocabularies. assertDescriptor walks this table; the message stays
 *  "unknown <label> <value>" so the shape tests keep matching. */
var ENUM_FIELDS = [
  { key: "coalescePolicy", table: POLICIES },
  { key: "liveQuery", table: QUERY_MODES },
  { key: "contextShape", table: CONTEXT_SHAPES },
  { key: "packArg", table: PACK_ARGS },
]

/** Present-or-null strings. factsFn words the failure as a function name. */
var NULLABLE_STRINGS = [
  { key: "partitionField", noun: "a field name" },
  { key: "snapshotField", noun: "a field name" },
  { key: "factsFn", noun: "a function name" },
]

function fail(message) {
  throw new Error("pipeline contract: " + message)
}

function isStringList(value, allowEmpty) {
  if (!Array.isArray(value)) return false
  if (!allowEmpty && value.length < 1) return false
  for (var i = 0; i < value.length; i++) {
    if (typeof value[i] !== "string" || value[i] === "") return false
  }
  return true
}

function assertOrder(name, label, order) {
  if (!order || typeof order !== "object") {
    fail(name + ": " + label + " is required")
  }
  if (typeof order.key !== "string" || order.key === "") {
    fail(name + ": " + label + ".key is required")
  }
  if (typeof order.tiebreak !== "string" || order.tiebreak === "") {
    fail(name + ": " + label + ".tiebreak is required")
  }
  if (!DIRECTIONS[order.direction]) {
    fail(name + ": " + label + ".direction must be asc or desc")
  }
}

/**
 * Shape only. Says nothing about the live schema; assertAgainstSchema does.
 */
function assertDescriptor(descriptor) {
  var d = descriptor
  if (!d || typeof d !== "object") fail("descriptor is not an object")
  for (var i = 0; i < REQUIRED_STRINGS.length; i++) {
    var key = REQUIRED_STRINGS[i]
    if (typeof d[key] !== "string" || d[key] === "") {
      fail(String(d.name || "(unnamed)") + ": " + key + " is required")
    }
  }
  for (var e = 0; e < ENUM_FIELDS.length; e++) {
    var rule = ENUM_FIELDS[e]
    if (!rule.table[d[rule.key]]) {
      fail(d.name + ": unknown " + rule.key + " " + d[rule.key])
    }
  }
  for (var n = 0; n < NULLABLE_STRINGS.length; n++) {
    var nullable = NULLABLE_STRINGS[n]
    if (d[nullable.key] != null && typeof d[nullable.key] !== "string") {
      fail(d.name + ": " + nullable.key + " must be " + nullable.noun + " or null")
    }
  }
  if (d.fillExtra != null && !Array.isArray(d.fillExtra)) {
    fail(d.name + ": fillExtra must be a list or null")
  }
  if (!d.requires || typeof d.requires !== "object") {
    fail(d.name + ": requires is required")
  }
  if (!isStringList(d.requires.asset)) {
    fail(d.name + ": requires.asset must be a non-empty list of field names")
  }
  if (!isStringList(d.requires.subject)) {
    fail(d.name + ": requires.subject must be a non-empty list of field names")
  }
  for (var r = 0; r < REQUIRED_LISTS.length; r++) {
    if (!isStringList(d[REQUIRED_LISTS[r]])) {
      fail(d.name + ": " + REQUIRED_LISTS[r] + " must be a list of field names")
    }
  }
  for (var o = 0; o < OPTIONAL_LISTS.length; o++) {
    if (!isStringList(d[OPTIONAL_LISTS[o]], true)) {
      fail(d.name + ": " + OPTIONAL_LISTS[o] + " must be a list of field names")
    }
  }
  // A policy that supersedes needs to know what it supersedes. Reading an
  // empty list would silently downgrade every refresh to a plain create.
  if (d.coalescePolicy === "restamp-and-supersede" && d.lastGoodStatuses.length < 1) {
    fail(d.name + ": restamp-and-supersede needs lastGoodStatuses")
  }
  if (d.coalescePolicy === "skip-if-live" && d.lastGoodStatuses.length > 0) {
    fail(d.name + ": skip-if-live treats last-good as live, so lastGoodStatuses must be empty")
  }
  assertSubset(d, d.requiredValues, d.requires.subject, "requiredValues", "requires.subject")
  assertSubset(d, d.contextFallbackFields, d.stampFields, "contextFallbackFields", "stampFields")
  if (d.snapshotField && d.stampFields.indexOf(d.snapshotField) < 0) {
    fail(d.name + ": snapshotField '" + d.snapshotField + "' is not stamped")
  }
  if (d.partitionField) {
    if (d.requires.asset.indexOf(d.partitionField) < 0) {
      fail(d.name + ": partitionField '" + d.partitionField + "' is not in requires.asset")
    }
    if (d.requires.subject.indexOf(d.partitionField) < 0) {
      fail(d.name + ": partitionField '" + d.partitionField + "' is not in requires.subject")
    }
  }
  assertOrder(d.name, "order", d.order)
  assertOrder(d.name, "publishOrder", d.publishOrder)
  return true
}

function assertSubset(d, list, universe, label, universeLabel) {
  for (var i = 0; i < list.length; i++) {
    if (universe.indexOf(list[i]) < 0) {
      fail(d.name + ": " + label + " names '" + list[i] + "', which is not in " + universeLabel)
    }
  }
}

/**
 * schemaOf(collectionName) -> string[] of field names, or null when the
 * collection does not exist. Throws on the first broken promise.
 */
function assertAgainstSchema(descriptor, schemaOf) {
  assertDescriptor(descriptor)
  var d = descriptor
  var fields = schemaOf(d.collection)
  if (!fields) fail(d.name + ": collection '" + d.collection + "' is missing")
  for (var i = 0; i < d.requires.asset.length; i++) {
    var name = d.requires.asset[i]
    if (fields.indexOf(name) < 0) {
      fail(d.name + ": " + d.collection + " has no field '" + name + "'")
    }
  }
  // Every field the engine writes must exist. A stamp against a field the
  // collection does not carry is the same class of defect as a sort key it
  // does not carry: silent on the way in, wrong on the way out.
  var written = d.identityFields
    .concat(d.stampFields)
    .concat(d.optionalStampFields)
    .concat(d.rowFields)
  for (var w = 0; w < written.length; w++) {
    if (fields.indexOf(written[w]) < 0) {
      fail(d.name + ": " + d.collection + " has no stamped field '" + written[w] + "'")
    }
  }
  var keys = [d.order.key, d.publishOrder.key]
  for (var k = 0; k < keys.length; k++) {
    if (d.requires.asset.indexOf(keys[k]) < 0) {
      fail(d.name + ": sort key '" + keys[k] + "' is not in requires.asset")
    }
  }
  // Every derived asset is ordered in time somewhere (lease FIFO, publish
  // recency). Promising the autodate pair is what stops a sort key that the
  // collection does not carry from reading as a silent tie.
  var stamps = timestampNames()
  for (var t = 0; t < stamps.length; t++) {
    if (d.requires.asset.indexOf(stamps[t]) < 0) {
      fail(d.name + ": requires.asset must include the autodate field '" + stamps[t] + "'")
    }
  }
  return true
}

function assertFieldList(d, subject, fields, list, label, allowEmpty, extra) {
  if (!isStringList(list, allowEmpty)) {
    fail(d.catalogTable + "." + subject + ": " + label + " must be a list of field names")
  }
  var also = extra || []
  for (var i = 0; i < list.length; i++) {
    if (list[i] === "id") continue
    if (fields.indexOf(list[i]) >= 0) continue
    if (also.indexOf(list[i]) >= 0) continue
    fail(
      d.catalogTable + "." + subject + ": " + label + " names no field '" + list[i] + "'"
    )
  }
}

/**
 * The parent fields a merge really delivers: named in `parent.merge` AND
 * present on the parent collection.
 *
 * A subject key is built from the MERGED row - the collection's own fields,
 * plus these, plus the literal `id` - so the subjectKey check has to see all
 * three (TDD step 2.7). It is deliberately the intersection and not
 * `parent.merge` alone: a merge promise the parent cannot satisfy reads empty
 * forever and says nothing, which is the autodate class of defect.
 */
function mergedParentFields(schemaOf, parent) {
  if (!parent || typeof parent !== "object") return []
  var parentFields = schemaOf(parent.collection)
  if (!parentFields) return []
  var merge = parent.merge || []
  var out = []
  for (var i = 0; i < merge.length; i++) {
    if (parentFields.indexOf(merge[i]) >= 0) out.push(merge[i])
  }
  return out
}

function assertParent(d, subject, fields, schemaOf, parent) {
  if (parent === null) return
  if (!parent || typeof parent !== "object") {
    fail(d.catalogTable + "." + subject + ": parent must be an object or null")
  }
  if (typeof parent.field !== "string" || fields.indexOf(parent.field) < 0) {
    fail(d.catalogTable + "." + subject + ": parent.field names no field")
  }
  var parentFields = schemaOf(parent.collection)
  if (!parentFields) {
    fail(
      d.catalogTable + "." + subject + ": parent collection '" + parent.collection + "' is missing"
    )
  }
  if (!ON_MISSING[parent.onMissing]) {
    fail(d.catalogTable + "." + subject + ": parent.onMissing must be open or closed")
  }
  assertFieldList(d, subject, parentFields, parent.merge, "parent.merge")
}

/**
 * The trip-wide reads a context envelope is assembled from (Brief 09 K23).
 * Each source names a real collection, a real field on it, and its own failure
 * policy, so a half-written source cannot quietly answer with an empty list.
 */
function assertSources(d, subject, fields, schemaOf, spec) {
  var sources = spec.sources
  if (!Array.isArray(sources)) {
    fail(d.catalogTable + "." + subject + ": sources must be a list (use [])")
  }
  if (d.contextShape === "envelope" && sources.length < 1) {
    fail(d.catalogTable + "." + subject + ": an envelope context needs sources")
  }
  for (var i = 0; i < sources.length; i++) {
    var s = sources[i] || {}
    var where = d.catalogTable + "." + subject + ": source " + (s.as || i)
    if (typeof s.as !== "string" || s.as === "") fail(where + " needs an 'as' name")
    if (!SOURCE_KINDS[s.kind]) fail(where + " has unknown kind " + s.kind)
    if (!ON_MISSING[s.onMissing]) fail(where + " onMissing must be open or closed")
    var target = schemaOf(s.collection)
    if (!target) fail(where + " names no collection '" + s.collection + "'")
    if (s.kind === "one") {
      if (fields.indexOf(s.by) < 0) fail(where + " 'by' names no field '" + s.by + "'")
      if (target.indexOf(s.pick) < 0) fail(where + " 'pick' names no field '" + s.pick + "'")
      continue
    }
    if (target.indexOf(s.field) < 0) fail(where + " 'field' names no field '" + s.field + "'")
    if (s.equals !== "id" && fields.indexOf(s.equals) < 0) {
      fail(where + " 'equals' names no field '" + s.equals + "'")
    }
    if (s.project === "self") continue
    assertFieldList(d, subject, target, spec[s.project], "source " + s.as + " project")
  }
}

/**
 * Writes to another collection that dirty THIS subject's asset. An occasion is
 * not a caption subject; it is a dirty signal for its day (Brief 09 K27). The
 * signal is a catalog row, so a second subject never becomes a second file.
 */
function assertDirtySignals(d, subject, schemaOf, spec) {
  var signals = spec.dirtySignals
  if (!Array.isArray(signals)) {
    fail(d.catalogTable + "." + subject + ": dirtySignals must be a list (use [])")
  }
  for (var i = 0; i < signals.length; i++) {
    var s = signals[i] || {}
    var where = d.catalogTable + "." + subject + ": dirtySignal " + i
    var from = schemaOf(s.collection)
    if (!from) fail(where + " names no collection '" + s.collection + "'")
    if (from.indexOf(s.field) < 0) {
      fail(where + " 'field' names no field '" + s.field + "' on " + s.collection)
    }
  }
}

/**
 * Every slot the engine reads out of the catalog table, for every subject
 * type in it. A subject added as a table row with a slot missing refuses to
 * boot instead of enqueueing a half-built asset.
 */
function assertCatalogTable(descriptor, table, schemaOf, pack) {
  assertDescriptor(descriptor)
  var d = descriptor
  var names = Object.keys(table || {})
  if (names.length < 1) fail(d.name + ": " + d.catalogTable + " is empty")
  var bucket = (pack && pack[d.packBucket]) || {}
  for (var i = 0; i < names.length; i++) {
    var subject = names[i]
    var spec = table[subject] || {}
    var fields = schemaOf(subject)
    if (!fields) {
      fail(d.catalogTable + "." + subject + ": unknown collection")
    }
    for (var s = 0; s < d.requires.subject.length; s++) {
      var required = d.requires.subject[s]
      if (fields.indexOf(required) < 0) {
        fail(d.catalogTable + "." + subject + ": has no field '" + required + "'")
      }
    }
    if (!isStringList(spec.roles) || spec.roles.indexOf(d.role) < 0) {
      fail(d.catalogTable + "." + subject + ": roles must include " + d.role)
    }
    var packName = spec[d.packField]
    if (!packName || !bucket[packName]) {
      fail(
        d.catalogTable + "." + subject + ": unknown " + d.packField + " " + (packName || "(missing)")
      )
    }
    // The parent is checked FIRST, because subjectKey may name a field the
    // parent merge delivers. A broken parent has to be reported as a broken
    // parent, not as the missing key field it happens to cause.
    if (!Object.prototype.hasOwnProperty.call(spec, "parent")) {
      fail(d.catalogTable + "." + subject + ": parent is required (use null)")
    }
    assertParent(d, subject, fields, schemaOf, spec.parent)
    assertFieldList(d, subject, fields, spec.facts, "facts")
    assertFieldList(
      d,
      subject,
      fields,
      spec.subjectKey,
      "subjectKey",
      false,
      mergedParentFields(schemaOf, spec.parent)
    )
    assertFieldList(d, subject, fields, spec.project, "project")
    // dirtyOn and isoFields may be empty; absent is still a broken row.
    assertFieldList(d, subject, fields, spec.dirtyOn, "dirtyOn", true)
    assertFieldList(d, subject, fields, spec.isoFields, "isoFields", true)
    for (var v = 0; v < d.requiredValues.length; v++) {
      if ((spec.project || []).indexOf(d.requiredValues[v]) < 0) {
        fail(
          d.catalogTable + "." + subject + ": project must carry the required value '" +
            d.requiredValues[v] + "'"
        )
      }
    }
    if (d.partitionField && (spec.project || []).indexOf(d.partitionField) < 0) {
      fail(
        d.catalogTable + "." + subject + ": project must carry the partition '" +
          d.partitionField + "'"
      )
    }
    assertSources(d, subject, fields, schemaOf, spec)
    assertDirtySignals(d, subject, schemaOf, spec)
    if (!spec.context || typeof spec.context !== "object") {
      fail(d.catalogTable + "." + subject + ": context is required")
    }
    if (spec.context.timeOfDay && fields.indexOf(spec.context.timeOfDay) < 0) {
      fail(
        d.catalogTable + "." + subject + ": context.timeOfDay names no field '" +
          spec.context.timeOfDay + "'"
      )
    }
  }
  return true
}

module.exports = {
  timestampNames: timestampNames,
  assertDescriptor: assertDescriptor,
  assertAgainstSchema: assertAgainstSchema,
  assertCatalogTable: assertCatalogTable,
}
