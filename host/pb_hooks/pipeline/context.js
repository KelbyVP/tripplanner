/// <reference path="../../pb_data/types.d.ts" />
/**
 * The prompt context, assembled from catalog data.
 *
 * tdd-01-architecture 6.3 sketched this as `context: { facts, extraFacts }`
 * with the domain `self | parent | children`. This is that slot grown to what
 * the two shipped asset types actually need:
 *
 *   artwork   contextShape "subject". A pure single-row function of the facts
 *             already merged - `contextFromSubject(merged, spec)`.
 *   caption   contextShape "envelope". Brief 09 K23 makes the snapshot
 *             trip-wide: the trip start, every sibling day, and this day's
 *             occasions. Those three reads used to be a hand-written
 *             `buildContext` in days_caption_lib.js; here they are the
 *             `sources` list on the catalog row, and each one declares its own
 *             failure policy.
 *
 * The only branch in this file is on `kind`, which is descriptor-shaped data
 * with a raise on an unknown value - never on a collection or an asset name.
 */

var resolve = require("./resolve.js")
var load = require("./load.js")

/** The row shape a source contributes: the subject's own projection, or a
 * named field list on the same catalog row (CAPTION_OF.days.occasionFacts). */
function projectRelated(record, spec, source) {
  if (source.project === "self") return resolve.project(record, spec)
  var fields = (spec && spec[source.project]) || []
  var out = {}
  for (var i = 0; i < fields.length; i++) {
    out[fields[i]] = resolve.readField(record, fields[i])
  }
  return out
}

function readOne(app, spec, row, source) {
  var parent = load.loadParent(app, row, {
    field: source.by,
    collection: source.collection,
    onMissing: source.onMissing,
  })
  if (!parent) return source.iso ? "" : null
  var value = resolve.readField(parent, source.pick)
  return source.iso ? resolve.dateIso(value) : value
}

function readMany(app, spec, row, source) {
  var records = load.loadRelated(
    app,
    source.collection,
    source.field,
    row[source.equals],
    source.onMissing
  )
  var out = []
  for (var i = 0; i < records.length; i++) {
    out.push(projectRelated(records[i], spec, source))
  }
  return out
}

function readSource(app, spec, row, source) {
  if (source.kind === "one") return readOne(app, spec, row, source)
  if (source.kind === "many") return readMany(app, spec, row, source)
  throw new Error("pipeline: unknown context source kind " + source.kind)
}

/**
 * The context object the fill function receives. `merged` is the facts the
 * prompt already has; the envelope shape hands the library a row plus the
 * named source results, which is the signature `deriveContext` was written to.
 */
function build(app, descriptor, spec, subjectCollection, record, promptLib, merged) {
  var lib = promptLib || require("../" + descriptor.promptModule)
  if (descriptor.contextShape === "subject") {
    return lib[descriptor.contextFn](merged, spec)
  }
  if (descriptor.contextShape !== "envelope") {
    throw new Error("pipeline: unknown contextShape " + descriptor.contextShape)
  }
  var row = resolve.project(record, spec)
  var envelope = { row: row }
  var sources = (spec && spec.sources) || []
  for (var i = 0; i < sources.length; i++) {
    envelope[sources[i].as] = readSource(app, spec, row, sources[i])
  }
  return lib[descriptor.contextFn](envelope)
}

module.exports = {
  projectRelated: projectRelated,
  readSource: readSource,
  build: build,
}
