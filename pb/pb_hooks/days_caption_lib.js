/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure hero-caption enqueue / coalesce (Brief 09 K25).
 * Does not treat approved as a skip. Last-good and a refresh can coexist.
 */

var PENDING = ["requested", "generating", "review"]
var LAST_GOOD = ["approved", "published"]
var ROLE = "hero"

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

function rowPlain(record) {
  if (!record) return null
  return {
    id: asId(fieldValue(record, "id")),
    trip: asId(fieldValue(record, "trip")),
    subject_key: String(fieldValue(record, "subject_key") || ""),
    role: String(fieldValue(record, "role") || ROLE),
    status: String(fieldValue(record, "status") || ""),
    facts_hash: String(fieldValue(record, "facts_hash") || ""),
    text: String(fieldValue(record, "text") || ""),
  }
}

function sameKey(row, trip, subjectKey, role) {
  if (!row) return false
  if (trip && row.trip && row.trip !== trip) return false
  if (row.subject_key !== subjectKey) return false
  if (row.role !== (role || ROLE)) return false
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

/**
 * @returns {{ action: "noop"|"restamp"|"create", id?: string, supersedes?: string }}
 */
function decideEnqueue(input) {
  var opts = input || {}
  var rows = opts.rows || []
  var hash = String(opts.factsHash || "")
  var trip = opts.trip || ""
  var key = opts.subjectKey || ""
  var role = opts.role || ROLE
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

function thinCreateBody(day, supersedes) {
  var body = {
    subject_collection: "days",
    subject_id: day && day.id ? String(day.id) : "",
    role: ROLE,
    scope: asId(day && day.scope),
    created_by: asId(day && day.created_by),
  }
  if (supersedes) body.supersedes = String(supersedes)
  return body
}

function dateIso(val) {
  if (val == null || val === "") return ""
  if (typeof val === "string") return String(val).slice(0, 10)
  if (typeof val.toISOString === "function") return val.toISOString().slice(0, 10)
  return String(val).slice(0, 10)
}

function dayPlain(record) {
  if (!record) return null
  return {
    id: asId(fieldValue(record, "id")),
    date: dateIso(fieldValue(record, "date")),
    kind: fieldValue(record, "kind"),
    port_name: fieldValue(record, "port_name"),
    country: fieldValue(record, "country"),
    currency: fieldValue(record, "currency"),
    ship_time_offset_min: fieldValue(record, "ship_time_offset_min"),
    trip: asId(fieldValue(record, "trip")),
    scope: asId(fieldValue(record, "scope")),
    created_by: asId(fieldValue(record, "created_by")),
  }
}

/**
 * Fail closed (gap C4). An empty list means "no caption row"; a raise means the
 * list failed. The old body returned [] for both, so a database failure read as
 * "nothing pending" and enqueued a duplicate. denorm.pb.js uses the same
 * policy: log the real cause, then raise.
 */
function loadCaptionRows(app, trip, subjectKey) {
  if (!app || typeof app.findAllRecords !== "function") {
    throw new Error("days caption: findAllRecords unavailable")
  }
  var all
  try {
    all = app.findAllRecords("captions")
  } catch (err) {
    console.log("days caption: caption list failed for " + subjectKey + ": " + err)
    throw err
  }
  var out = []
  for (var i = 0; all && i < all.length; i++) {
    var row = rowPlain(all[i])
    if (sameKey(row, trip, subjectKey, ROLE)) out.push(row)
  }
  return out
}

function buildContext(app, day, captionLib) {
  var lib = captionLib || require("./caption_lib.js")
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
  // Fail loudly. The old fallback set siblingDays = [day], which silently
  // changed days_in_trip and the derived token, so the caption was written
  // from the wrong context and facts_hash did not reveal the substitution.
  var siblingDays = []
  var allDays
  try {
    allDays = app.findAllRecords("days")
  } catch (err) {
    console.log("days caption: sibling day list failed for " + day.id + ": " + err)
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
          id: asId(fieldValue(allOcc[o], "id") || allOcc[o].id),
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

function enqueueHeroCaption(app, dayRecord, captionLib, catalog) {
  try {
    var lib = captionLib || require("./caption_lib.js")
    var cat = catalog || require("./catalog.js")
    var spec = (cat.CAPTION_OF || {}).days
    if (!spec) return { ok: false, error: "CAPTION_OF.days missing" }
    var day = dayPlain(dayRecord)
    if (!day || !day.id || !day.trip) return { ok: true, skipped: true }
    var context = buildContext(app, day, lib)
    var key = lib.subjectKey("days", day, spec)
    var rows = loadCaptionRows(app, day.trip, key)
    var decision = decideEnqueue({
      rows: rows,
      factsHash: context.facts_hash,
      trip: day.trip,
      subjectKey: key,
      role: ROLE,
    })
    if (decision.action === "noop") return { ok: true, skipped: true, action: "noop" }
    var voice = require("./caption_voice_pack.js")
    var merged = {
      subject_collection: "days",
      subject_id: day.id,
      role: ROLE,
      date: day.date,
      kind: day.kind,
      port_name: day.port_name,
      country: day.country,
      currency: day.currency,
      ship_time_offset_min: day.ship_time_offset_min,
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
    var RecType = typeof Record !== "undefined" ? Record : globalThis.Record
    if (typeof RecType !== "function") {
      return { ok: false, error: "Record constructor unavailable" }
    }
    var created = new RecType(col)
    var body = thinCreateBody(day, decision.supersedes)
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

function loadParentDayFromOccasion(app, record) {
  var dayRef = fieldValue(record, "day")
  var dayId = asId(dayRef)
  if (!dayId) return null
  try {
    return app.findRecordById("days", dayId)
  } catch (err) {
    return null
  }
}

module.exports = {
  LAST_GOOD: LAST_GOOD,
  PENDING: PENDING,
  ROLE: ROLE,
  asId: asId,
  dateIso: dateIso,
  fieldValue: fieldValue,
  rowPlain: rowPlain,
  sameKey: sameKey,
  decideEnqueue: decideEnqueue,
  enqueueHeroCaption: enqueueHeroCaption,
  findLastGood: findLastGood,
  findPending: findPending,
  loadParentDayFromOccasion: loadParentDayFromOccasion,
  buildContext: buildContext,
  dayPlain: dayPlain,
  thinCreateBody: thinCreateBody,
  loadCaptionRows: loadCaptionRows,
}
