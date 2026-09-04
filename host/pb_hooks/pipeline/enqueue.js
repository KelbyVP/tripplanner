/// <reference path="../../pb_data/types.d.ts" />
/**
 * The derivation engine (invariant I3, tdd-01-architecture 6.3).
 *
 * One engine, N descriptors. This file replaced days_artwork_lib.js and
 * occasions_artwork_lib.js, which were 179 identical lines out of 221, plus
 * the two `collection === "occasions"` branches in artwork.pb.js. The four
 * pieces that used to justify the second copy now have homes:
 *
 *   loadDayRow            -> load.loadParent(app, record, spec.parent)
 *   getUniqueID           -> resolve.valueOf(row, "id"), for every subject
 *   enrichOccasionFromDay -> load.mergeParent(merged, parent, spec.parent.merge)
 *   contextFromOccasion   -> promptLib.contextFromSubject(merged, spec)
 *
 * A new subject type is a row in the catalog table. A new asset type is a
 * descriptor. Neither is a new file.
 *
 * No console: runAll's caller owns the log line.
 */

var resolve = require("./resolve.js")
var load = require("./load.js")
var coalesce = require("./coalesce.js")
var contextLib = require("./context.js")
var descriptors = require("./descriptors.js")

function specFor(descriptor, subjectCollection, catalog) {
  var table = (catalog && catalog[descriptor.catalogTable]) || {}
  return table[subjectCollection]
}

function specAllowsRole(spec, role) {
  if (!spec || typeof spec !== "object") return false
  if (!Array.isArray(spec.roles)) return false
  return spec.roles.indexOf(role) >= 0
}

/**
 * The thin row identity: everything the asset needs before the prompt runs.
 * `bodyFields` carries any further value the descriptor stamps from the
 * subject rather than from the fill - the caption's `trip` (Brief 09 K6).
 */
function thinCreateBody(descriptor, subjectCollection, row) {
  var body = {
    subject_collection: subjectCollection,
    subject_id: row && row.id ? String(row.id) : "",
    role: descriptor.role,
    scope: resolve.asId(row && row.scope),
    created_by: resolve.asId(row && row.created_by),
  }
  var extra = descriptor.bodyFields || []
  for (var i = 0; i < extra.length; i++) {
    body[extra[i]] = resolve.asId(row && row[extra[i]])
  }
  return body
}

/** Values the subject must actually carry before an asset is worth enqueueing. */
function hasRequiredValues(descriptor, row) {
  var names = descriptor.requiredValues || []
  for (var i = 0; i < names.length; i++) {
    if (!resolve.asId(row && row[names[i]])) return false
  }
  return true
}

/**
 * Every subjectKey field that arrives on the PARENT merge must actually be
 * there.
 *
 * TDD step 2.7 moved the occasion artwork key off the record id and onto
 * content - `date/start/label` - and `date` is not the occasion's own field:
 * it rides in on `spec.parent.merge` from the day. That parent is declared
 * `onMissing: "open"`, which is right for prompt FACTS (a postcard with no
 * place phrase is still a postcard) and wrong for IDENTITY. `rel()` in
 * collection_rules.js leaves cascadeDelete false, so deleting a day leaves its
 * occasions behind with a dangling relation - the state orphan-audit.mjs (step
 * 1.15) exists to count. Each of those built a key with an empty date segment,
 * and two events at the same clock with the same label on two different days
 * came out as ONE key and shared one plate.
 *
 * Keeping the empty segment does not save it: an empty segment separates a
 * dateless occasion from a dated one and from nothing else. So the engine
 * refuses instead. It reads the catalog and names no subject, and a spec with
 * `parent: null` - every other row in ARTWORK_OF, CAPTION_OF and WALK_OF -
 * cannot reach the loop, so a sea day with no place_name is untouched.
 */
function hasParentKeyValues(spec, row) {
  var merge = (spec && spec.parent && spec.parent.merge) || []
  var keys = (spec && spec.subjectKey) || []
  for (var i = 0; i < keys.length; i++) {
    if (merge.indexOf(keys[i]) < 0) continue
    var value = row ? row[keys[i]] : null
    if (value == null || String(value) === "") return false
  }
  return true
}

/**
 * The projected row, plus every subjectKey field that lives on the PARENT.
 *
 * `resolve.project` lifts `spec.project` off the subject's own record and
 * nothing else, and the parent merge happens later, inside `buildFacts`. That
 * was harmless while every subject key named the subject's own fields. Step
 * 2.7 made `ARTWORK_OF.occasions.subjectKey` `["date", "start", "label"]`, and
 * `date` is the day's - so the engine keyed on `occasions:/08-00/breakfast`
 * while the row it wrote was stamped `occasions:2026-09-28/08-00/breakfast`,
 * from the merged facts. Two different keys for one subject: `loadLiveRows`
 * looked up a key nothing is stored under, `coalesce.decide` therefore never
 * saw the live row, and `skip-if-live` stopped suppressing anything for
 * occasions - every dirtying write enqueued another render of a plate that
 * already existed.
 *
 * So the key is built from a row that carries what the key names. Only the
 * missing KEY fields are merged, not the whole `parent.merge` list, because
 * this row is also what `dirtyOn` compares and what `thinCreateBody` reads.
 * A spec with `parent: null` returns the projection untouched and pays no
 * parent read.
 */
function keyedRow(app, record, spec) {
  var row = resolve.project(record, spec)
  if (!row || !spec || !spec.parent) return row
  var merge = spec.parent.merge || []
  var keys = spec.subjectKey || []
  var needed = []
  for (var i = 0; i < keys.length; i++) {
    if (merge.indexOf(keys[i]) >= 0 && !row[keys[i]]) needed.push(keys[i])
  }
  if (needed.length === 0) return row
  var parent = load.loadParent(app, record, spec.parent)
  if (parent) load.mergeParent(row, parent, needed)
  return row
}

/**
 * The cheap gates, before any database read: the catalog allows this role,
 * the subject has an id and every value the asset is keyed on, something the
 * key or prompt depends on moved, and (once the live rows are in hand) no live
 * asset already holds the key.
 */
function shouldRequest(descriptor, subjectCollection, row, spec, liveRows, previous, promptLib) {
  if (!specAllowsRole(spec, descriptor.role)) return false
  if (!row || !row.id) return false
  if (!hasRequiredValues(descriptor, row)) return false
  if (!hasParentKeyValues(spec, row)) return false
  if (!resolve.dirty(row, previous, spec.dirtyOn)) return false
  var key = promptLib.subjectKey(subjectCollection, row, spec)
  return !coalesce.liveDuplicateExists(liveRows, key, descriptor.role, descriptor.liveStatuses, {
    partitionField: descriptor.partitionField,
    partition: descriptor.partitionField ? resolve.asId(row[descriptor.partitionField]) : "",
  })
}

/**
 * Subject record -> the facts the prompt reads. `base` is merged into, so the
 * create-request hook can hand in the asset-row fields it already has and
 * keep its own trip enrichment on top.
 */
function buildFacts(app, descriptor, subjectCollection, record, deps, base, row) {
  var d = deps || {}
  var promptLib = d.promptLib || require("../" + descriptor.promptModule)
  var catalog = d.catalog || require("../catalog.js")
  var spec = specFor(descriptor, subjectCollection, catalog)
  var merged = base || {}
  if (!record || !spec) return merged
  // A prompt library that owns the copy does it (artwork's copySubjectFacts
  // applies its own id and date rules). caption_lib deliberately imports no
  // catalog, so for it the engine copies spec.facts off the projected row.
  if (descriptor.factsFn) {
    promptLib[descriptor.factsFn](merged, record, spec)
  } else {
    resolve.copyFacts(merged, row || record, spec)
  }
  // Applied to every subject, not only the one whose key is ["id"]: a no-op
  // wherever the subject key names stored fields.
  merged.id = resolve.valueOf(record, "id")
  merged.kind = resolve.fieldValue(record, "kind")
  var timeOfDayField = spec.context && spec.context.timeOfDay
  if (timeOfDayField) {
    merged[timeOfDayField] = resolve.coerceDate(resolve.fieldValue(record, timeOfDayField))
  }
  if (spec.parent) {
    var parent = load.loadParent(app, record, spec.parent)
    if (parent) load.mergeParent(merged, parent, spec.parent.merge)
  }
  return merged
}

/** One list of field names, taking each value from the body if it has one. */
function stampList(rec, names, body, filled) {
  for (var i = 0; i < names.length; i++) {
    var name = names[i]
    var own = Object.prototype.hasOwnProperty.call(body, name)
    rec.set(name, own ? body[name] : filled[name])
  }
}

/** Written only when there is something to write: bundle_key, supersedes. */
function stampOptional(rec, names, body, filled) {
  for (var i = 0; i < names.length; i++) {
    var name = names[i]
    var own = Object.prototype.hasOwnProperty.call(body, name)
    var value = own ? body[name] : filled[name]
    if (value) rec.set(name, value)
  }
}

/** The pack argument the fill function expects: one named entry, or the pack. */
function packArgument(descriptor, spec) {
  var pack = require("../" + descriptor.packModule)
  if (descriptor.packArg === "module") return pack
  var packName = spec && spec[descriptor.packField]
  var bucket = pack && pack[descriptor.packBucket]
  return packName && bucket ? bucket[packName] : null
}

/**
 * Facts, context, and the filled row. Everything the write needs and nothing
 * that touches the asset collection, so a restamp-and-supersede descriptor can
 * run this BEFORE coalescing - its decision depends on the context hash - while
 * a skip-if-live descriptor still runs it only after the live check.
 */
function prepare(app, descriptor, subjectCollection, row, record, spec, promptLib, catalog) {
  var body = thinCreateBody(descriptor, subjectCollection, row)
  var merged = buildFacts(
    app,
    descriptor,
    subjectCollection,
    record,
    { promptLib: promptLib, catalog: catalog },
    {
      subject_collection: body.subject_collection,
      subject_id: body.subject_id,
      role: body.role,
    },
    row
  )
  var context = contextLib.build(
    app,
    descriptor,
    spec,
    subjectCollection,
    record,
    promptLib,
    merged
  )
  var filled = promptLib[descriptor.fill](
    merged,
    spec,
    packArgument(descriptor, spec),
    context,
    descriptor.fillExtra || undefined
  )
  return { body: body, merged: merged, context: context, filled: filled }
}

/**
 * app.save skips onRecordCreateRequest, so the engine stamps the same fields
 * the request hook would have stamped. Which fields, and where each value
 * comes from, are descriptor data:
 *
 *   identityFields         written once, on create. A restamp must not move
 *                          the subject a pending row belongs to.
 *   stampFields            written on create and on restamp alike.
 *   snapshotField          the serialized context (captions' facts_json).
 *   contextFallbackFields  what the context answers when the fill left it
 *                          empty (captions' facts_hash).
 */
function write(app, descriptor, prepared, decision) {
  var filled = prepared.filled
  if (!filled.ok) {
    return { ok: false, error: (filled.errors || []).join(", ") }
  }
  var body = prepared.body
  if (descriptor.snapshotField) {
    body[descriptor.snapshotField] = JSON.stringify(prepared.context)
  }
  var fallback = descriptor.contextFallbackFields || []
  for (var f = 0; f < fallback.length; f++) {
    if (!filled[fallback[f]]) body[fallback[f]] = prepared.context[fallback[f]]
  }
  if (decision.action === "restamp") {
    var existing = app.findRecordById(descriptor.collection, decision.id)
    stampList(existing, descriptor.stampFields, body, filled)
    app.save(existing)
    return { ok: true, skipped: false, action: "restamp", id: decision.id }
  }
  if (decision.supersedes) body.supersedes = String(decision.supersedes)
  var col = app.findCollectionByNameOrId(descriptor.collection)
  var RecType = typeof Record !== "undefined" ? Record : globalThis.Record
  if (typeof RecType !== "function") {
    return { ok: false, error: "Record constructor unavailable" }
  }
  var rec = new RecType(col)
  stampList(rec, descriptor.identityFields, body, filled)
  stampList(rec, descriptor.stampFields, body, filled)
  stampOptional(rec, descriptor.optionalStampFields, body, filled)
  app.save(rec)
  return { ok: true, skipped: false, action: "create" }
}

/**
 * One subject write -> at most one derived asset. Reports a failure as
 * { ok: false, error }, never as a raise, so the wired half can log it.
 */
function enqueue(app, descriptor, subjectCollection, record, previousRecord, deps) {
  try {
    var d = deps || {}
    var promptLib = d.promptLib || require("../" + descriptor.promptModule)
    var catalog = d.catalog || require("../catalog.js")
    var spec = specFor(descriptor, subjectCollection, catalog)
    if (!spec) {
      // Fail closed (I5). runAll never asks for an unlisted subject, so this
      // is a caller that believes in a catalog row that is not there.
      return {
        ok: false,
        error: descriptor.catalogTable + "." + subjectCollection + " is missing",
      }
    }
    var row = keyedRow(app, record, spec)
    var previous = previousRecord ? resolve.project(previousRecord, spec) : null
    if (!shouldRequest(descriptor, subjectCollection, row, spec, [], previous, promptLib)) {
      return { ok: true, skipped: true, action: "noop" }
    }
    var key = promptLib.subjectKey(subjectCollection, row, spec)
    var partition = descriptor.partitionField
      ? resolve.asId(row[descriptor.partitionField])
      : ""
    // restamp-and-supersede decides on the context hash, so the context has to
    // exist before the live read. skip-if-live does not, and pays nothing.
    var prepared = null
    if (descriptor.coalescePolicy === "restamp-and-supersede") {
      prepared = prepare(app, descriptor, subjectCollection, row, record, spec, promptLib, catalog)
      if (!prepared.filled.ok) {
        return { ok: false, error: (prepared.filled.errors || []).join(", ") }
      }
    }
    var live = load.loadLiveRows(
      app,
      descriptor.collection,
      key,
      descriptor.role,
      descriptor.liveStatuses.concat(descriptor.lastGoodStatuses || []),
      descriptor.liveQuery,
      {
        partitionField: descriptor.partitionField,
        partition: partition,
        extras: descriptor.rowFields,
      }
    )
    var decision = coalesce.decide(live, descriptor.coalescePolicy, {
      subjectKey: key,
      role: descriptor.role,
      liveStatuses: descriptor.liveStatuses,
      lastGoodStatuses: descriptor.lastGoodStatuses,
      factsHash: prepared ? String(prepared.context.facts_hash || "") : "",
      partitionField: descriptor.partitionField,
      partition: partition,
    })
    if (decision.action === "noop") {
      return { ok: true, skipped: true, action: "noop", id: decision.id }
    }
    if (!prepared) {
      prepared = prepare(app, descriptor, subjectCollection, row, record, spec, promptLib, catalog)
    }
    return write(app, descriptor, prepared, decision)
  } catch (err) {
    return { ok: false, error: String(err) }
  }
}

/** Which collection the written record belongs to, without a tag filter. */
function subjectCollectionOf(record) {
  if (!record) return ""
  if (typeof record.collection === "function") {
    var col
    try {
      col = record.collection()
    } catch (err) {
      col = null
    }
    if (col && col.name) return String(col.name)
  }
  if (record.collectionName) return String(record.collectionName)
  return ""
}

/**
 * Which catalog rows a write to `subject` reaches: the row for that subject
 * itself, plus every row that names it as a dirty signal. An occasion is not a
 * caption subject; it dirties its parent day (Brief 09 K27), and that is one
 * catalog entry rather than a third hook file.
 */
function targetsFor(table, subject) {
  var out = []
  if (Object.prototype.hasOwnProperty.call(table, subject)) {
    out.push({ subject: subject, via: null })
  }
  var names = Object.keys(table)
  for (var i = 0; i < names.length; i++) {
    var signals = (table[names[i]] && table[names[i]].dirtySignals) || []
    for (var s = 0; s < signals.length; s++) {
      if (signals[s].collection === subject) {
        out.push({ subject: names[i], via: signals[s] })
      }
    }
  }
  return out
}

/**
 * Every descriptor whose catalog table names this subject type, directly or as
 * a dirty signal. `log` takes one finished line, so no library here touches
 * console. `event` is "create", "update", or "delete": a deleted subject has no
 * asset to derive, but a deleted signal still dirties what it pointed at.
 */
function runAll(app, record, previousRecord, log, event) {
  var results = []
  var subject = subjectCollectionOf(record)
  if (!subject) return results
  var ev = event || "create"
  var catalog = require("../catalog.js")
  var list = descriptors.ENQUEUE
  for (var i = 0; i < list.length; i++) {
    var d = list[i]
    var targets = targetsFor(catalog[d.catalogTable] || {}, subject)
    for (var t = 0; t < targets.length; t++) {
      var target = targets[t]
      if (ev === "delete" && !target.via) continue
      var subjectRecord = record
      var previous = previousRecord
      if (target.via) {
        subjectRecord = load.loadParent(app, record, {
          field: target.via.field,
          collection: target.subject,
          onMissing: "open",
        })
        if (!subjectRecord) continue
        // The signal moved, not the subject. Let coalescing decide.
        previous = null
      }
      var out = enqueue(app, d, target.subject, subjectRecord, previous, {
        promptLib: require("../" + d.promptModule),
        catalog: catalog,
      })
      results.push(out)
      if (out && out.ok === false && log) {
        log(subject + " " + d.logTag + ": enqueue failed: " + out.error)
      }
    }
  }
  return results
}

/** The row as it was before this write, or null when it cannot be read. */
function originalOf(record) {
  try {
    return record.original()
  } catch (err) {
    return null
  }
}

/**
 * The whole after-success body, for the one wired half (derive.pb.js).
 *
 * Held three times in that `.pb.js` - once per event - where the JSVM hid it
 * from the coverage gate (TDD step 2.3, gap C9). `previous` is read only on an
 * update: a create has nothing before it, and a delete's row is the last
 * version there will be.
 *
 * The engine reports a failure as { ok: false, error }, never as a raise, so
 * an unexpected raise is logged and swallowed here rather than turning a
 * committed write into a 400 the client cannot act on (gap C5).
 *
 * `runner` is a seam for that last case only: the wired half passes four
 * arguments and gets `runAll`. A test that needs the engine to RAISE injects
 * one here rather than replacing this module, so the fail-closed body under
 * test is the real one.
 */
function runFromHook(app, record, event, log, runner) {
  var run = runner || runAll
  try {
    run(app, record, event === "update" ? originalOf(record) : null, log, event)
  } catch (err) {
    log("pipeline: enqueue failed: " + err)
  }
}

module.exports = {
  originalOf: originalOf,
  runFromHook: runFromHook,
  specFor: specFor,
  specAllowsRole: specAllowsRole,
  thinCreateBody: thinCreateBody,
  hasRequiredValues: hasRequiredValues,
  hasParentKeyValues: hasParentKeyValues,
  keyedRow: keyedRow,
  shouldRequest: shouldRequest,
  buildFacts: buildFacts,
  prepare: prepare,
  enqueue: enqueue,
  subjectCollectionOf: subjectCollectionOf,
  targetsFor: targetsFor,
  runAll: runAll,
}
