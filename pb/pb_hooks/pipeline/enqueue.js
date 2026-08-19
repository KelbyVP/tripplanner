/// <reference path="../../pb_data/types.d.ts" />
/**
 * Table-driven enqueue. A subject type is an ARTWORK_OF or CAPTION_OF row.
 */

var LIVE_STATUSES = [
  "requested",
  "generating",
  "review",
  "approved",
  "published",
]

var PENDING = ["requested", "generating", "review"]
var LAST_GOOD = ["approved", "published"]
var ARTWORK_ROLE = "postcard"
var CAPTION_ROLE = "hero"

function asId(val) {
  if (!val) return ""
  if (typeof val === "string") return val
  if (val.id) return String(val.id)
  return ""
}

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

function dateIso(val) {
  if (val == null || val === "") return ""
  if (typeof val === "string") return String(val).slice(0, 10)
  if (typeof val.toISOString === "function") return val.toISOString().slice(0, 10)
  return String(val).slice(0, 10)
}

function fieldString(val) {
  return String(val != null ? val : "")
}

function recordPlain(record, spec) {
  if (!record) return null
  var out = {
    id: asId(fieldValue(record, "id")),
    scope: asId(fieldValue(record, "scope")),
    created_by: asId(fieldValue(record, "created_by")),
    trip: asId(fieldValue(record, "trip")),
  }
  var names = [
    "day",
    "start",
    "kind",
    "date",
    "place_name",
    "country",
    "currency",
    "segment_time_offset_min",
    "label",
    "exposure",
    "dress_code",
  ]
  var extra = ((spec && spec.facts) || []).concat((spec && spec.subjectKey) || [])
  var seen = { id: true, scope: true, created_by: true, trip: true }
  var i
  for (i = 0; i < names.length; i++) seen[names[i]] = true
  for (i = 0; i < extra.length; i++) {
    if (!seen[extra[i]]) {
      seen[extra[i]] = true
      names.push(extra[i])
    }
  }
  for (i = 0; i < names.length; i++) {
    var name = names[i]
    var raw = fieldValue(record, name)
    if (name === "date") out.date = dateIso(raw)
    else if (name === "day") out.day = asId(raw)
    else if (raw && typeof raw === "object" && raw.id) out[name] = String(raw.id)
    else if (raw !== undefined) out[name] = raw
  }
  return out
}

function dayFromRecord(record) {
  return recordPlain(record, { facts: ["place_name", "country", "kind", "date"] })
}

function occasionFromRecord(record) {
  return recordPlain(record, {
    facts: ["label", "kind", "exposure", "dress_code", "start", "day"],
  })
}

function dayPlain(record) {
  return recordPlain(record, {
    facts: ["kind", "date", "place_name", "country", "currency", "segment_time_offset_min"],
  })
}

function specAllowsRole(spec, role) {
  if (!spec || typeof spec !== "object") return false
  var roles = spec.roles
  if (!Array.isArray(roles)) return false
  return roles.indexOf(role) >= 0
}

function identityChanged(current, previous, spec) {
  if (!previous) return true
  var fields = (spec && spec.subjectKey) || []
  if (!fields.length) return true
  for (var i = 0; i < fields.length; i++) {
    var name = fields[i]
    if (fieldString(current && current[name]) !== fieldString(previous && previous[name])) {
      return true
    }
  }
  return false
}

function liveDuplicateExists(rows, subjectKey, role) {
  if (!Array.isArray(rows) || !subjectKey) return false
  var wantRole = role
  for (var i = 0; i < rows.length; i++) {
    var row = rows[i]
    if (!row) continue
    if (row.subject_key !== subjectKey) continue
    if (row.role !== wantRole) continue
    if (LIVE_STATUSES.indexOf(row.status) >= 0) return true
  }
  return false
}

function shouldRequestArtwork(collection, subject, spec, liveRows, previous, role) {
  var want = role || ARTWORK_ROLE
  if (!specAllowsRole(spec, want)) return false
  if (!subject || !subject.id) return false
  if (!identityChanged(subject, previous, spec)) return false
  var promptLib = require("../artwork_prompt_lib.js")
  var key = promptLib.subjectKey(collection, subject, spec)
  return !liveDuplicateExists(liveRows, key, want)
}

function shouldRequestDayArtwork(day, spec, liveRows, previous) {
  return shouldRequestArtwork("days", day, spec, liveRows, previous, ARTWORK_ROLE)
}

function shouldRequestOccasionArtwork(occ, spec, liveRows, previous) {
  return shouldRequestArtwork("occasions", occ, spec, liveRows, previous, ARTWORK_ROLE)
}

function inferArtworkCollection(subject) {
  if (subject && subject.label != null) return "occasions"
  return "days"
}

function thinCreateBodyFor(collection, subject, role, supersedes) {
  var body = {
    subject_collection: collection,
    subject_id: subject && subject.id ? String(subject.id) : "",
    role: role,
    scope: asId(subject && subject.scope),
    created_by: asId(subject && subject.created_by),
  }
  if (supersedes) body.supersedes = String(supersedes)
  return body
}

function thinCreateBody(subject, supersedes) {
  if (arguments.length >= 2) {
    return thinCreateBodyFor("days", subject, CAPTION_ROLE, supersedes)
  }
  return thinCreateBodyFor(inferArtworkCollection(subject), subject, ARTWORK_ROLE)
}

function liveStatusFilter() {
  return (
    "subject_key = {:k} && role = {:r} && (status = 'requested' || " +
    "status = 'generating' || status = 'review' || status = 'approved' || " +
    "status = 'published')"
  )
}

function loadLiveRows(app, key, role) {
  if (!app || typeof app.findRecordsByFilter !== "function") {
    throw new Error("artwork: findRecordsByFilter unavailable")
  }
  var found
  try {
    found = app.findRecordsByFilter(
      "artworks",
      liveStatusFilter(),
      "",
      1,
      0,
      { k: key, r: role }
    )
  } catch (err) {
    console.log("artwork: live lookup failed for " + key + ": " + err)
    throw err
  }
  var rows = []
  for (var i = 0; found && i < found.length; i++) {
    rows.push({
      id: found[i].id,
      subject_key: found[i].get("subject_key"),
      role: found[i].get("role"),
      status: found[i].get("status"),
    })
  }
  return rows
}

function loadParentSubject(app, record, parentOf) {
  var id = asId(fieldValue(record, parentOf.field))
  if (!id || !app || typeof app.findRecordById !== "function") return null
  try {
    return app.findRecordById(parentOf.collection, id)
  } catch (err) {
    return null
  }
}

function loadParentDayFromOccasion(app, record) {
  return loadParentSubject(app, record, { field: "day", collection: "days" })
}

function saveThinArtwork(app, collection, subject, spec, role, promptLib, catalog) {
  var pack = require("../artwork_style_pack.js")
  var style = pack.styles[spec.style] || null
  var body = thinCreateBodyFor(collection, subject, role)
  var merged = {
    subject_collection: body.subject_collection,
    subject_id: body.subject_id,
    role: body.role,
    id: subject.id,
    start: subject.start,
    day: subject.day,
    label: subject.label,
    kind: subject.kind,
    exposure: subject.exposure,
    dress_code: subject.dress_code,
    country: subject.country,
    place_name: subject.place_name,
    date: subject.date,
  }
  promptLib.copySubjectFacts(merged, subject, spec)
  var engine = require("./engine.js")
  var artworkDesc = require("./artwork.js")
  var mode = engine.contextMode(artworkDesc, collection)
  if (mode === "parent") {
    var parentOf = ((catalog && catalog.PARENT_OF) || {})[collection] || {
      field: "day",
      collection: "days",
    }
    var dayRec = loadParentSubject(app, subject, parentOf)
    if (dayRec) promptLib.enrichOccasionFromDay(merged, dayRec)
  }
  var context = engine.resolveContext(artworkDesc, collection, merged, { promptLib: promptLib })
  var filled = promptLib.fillArtworkCreate(merged, spec, style, context)
  if (!filled.ok) {
    return { ok: false, error: (filled.errors || []).join(", ") }
  }
  var col = app.findCollectionByNameOrId("artworks")
  var RecType = globalThis.Record
  if (typeof RecType !== "function") {
    return { ok: false, error: "Record constructor unavailable" }
  }
  var rec = new RecType(col)
  rec.set("subject_collection", body.subject_collection)
  rec.set("subject_id", body.subject_id)
  rec.set("role", body.role)
  rec.set("scope", body.scope)
  rec.set("created_by", body.created_by)
  rec.set("subject_key", filled.subject_key)
  rec.set("prompt", filled.prompt)
  rec.set("negative", filled.negative)
  rec.set("prompt_source", filled.prompt_source)
  rec.set("prompt_hash", filled.prompt_hash)
  rec.set("prompt_version", filled.prompt_version)
  rec.set("style_version", filled.style_version)
  rec.set("seed", filled.seed)
  rec.set("attempt", filled.attempt)
  rec.set("status", filled.status)
  rec.set("source_media", filled.source_media)
  rec.set("input_sha256", filled.input_sha256)
  if (filled.bundle_key) rec.set("bundle_key", filled.bundle_key)
  app.save(rec)
  return { ok: true, skipped: false }
}

function enqueueArtwork(app, record, previousRecord, collection, promptLib, catalog) {
  try {
    var prompts = promptLib || require("../artwork_prompt_lib.js")
    var cat = catalog || require("../catalog.js")
    var name = collection || "days"
    var spec = (cat.ARTWORK_OF || {})[name]
    var role = ARTWORK_ROLE
    var subject = recordPlain(record, spec)
    var previous = previousRecord ? recordPlain(previousRecord, spec) : null
    if (!shouldRequestArtwork(name, subject, spec, [], previous, role)) {
      return { ok: true, skipped: true }
    }
    var key = prompts.subjectKey(name, subject, spec)
    var live = loadLiveRows(app, key, role)
    if (!shouldRequestArtwork(name, subject, spec, live, previous, role)) {
      return { ok: true, skipped: true }
    }
    return saveThinArtwork(app, name, subject, spec, role, prompts, cat)
  } catch (err) {
    return { ok: false, error: String(err) }
  }
}

function enqueueDayPostcard(app, record, previousRecord, promptLib, catalog) {
  return enqueueArtwork(app, record, previousRecord, "days", promptLib, catalog)
}

function enqueueOccasionPostcard(app, record, previousRecord, promptLib, catalog) {
  return enqueueArtwork(app, record, previousRecord, "occasions", promptLib, catalog)
}

function enqueueTryOn(app, travelerRecord, photograph, promptLib, catalog) {
  try {
    var prompts = promptLib || require("../artwork_prompt_lib.js")
    var cat = catalog || require("../catalog.js")
    var spec = (cat.TRYON_OF || {}).travelers
    if (!spec) return { ok: false, error: "TRYON_OF.travelers missing" }
    var subject = recordPlain(travelerRecord, spec)
    if (!subject || !subject.id) return { ok: false, error: "traveler is required" }
    var consent = fieldValue(travelerRecord, "likeness_consent")
    if (consent === undefined) consent = subject.likeness_consent
    var photoId = asId(photograph && (photograph.id || photograph))
    var sourceMedia = []
    if (photoId) sourceMedia.push(photoId)
    var garmentId = asId(photograph && (photograph.garment || photograph.garment_photo))
    if (garmentId) sourceMedia.push(garmentId)
    var row = {
      subject_collection: "travelers",
      subject_id: subject.id,
      role: "tryon",
      likeness_consent: consent,
      source_media: sourceMedia,
      input_sha256: photograph && photograph.input_sha256,
      prompt_override:
        (photograph && photograph.prompt_override) || "try-on from traveler photograph",
    }
    var pack = require("../artwork_style_pack.js")
    var style = (pack.styles && spec.style && pack.styles[spec.style]) || null
    var filled = prompts.fillArtworkCreate(row, spec, style, {})
    if (!filled.ok) {
      return { ok: false, error: (filled.errors || []).join(", ") }
    }
    var col = app && typeof app.findCollectionByNameOrId === "function"
      ? app.findCollectionByNameOrId("artworks")
      : null
    var RecType = globalThis.Record
    if (typeof RecType !== "function") {
      return { ok: false, error: "Record constructor unavailable" }
    }
    var rec = new RecType(col)
    rec.set("subject_collection", row.subject_collection)
    rec.set("subject_id", row.subject_id)
    rec.set("role", row.role)
    rec.set("scope", asId(subject.scope))
    rec.set("created_by", asId(subject.created_by))
    rec.set("subject_key", filled.subject_key)
    rec.set("prompt", filled.prompt)
    rec.set("negative", filled.negative)
    rec.set("prompt_source", filled.prompt_source)
    rec.set("prompt_hash", filled.prompt_hash)
    rec.set("prompt_version", filled.prompt_version)
    rec.set("style_version", filled.style_version)
    rec.set("seed", filled.seed)
    rec.set("attempt", filled.attempt)
    rec.set("status", filled.status)
    rec.set("source_media", filled.source_media)
    rec.set("input_sha256", filled.input_sha256)
    if (filled.bundle_key) rec.set("bundle_key", filled.bundle_key)
    if (app && typeof app.save === "function") app.save(rec)
    return { ok: true, skipped: false }
  } catch (err) {
    return { ok: false, error: String(err) }
  }
}

function rowPlain(record) {
  if (!record) return null
  return {
    id: asId(fieldValue(record, "id")),
    trip: asId(fieldValue(record, "trip")),
    subject_key: String(fieldValue(record, "subject_key") || ""),
    role: String(fieldValue(record, "role") || CAPTION_ROLE),
    status: String(fieldValue(record, "status") || ""),
    facts_hash: String(fieldValue(record, "facts_hash") || ""),
    text: String(fieldValue(record, "text") || ""),
  }
}

function sameKey(row, trip, subjectKey, role) {
  if (!row) return false
  if (trip && row.trip && row.trip !== trip) return false
  if (row.subject_key !== subjectKey) return false
  if (row.role !== (role || CAPTION_ROLE)) return false
  return true
}

function findPending(rows, trip, subjectKey, role) {
  var list = rows || []
  for (var i = 0; i < list.length; i++) {
    var row = rowPlain(list[i])
    if (!row) continue
    if (!sameKey(row, trip, subjectKey, role)) continue
    if (PENDING.indexOf(row.status) >= 0) return row
  }
  return null
}

function findLastGood(rows, trip, subjectKey, role) {
  var list = rows || []
  var hit = null
  for (var i = 0; i < list.length; i++) {
    var row = rowPlain(list[i])
    if (!row) continue
    if (!sameKey(row, trip, subjectKey, role)) continue
    if (LAST_GOOD.indexOf(row.status) < 0) continue
    if (!hit) hit = row
  }
  return hit
}

function decideEnqueue(input) {
  var opts = input || {}
  var rows = opts.rows || []
  var hash = String(opts.factsHash || "")
  var trip = opts.trip || ""
  var key = opts.subjectKey || ""
  var role = opts.role || CAPTION_ROLE
  var pending = findPending(rows, trip, key, role)
  if (pending) {
    if (pending.facts_hash === hash) return { action: "noop", id: pending.id }
    return { action: "restamp", id: pending.id }
  }
  var last = findLastGood(rows, trip, key, role)
  if (last && last.facts_hash === hash) return { action: "noop", id: last.id }
  if (last) return { action: "create", supersedes: last.id }
  return { action: "create" }
}

function loadCaptionRows(app, trip, subjectKey) {
  if (!app || typeof app.findAllRecords !== "function") {
    throw new Error("caption: findAllRecords unavailable")
  }
  var all
  try {
    all = app.findAllRecords("captions")
  } catch (err) {
    console.log("caption: caption list failed for " + subjectKey + ": " + err)
    throw err
  }
  var out = []
  for (var i = 0; all && i < all.length; i++) {
    var row = rowPlain(all[i])
    if (sameKey(row, trip, subjectKey, CAPTION_ROLE)) out.push(row)
  }
  return out
}

function buildContext(app, day, captionLib) {
  var lib = captionLib || require("../caption_lib.js")
  var tripId = day.trip
  var tripStart = ""
  if (tripId) {
    try {
      var trip = app.findRecordById("trips", tripId)
      tripStart = dateIso(fieldValue(trip, "start"))
    } catch (err) {
      tripStart = ""
    }
  }
  var siblingDays = []
  var allDays
  try {
    allDays = app.findAllRecords("days")
  } catch (err) {
    console.log("caption: sibling day list failed for " + day.id + ": " + err)
    throw err
  }
  for (var i = 0; allDays && i < allDays.length; i++) {
    if (asId(fieldValue(allDays[i], "trip")) === tripId) {
      siblingDays.push(dayPlain(allDays[i]))
    }
  }
  var occasions = []
  try {
    var allOcc = app.findAllRecords("occasions")
    for (var o = 0; o < allOcc.length; o++) {
      if (asId(fieldValue(allOcc[o], "day")) === day.id) {
        occasions.push({
          id: asId(fieldValue(allOcc[o], "id")),
          label: fieldValue(allOcc[o], "label"),
          kind: fieldValue(allOcc[o], "kind"),
          start: fieldValue(allOcc[o], "start"),
        })
      }
    }
  } catch (err) {
    occasions = []
  }
  return lib.deriveContext({
    row: day,
    tripStart: tripStart,
    siblingDays: siblingDays,
    occasions: occasions,
  })
}

function stampFilled(rec, filled, context, tripId, supersedes) {
  rec.set("trip", tripId)
  rec.set("subject_key", filled.subject_key)
  rec.set("status", filled.status)
  rec.set("facts_json", JSON.stringify(context))
  rec.set("facts_hash", filled.facts_hash || context.facts_hash)
  rec.set("prompt", filled.prompt)
  rec.set("prompt_source", filled.prompt_source)
  rec.set("prompt_hash", filled.prompt_hash)
  rec.set("prompt_version", filled.prompt_version)
  rec.set("voice_version", filled.voice_version)
  rec.set("provider_id", filled.provider_id)
  rec.set("model_id", filled.model_id)
  rec.set("seed", filled.seed)
  rec.set("attempt", filled.attempt)
  rec.set("params_json", filled.params_json)
  if (supersedes) rec.set("supersedes", String(supersedes))
}

function enqueueCaption(app, dayRecord, captionLib, catalog, collection) {
  try {
    var lib = captionLib || require("../caption_lib.js")
    var cat = catalog || require("../catalog.js")
    var name = collection || "days"
    var spec = (cat.CAPTION_OF || {})[name]
    if (!spec) return { ok: false, error: "CAPTION_OF." + name + " missing" }
    var day = dayPlain(dayRecord)
    if (!day || !day.id || !day.trip) return { ok: true, skipped: true }
    var context = buildContext(app, day, lib)
    var key = lib.subjectKey(name, day, spec)
    var rows = loadCaptionRows(app, day.trip, key)
    var decision = decideEnqueue({
      rows: rows,
      factsHash: context.facts_hash,
      trip: day.trip,
      subjectKey: key,
      role: CAPTION_ROLE,
    })
    if (decision.action === "noop") return { ok: true, skipped: true, action: "noop" }
    var voice = require("../caption_voice_pack.js")
    var merged = {
      subject_collection: name,
      subject_id: day.id,
      role: CAPTION_ROLE,
      date: day.date,
      kind: day.kind,
      place_name: day.place_name,
      country: day.country,
      currency: day.currency,
      segment_time_offset_min: day.segment_time_offset_min,
    }
    var filled = lib.fillCaptionCreate(merged, spec, voice, context, [])
    if (!filled.ok) return { ok: false, error: (filled.errors || []).join(", ") }
    if (decision.action === "restamp") {
      var rec = app.findRecordById("captions", decision.id)
      stampFilled(rec, filled, context, day.trip, "")
      app.save(rec)
      return { ok: true, skipped: false, action: "restamp", id: decision.id }
    }
    var col = app.findCollectionByNameOrId("captions")
    var RecType = globalThis.Record
    if (typeof RecType !== "function") {
      return { ok: false, error: "Record constructor unavailable" }
    }
    var created = new RecType(col)
    var body = thinCreateBodyFor(name, day, CAPTION_ROLE, decision.supersedes)
    created.set("subject_collection", body.subject_collection)
    created.set("subject_id", body.subject_id)
    created.set("role", body.role)
    created.set("scope", body.scope)
    created.set("created_by", body.created_by)
    stampFilled(created, filled, context, day.trip, decision.supersedes)
    app.save(created)
    return { ok: true, skipped: false, action: "create" }
  } catch (err) {
    return { ok: false, error: String(err) }
  }
}

function enqueueHeroCaption(app, dayRecord, captionLib, catalog) {
  return enqueueCaption(app, dayRecord, captionLib, catalog, "days")
}

function tagPart(result, label) {
  result.label = label
  return result
}

function afterWrite(app, collection, record, previous, event) {
  var api = module.exports
  var cat = require("../catalog.js")
  var parts = []
  if (event !== "delete") {
    if ((cat.ARTWORK_OF || {})[collection]) {
      parts.push(
        tagPart(api.enqueueArtwork(app, record, previous, collection), collection + " artwork")
      )
    }
    if ((cat.CAPTION_OF || {})[collection]) {
      parts.push(tagPart(api.enqueueCaption(app, record, null, cat, collection), collection + " caption"))
    }
  }
  var parentOf = (cat.PARENT_OF || {})[collection]
  if (parentOf && (cat.CAPTION_OF || {})[parentOf.collection]) {
    var parentRec = api.loadParentSubject(app, record, parentOf)
    if (parentRec) {
      parts.push(
        tagPart(api.enqueueCaption(app, parentRec, null, cat, parentOf.collection), collection + " caption")
      )
    }
  }
  var failed = null
  for (var p = 0; p < parts.length; p++) {
    if (parts[p] && parts[p].ok === false) {
      failed = parts[p]
      break
    }
  }
  var skipped = true
  for (var s = 0; s < parts.length; s++) {
    if (parts[s] && parts[s].skipped !== true) skipped = false
  }
  return {
    ok: !failed,
    skipped: !failed && skipped,
    error: failed ? failed.error : undefined,
    label: failed ? failed.label : undefined,
    parts: parts,
  }
}

function logFailures(out, name) {
  var parts = (out && out.parts) || []
  if (!parts.length && out && out.ok === false) parts = [out]
  for (var i = 0; i < parts.length; i++) {
    var part = parts[i]
    if (part && part.ok === false) {
      console.log((part.label || name || "enqueue") + ": enqueue failed: " + part.error)
    }
  }
}

function runHook(e, event) {
  var name = e.collection && e.collection.name
  var previous = null
  if (event === "update") {
    try {
      previous = e.record.original()
    } catch (err) {
      previous = null
    }
  }
  try {
    var out = module.exports.afterWrite(e.app, name, e.record, previous, event)
    logFailures(out, name)
  } catch (err) {
    console.log((name || "enqueue") + " enqueue: enqueue failed: " + err)
  }
}

module.exports = {
  LAST_GOOD: LAST_GOOD,
  LIVE_STATUSES: LIVE_STATUSES,
  PENDING: PENDING,
  ROLE: CAPTION_ROLE,
  afterWrite: afterWrite,
  asId: asId,
  buildContext: buildContext,
  dateIso: dateIso,
  dayFromRecord: dayFromRecord,
  dayPlain: dayPlain,
  decideEnqueue: decideEnqueue,
  enqueueArtwork: enqueueArtwork,
  enqueueCaption: enqueueCaption,
  enqueueDayPostcard: enqueueDayPostcard,
  enqueueHeroCaption: enqueueHeroCaption,
  enqueueOccasionPostcard: enqueueOccasionPostcard,
  enqueueTryOn: enqueueTryOn,
  fieldValue: fieldValue,
  findLastGood: findLastGood,
  findPending: findPending,
  liveDuplicateExists: liveDuplicateExists,
  loadCaptionRows: loadCaptionRows,
  loadParentDayFromOccasion: loadParentDayFromOccasion,
  loadParentSubject: loadParentSubject,
  occasionFromRecord: occasionFromRecord,
  recordPlain: recordPlain,
  rowPlain: rowPlain,
  runHook: runHook,
  sameKey: sameKey,
  shouldRequestArtwork: shouldRequestArtwork,
  shouldRequestDayArtwork: shouldRequestDayArtwork,
  shouldRequestOccasionArtwork: shouldRequestOccasionArtwork,
  thinCreateBody: thinCreateBody,
  getUniqueID: function (record) {
    return require("../artwork_prompt_lib.js").getUniqueID(record)
  },
}
