/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure day-artwork enqueue rules.
 * Live = requested, generating, review, approved, published.
 * A live row for country + port_name is a cache hit.
 */

var LIVE_STATUSES = [
  "requested",
  "generating",
  "review",
  "approved",
  "published",
]

var ROLE = "postcard"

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

function dayFromRecord(record) {
  if (!record) return null
  return {
    id: asId(fieldValue(record, "id") || record.id),
    port_name: fieldValue(record, "port_name"),
    country: fieldValue(record, "country"),
    kind: fieldValue(record, "kind"),
    date: fieldValue(record, "date"),
    scope: asId(fieldValue(record, "scope")),
    created_by: asId(fieldValue(record, "created_by")),
  }
}

function specAllowsPostcard(spec) {
  if (!spec || typeof spec !== "object") return false
  var roles = spec.roles
  if (!Array.isArray(roles)) return false
  return roles.indexOf(ROLE) >= 0
}

function factsChanged(day, previous) {
  if (!previous) return true
  var country = String(day && day.country != null ? day.country : "")
  var port = String(day && day.port_name != null ? day.port_name : "")
  var prevCountry = String(previous.country != null ? previous.country : "")
  var prevPort = String(previous.port_name != null ? previous.port_name : "")
  return country !== prevCountry || port !== prevPort
}

function liveDuplicateExists(rows, subjectKey, role) {
  if (!Array.isArray(rows) || !subjectKey) return false
  var wantRole = role || ROLE
  for (var i = 0; i < rows.length; i++) {
    var row = rows[i]
    if (!row) continue
    if (row.subject_key !== subjectKey) continue
    if (row.role !== wantRole) continue
    if (LIVE_STATUSES.indexOf(row.status) >= 0) return true
  }
  return false
}

function shouldRequestDayArtwork(day, spec, liveRows, previous) {
  if (!specAllowsPostcard(spec)) return false
  if (!day || !day.id) return false
  if (!factsChanged(day, previous)) return false
  var promptLib = require("./artwork_prompt_lib.js")
  var key = promptLib.subjectKey("days", day, spec)
  return !liveDuplicateExists(liveRows, key, ROLE)
}

function thinCreateBody(day) {
  return {
    subject_collection: "days",
    subject_id: day && day.id ? String(day.id) : "",
    role: ROLE,
    scope: asId(day && day.scope),
    created_by: asId(day && day.created_by),
  }
}

function liveStatusFilter() {
  return (
    "subject_key = {:k} && role = {:r} && (status = 'requested' || " +
    "status = 'generating' || status = 'review' || status = 'approved' || " +
    "status = 'published')"
  )
}

/**
 * Fail closed (gap C4). An empty list means "no live row"; a raise means the
 * lookup failed. The old body returned [] for both, so a database failure read
 * as "no duplicate" and enqueued a second artwork for a key that already had
 * one. denorm.pb.js uses the same policy: log the real cause, then raise.
 *
 * findRecordsByFilter returns an empty list when nothing matches, so the two
 * outcomes stay distinct. findFirstRecordByFilter raises on a miss, which is
 * what made the two indistinguishable.
 */
function loadLiveRows(app, key) {
  if (!app || typeof app.findRecordsByFilter !== "function") {
    throw new Error("days artwork: findRecordsByFilter unavailable")
  }
  var found
  try {
    found = app.findRecordsByFilter(
      "artworks",
      liveStatusFilter(),
      "",
      1,
      0,
      { k: key, r: ROLE }
    )
  } catch (err) {
    console.log("days artwork: live lookup failed for " + key + ": " + err)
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

function saveThinArtwork(app, day, spec, promptLib) {
  var pack = require("./artwork_style_pack.js")
  var styleName = spec && spec.style
  var style = styleName && pack.styles ? pack.styles[styleName] : null
  var body = thinCreateBody(day)
  var merged = {
    subject_collection: body.subject_collection,
    subject_id: body.subject_id,
    role: body.role,
    country: day.country,
    port_name: day.port_name,
    kind: day.kind,
    date: day.date,
  }
  var context = promptLib.contextFromSubject(merged)
  var filled = promptLib.fillArtworkCreate(merged, spec, style, context)
  if (!filled.ok) {
    return { ok: false, error: (filled.errors || []).join(", ") }
  }
  var col = app.findCollectionByNameOrId("artworks")
  var RecType = typeof Record !== "undefined" ? Record : globalThis.Record
  if (typeof RecType !== "function") {
    return { ok: false, error: "Record constructor unavailable" }
  }
  var rec = new RecType(col)
  rec.set("subject_collection", body.subject_collection)
  rec.set("subject_id", body.subject_id)
  rec.set("role", body.role)
  rec.set("scope", body.scope)
  rec.set("created_by", body.created_by)
  // app.save skips onRecordCreateRequest. Stamp the same fields as artwork.pb.js.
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
  if (filled.bundle_key) rec.set("bundle_key", filled.bundle_key)
  app.save(rec)
  return { ok: true, skipped: false }
}

function enqueueDayPostcard(app, record, previousRecord, promptLib, catalog) {
  try {
    var prompts = promptLib || require("./artwork_prompt_lib.js")
    var cat = catalog || require("./catalog.js")
    var spec = (cat.ARTWORK_OF || {}).days
    var day = dayFromRecord(record)
    var previous = previousRecord ? dayFromRecord(previousRecord) : null
    if (!shouldRequestDayArtwork(day, spec, [], previous)) {
      return { ok: true, skipped: true }
    }
    var key = prompts.subjectKey("days", day, spec)
    var live = loadLiveRows(app, key)
    if (!shouldRequestDayArtwork(day, spec, live, previous)) {
      return { ok: true, skipped: true }
    }
    return saveThinArtwork(app, day, spec, prompts)
  } catch (err) {
    return { ok: false, error: String(err) }
  }
}

module.exports = {
  LIVE_STATUSES: LIVE_STATUSES,
  liveDuplicateExists: liveDuplicateExists,
  shouldRequestDayArtwork: shouldRequestDayArtwork,
  thinCreateBody: thinCreateBody,
  dayFromRecord: dayFromRecord,
  enqueueDayPostcard: enqueueDayPostcard,
}
