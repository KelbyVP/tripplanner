/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure artwork prompt library (Brief 08).
 * No database, no clock, no network, no randomness.
 * Requires only artwork_style_pack.js and catalog.js.
 */

var catalog = require("./catalog.js")
var dayKinds = require("./day_kinds_lib.js")

var ACTIVE_ARTWORK_PACK_VERSION = "2026.08.1"

function loadPack() {
  return require("./artwork_style_pack.js")
}

function factPhrases() {
  var pack = loadPack()
  return (pack && pack.fact_phrases) || {}
}

function renderFact(name, value) {
  var spec = factPhrases()[name]
  if (!spec) return ""
  if (spec.mode === "value") return value == null ? "" : String(value)
  if (spec.mode === "empty") return ""
  if (spec.mode === "map") {
    var values = spec.values || {}
    return Object.prototype.hasOwnProperty.call(values, value) ? String(values[value]) : ""
  }
  if (spec.mode === "wrap") {
    if (value == null || String(value) === "") return ""
    var text = String(value).replace(/\s*\/\s*/g, " and ")
    return String(spec.before || "") + text + String(spec.after || "")
  }
  return ""
}

var LEGAL_TRANSITIONS = {
  requested: { generating: true, failed: true },
  generating: { review: true, approved: true, failed: true, requested: true },
  review: { approved: true, rejected: true },
  approved: { published: true },
  published: { superseded: true },
}

var SUBJECT_IDENTITY_FIELDS = [
  "subject_collection",
  "subject_id",
  "role",
  "subject_key",
]

var WORKER_ONLY_FIELDS = [
  "provider_id",
  "model_id",
  "params_json",
  "image_sha256",
  "width",
  "height",
]

var TIME_OF_DAY = {
  dinner: "evening",
  show: "evening",
  pool: "late afternoon",
  lunch: "midday",
  excursion: "morning",
}

var PROVENANCE_FIELDS = [
  "prompt",
  "prompt_hash",
  "prompt_version",
  "style_version",
  "provider_id",
  "model_id",
  "seed",
  "params_json",
  "source_media",
  "input_sha256",
]

// sha256 of empty input bytes. Text-only rows pin "no photo" so approve can pass.
var EMPTY_INPUT_SHA256 =
  "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"

function stableStringify(value) {
  if (value === null || typeof value !== "object") {
    return JSON.stringify(value)
  }
  if (Array.isArray(value)) {
    var parts = []
    for (var i = 0; i < value.length; i++) parts.push(stableStringify(value[i]))
    return "[" + parts.join(",") + "]"
  }
  var keys = Object.keys(value).sort()
  var out = []
  for (var k = 0; k < keys.length; k++) {
    out.push(JSON.stringify(keys[k]) + ":" + stableStringify(value[keys[k]]))
  }
  return "{" + out.join(",") + "}"
}

function sha256WithBackend(text, backend) {
  if (backend && backend.node) {
    var crypto = require("crypto")
    return crypto.createHash("sha256").update(String(text)).digest("hex")
  }
  if (backend && backend.security && backend.security.sha256) {
    return backend.security.sha256(String(text))
  }
  throw new Error("sha256 unavailable")
}

function sha256Hex(text) {
  // Never require("crypto") in the PocketBase JSVM: that abort is
  // uncatchable and the client sees a generic 400.
  var isNode =
    typeof process !== "undefined" &&
    process.versions &&
    process.versions.node
  return sha256WithBackend(String(text), {
    node: isNode,
    security: typeof $security !== "undefined" ? $security : null,
  })
}

function sha256Bytes(buf) {
  if (!buf || buf.length < 1) return ""
  var isNode =
    typeof process !== "undefined" &&
    process.versions &&
    process.versions.node
  if (isNode) {
    var crypto = require("crypto")
    return crypto.createHash("sha256").update(buf).digest("hex")
  }
  throw new Error("sha256 unavailable")
}

function isEmptyValue(v) {
  return v == null || v === ""
}

function subjectFacts(collection, row, spec) {
  if (!row || !spec || !Array.isArray(spec.facts)) return []
  var out = []
  for (var i = 0; i < spec.facts.length; i++) {
    var name = spec.facts[i]
    var value = row[name]
    if (isEmptyValue(value)) continue
    out.push({ name: name, value: value })
  }
  return out
}

function slugPart(value) {
  if (value == null) return ""
  var s = String(value).toLowerCase()
  if (s.normalize) s = s.normalize("NFD").replace(/[\u0300-\u036f]/g, "")
  s = s.replace(/[^a-z0-9]+/g, "-").replace(/-+/g, "-").replace(/^-|-$/g, "")
  return s
}

function getUniqueID(record) {
  if (!record) return ""
  if (typeof record.get === "function") {
    try {
      var fromGet = record.get("id")
      if (fromGet && typeof fromGet === "object" && fromGet.id)
        return String(fromGet.id)
      if (fromGet) return String(fromGet)
    } catch (err) {
      // PocketBase models expose id on the object, not always via get("id").
    }
  }
  var raw = record.id
  if (raw && typeof raw === "object" && raw.id) return String(raw.id)
  if (raw) return String(raw)
  return ""
}

function subjectKeyFieldValue(row, name) {
  if (name === "id") return getUniqueID(row)
  var value = row && row[name]
  if (value && typeof value === "object" && value.id) return String(value.id)
  return value
}

function subjectKey(collection, row, spec) {
  var fields = (spec && spec.subjectKey) || []
  var parts = []
  for (var i = 0; i < fields.length; i++) {
    parts.push(slugPart(subjectKeyFieldValue(row, fields[i])))
  }
  return String(collection || "") + ":" + parts.join("/")
}

function isRecordIdOccasionKey(subjectKeyValue, subjectId) {
  if (!subjectKeyValue) return false
  var text = String(subjectKeyValue)
  if (text.indexOf("occasions:") !== 0) return false
  var rest = text.slice("occasions:".length)
  if (!rest || rest.indexOf("/") >= 0) return false
  if (subjectId == null || subjectId === "") return true
  return rest === slugPart(subjectId) || rest === String(subjectId)
}

function artworkField(row, name) {
  if (!row) return undefined
  if (typeof row.get === "function") {
    try {
      return row.get(name)
    } catch (err) {
      return row[name]
    }
  }
  return row[name]
}

function occasionPlainFromRecord(occasion) {
  if (!occasion) return null
  if (typeof occasion.get !== "function") return occasion
  var day = occasion.get("day")
  if (day && typeof day === "object" && day.id) day = String(day.id)
  return {
    id: occasion.id || occasion.get("id"),
    day: day,
    start: occasion.get("start"),
    label: occasion.get("label"),
  }
}

function rekeyOccasionArtworkRow(row, occasion, spec, takenKeys) {
  if (!row) return row
  var collection = artworkField(row, "subject_collection")
  var oldKey = artworkField(row, "subject_key")
  var subjectId = artworkField(row, "subject_id")
  if (collection !== "occasions") return row
  if (!isRecordIdOccasionKey(oldKey, subjectId)) return row
  if (!occasion) return row
  var next = subjectKey("occasions", occasion, spec)
  if (!next || next === oldKey) return row
  if (takenKeys && takenKeys[next]) return row
  if (typeof row.set === "function") {
    row.set("subject_key", next)
    return row
  }
  var copy = {}
  var keys = Object.keys(row)
  for (var i = 0; i < keys.length; i++) copy[keys[i]] = row[keys[i]]
  copy.subject_key = next
  return copy
}

function listArtworkRecords(app) {
  if (typeof app.findRecordsByFilter === "function") {
    try {
      return { ok: true, rows: app.findRecordsByFilter(
        "artworks",
        "subject_collection = 'occasions'",
        "",
        500,
        0
      ) || [] }
    } catch (err) {
      if (typeof app.findAllRecords !== "function") {
        return { ok: false, error: String(err), rows: [] }
      }
    }
  }
  if (typeof app.findAllRecords === "function") {
    try {
      return { ok: true, rows: app.findAllRecords("artworks") || [] }
    } catch (err) {
      return { ok: false, error: String(err), rows: [] }
    }
  }
  return { ok: false, error: "artwork list unavailable", rows: [] }
}

function rekeyOccasionArtworksOnApp(app, spec) {
  if (!app) return { ok: false, error: "artwork list unavailable", updated: 0 }
  var listed = listArtworkRecords(app)
  if (!listed.ok) return { ok: false, error: listed.error, updated: 0 }
  var catalogSpec = spec
  if (!catalogSpec) {
    catalogSpec = require("./catalog.js").ARTWORK_OF.occasions
  }
  var arts = listed.rows
  var taken = {}
  var i
  for (i = 0; i < arts.length; i++) {
    var existing = artworkField(arts[i], "subject_key")
    if (existing) taken[String(existing)] = true
  }
  var updated = 0
  for (i = 0; i < arts.length; i++) {
    var row = arts[i]
    if (!row) continue
    var subjectId = artworkField(row, "subject_id")
    var occasion = null
    if (subjectId && app && typeof app.findRecordById === "function") {
      try {
        occasion = occasionPlainFromRecord(app.findRecordById("occasions", subjectId))
      } catch (err) {
        occasion = null
      }
    }
    var before = artworkField(row, "subject_key")
    var nextRow = rekeyOccasionArtworkRow(row, occasion, catalogSpec, taken)
    var after = artworkField(nextRow, "subject_key")
    if (after && after !== before) {
      if (app && typeof app.save === "function") app.save(nextRow)
      taken[after] = true
      updated += 1
    }
  }
  return { ok: true, updated: updated }
}

function nonEmpty(s) {
  return s != null && String(s) !== ""
}

function derivePrompt(facts, style, context) {
  var list = Array.isArray(facts) ? facts : []
  var subjectBits = []
  for (var i = 0; i < list.length; i++) {
    var phrase = renderFact(list[i].name, list[i].value)
    if (nonEmpty(phrase)) subjectBits.push(phrase)
  }
  var ctx = context || {}
  var contextBits = []
  if (nonEmpty(ctx.season)) contextBits.push(ctx.season)
  if (nonEmpty(ctx.timeOfDay)) contextBits.push(ctx.timeOfDay)
  if (nonEmpty(ctx.place)) contextBits.push(ctx.place)
  var palette = (style && Array.isArray(style.palette)) ? style.palette : []
  var palettePhrase = palette.length ? "palette: " + palette.join(", ") : ""
  var composition = nonEmpty(ctx.composition) ? ctx.composition : (style && style.composition)
  var parts = [
    subjectBits.join(", "),
    contextBits.join(", "),
    style && style.medium,
    composition,
    style && style.line,
    palettePhrase,
  ].filter(nonEmpty)
  var pack = loadPack()
  return {
    prompt: parts.join(", "),
    negative: pack.negative,
  }
}

function curatedPrompt(row, spec, pack) {
  if (!pack || !pack.curated) return ""
  var key = row && row.subject_key
  if (!key) key = subjectKey(row && row.subject_collection, row, spec)
  if (!key) return ""
  var value = pack.curated[key]
  return nonEmpty(value) ? String(value) : ""
}

function resolvePrompt(row, spec, style, context, packOverride) {
  var pack = packOverride || loadPack()
  var negative = pack.negative
  if (row && nonEmpty(row.prompt_override)) {
    return { prompt: String(row.prompt_override), negative: negative, source: "override" }
  }
  var curated = curatedPrompt(row, spec, pack)
  if (curated) {
    return { prompt: curated, negative: negative, source: "curated" }
  }
  var facts = subjectFacts(row && row.subject_collection, row, spec)
  var derived = derivePrompt(facts, style, context)
  return { prompt: derived.prompt, negative: negative || derived.negative, source: "derived" }
}

function fieldValue(subject, name) {
  if (!subject) return undefined
  if (typeof subject.get === "function") return subject.get(name)
  return subject[name]
}

function copySubjectFacts(target, subject, spec) {
  var dest = target || {}
  var names = []
  var facts = (spec && spec.facts) || []
  var keys = (spec && spec.subjectKey) || []
  var seen = {}
  for (var i = 0; i < facts.length; i++) {
    if (!seen[facts[i]]) {
      seen[facts[i]] = true
      names.push(facts[i])
    }
  }
  for (var k = 0; k < keys.length; k++) {
    if (!seen[keys[k]]) {
      seen[keys[k]] = true
      names.push(keys[k])
    }
  }
  if (!subject) return dest
  for (var n = 0; n < names.length; n++) {
    var name = names[n]
    var v = name === "id" ? getUniqueID(subject) : fieldValue(subject, name)
    if (v && typeof v.toISOString === "function") {
      dest[name] = String(v.toISOString()).slice(0, 10)
    } else if (v && typeof v === "object" && v.id) {
      dest[name] = String(v.id)
    } else {
      dest[name] = v
    }
  }
  return dest
}

function monthOf(date) {
  var s = String(date || "")
  var m = parseInt(s.slice(5, 7), 10)
  return isFinite(m) ? m : 0
}

function seasonFromDate(date) {
  var m = monthOf(date)
  if (m === 9 || m === 10) return "early autumn light"
  if (m === 11) return "late autumn light"
  if (m === 12 || m === 1 || m === 2) return "winter light"
  if (m === 3 || m === 4 || m === 5) return "spring light"
  if (m === 6 || m === 7 || m === 8) return "summer light"
  return ""
}

function timeOfDayFromStart(start) {
  var s = String(start || "")
  var m = /^(\d{1,2}):(\d{2})/.exec(s)
  if (!m) return ""
  var h = parseInt(m[1], 10)
  if (h > 23) return ""
  if (h < 11) return "morning"
  if (h < 14) return "midday"
  if (h < 17) return "late afternoon"
  return "evening"
}

function timeOfDayForKind(kind, start, packOverride) {
  var loaded = dayKinds.loadDayKinds(packOverride)
  var row = loaded.ok ? dayKinds.kindRow(loaded.pack, kind) : { ok: false }
  if (row.ok) {
    return "morning"
  }
  if (kind && TIME_OF_DAY[kind]) return TIME_OF_DAY[kind]
  return timeOfDayFromStart(start)
}

function contextFromSubject(row, packOverride) {
  var out = {}
  var season = seasonFromDate(row && row.date)
  if (nonEmpty(season)) out.season = season
  var kind = row && row.kind
  var tod = timeOfDayForKind(kind, row && row.start, packOverride)
  if (nonEmpty(tod)) out.timeOfDay = tod
  return out
}

function contextFromOccasion(row) {
  var out = {}
  var season = seasonFromDate(row && row.date)
  if (nonEmpty(season)) out.season = season
  var tod = timeOfDayFromStart(row && row.start)
  if (nonEmpty(tod)) out.timeOfDay = tod
  if (nonEmpty(row && row.place_name)) {
    out.place = "set in " + String(row.place_name)
    if (nonEmpty(row.date)) out.place += " on " + String(row.date)
  }
  var spec = catalog.ARTWORK_OF && catalog.ARTWORK_OF.occasions
  if (spec && nonEmpty(spec.composition)) out.composition = String(spec.composition)
  return out
}

function enrichOccasionFromDay(merged, dayRow) {
  var dest = merged || {}
  if (!dayRow) return dest
  var port = fieldValue(dayRow, "place_name")
  var country = fieldValue(dayRow, "country")
  var date = fieldValue(dayRow, "date")
  var trip = fieldValue(dayRow, "trip")
  if (!isEmptyValue(port)) dest.place_name = port
  if (!isEmptyValue(country)) dest.country = country
  if (date && typeof date.toISOString === "function") {
    dest.date = String(date.toISOString()).slice(0, 10)
  } else if (!isEmptyValue(date)) {
    dest.date = date
  }
  if (trip && typeof trip === "object" && trip.id) dest.trip = String(trip.id)
  else if (!isEmptyValue(trip)) dest.trip = trip
  return dest
}

function dayNumber(tripStart, date) {
  if (!tripStart || !date) return 0
  var a = Date.parse(String(tripStart).slice(0, 10) + "T00:00:00Z")
  var b = Date.parse(String(date).slice(0, 10) + "T00:00:00Z")
  if (!isFinite(a) || !isFinite(b)) return 0
  return Math.round((b - a) / 86400000) + 1
}

function deriveBundleKey(row) {
  if (row && nonEmpty(row.bundle_key)) return String(row.bundle_key)
  var n = dayNumber(row && (row.trip_start || row.tripStart), row && row.date)
  var slug = slugPart(row && row.place_name)
  if (!slug) slug = slugPart(row && row.kind)
  if (!slug && row && row.subject_key) {
    var sk = String(row.subject_key)
    var tail = sk.includes(":") ? sk.slice(sk.indexOf(":") + 1) : sk
    var last = tail.split("/").pop()
    slug = slugPart(last)
  }
  if (!slug) slug = "artwork"
  if (n > 0) return "day" + n + "-" + slug
  return slug
}

function readPromptContext(source) {
  if (!source || typeof source !== "object") return {}
  var ctx = source.context
  if (typeof ctx === "string") {
    try {
      ctx = JSON.parse(ctx)
    } catch (err) {
      return {}
    }
  }
  if (ctx && typeof ctx === "object" && !Array.isArray(ctx)) {
    return ctx
  }
  var out = {}
  if (nonEmpty(source.season)) out.season = source.season
  if (nonEmpty(source.timeOfDay)) out.timeOfDay = source.timeOfDay
  return out
}

function promptHash(prompt, negative) {
  return sha256Hex(stableStringify({ negative: negative, prompt: prompt }))
}

function normalizeAttempt(value) {
  if (value == null || value === "" || value === 0) return 1
  var n = Number(value)
  if (!isFinite(n) || n < 1) return 1
  return n
}

function imagePresent(row) {
  if (!row) return false
  var img = row.image
  if (img == null || img === "") return false
  if (Array.isArray(img) && img.length < 1) return false
  return true
}

function seedFor(subjectKeyValue, role, hash, attempt) {
  var hex = sha256Hex(
    stableStringify({
      attempt: attempt,
      promptHash: hash,
      role: role,
      subjectKey: subjectKeyValue,
    })
  )
  return parseInt(hex.slice(0, 8), 16) >>> 0
}

function fillArtworkCreate(row, spec, style, context, packOverride) {
  var check = validateRequest(row, spec, style, packOverride)
  if (!check.ok) return check
  var pack = packOverride || loadPack()
  var key = subjectKey(row && row.subject_collection, row, spec)
  var resolved = resolvePrompt(row, spec, style, context || {}, pack)
  var hash = promptHash(resolved.prompt, resolved.negative)
  var attempt = normalizeAttempt(row && row.attempt)
  var seed = seedFor(key, row && row.role, hash, attempt)
  var status = "requested"
  var promptVersion = pack.prompt_version
  var styleVersion = pack.pack_version
  var pins = defaultInputPins(row)
  return {
    ok: true,
    errors: [],
    subject_key: key,
    bundle_key: deriveBundleKey({
      bundle_key: row && row.bundle_key,
      date: row && row.date,
      place_name: row && row.place_name,
      kind: row && row.kind,
      trip_start: row && (row.trip_start || row.tripStart),
      subject_key: key,
    }),
    role: row.role,
    status: status,
    prompt: resolved.prompt,
    negative: resolved.negative,
    prompt_source: resolved.source,
    prompt_hash: hash,
    prompt_version: promptVersion,
    style_version: styleVersion,
    seed: seed,
    attempt: attempt,
    source_media: pins.source_media,
    input_sha256: pins.input_sha256,
  }
}

function defaultInputPins(row) {
  var media = row && Array.isArray(row.source_media) ? row.source_media : []
  var sha =
    row && nonEmpty(row.input_sha256) ? String(row.input_sha256) : EMPTY_INPUT_SHA256
  return { source_media: media, input_sha256: sha }
}

function likenessConsentRecorded(value) {
  var consent = value
  if (typeof consent === "string") {
    var text = String(consent).trim()
    if (!text) return false
    try {
      consent = JSON.parse(text)
    } catch (err) {
      return false
    }
  }
  if (!consent || typeof consent !== "object" || Array.isArray(consent)) return false
  if (Object.prototype.hasOwnProperty.call(consent, "granted") && consent.granted !== true) {
    return false
  }
  return Object.keys(consent).length > 0
}

function knownArtworkSubject(collection) {
  if (!collection) return false
  if (Object.prototype.hasOwnProperty.call(catalog.ARTWORK_OF || {}, collection)) return true
  return Object.prototype.hasOwnProperty.call(catalog.TRYON_OF || {}, collection)
}

function needsLikenessConsent(row, spec) {
  if (spec && spec.consentGate === "likeness") return true
  // A try-on job without a catalog gate still needs a recorded grant.
  return !!(row && row.role === "tryon")
}

function validateRequest(row, spec, style, packOverride) {
  var errors = []
  if (row == null) {
    errors.push("row is null or undefined")
    return { ok: false, errors: errors }
  }
  var collection = row.subject_collection
  if (!knownArtworkSubject(collection)) {
    errors.push("subject_collection is not a known artwork subject")
  }
  if (isEmptyValue(row.subject_id)) {
    errors.push("subject_id is empty")
  }
  var roles = (spec && spec.roles) || []
  if (!row.role || roles.indexOf(row.role) < 0) {
    errors.push("role is not in spec.roles")
  }
  var recipes = (packOverride || loadPack()).roles || {}
  var tryOn = needsLikenessConsent(row, spec)
  if (!tryOn && (!row.role || !recipes[row.role])) {
    errors.push("role has no recipe in the pack")
  }
  if (tryOn && !likenessConsentRecorded(row.likeness_consent)) {
    errors.push("no recorded likeness consent")
  }
  if (tryOn) {
    if (!Array.isArray(row.source_media) || row.source_media.length < 1) {
      errors.push("try-on source_media is empty")
    }
    if (isEmptyValue(row.input_sha256)) {
      errors.push("try-on input_sha256 is empty")
    }
  }
  var resolved = resolvePrompt(row, spec, style, {}, packOverride)
  if (!nonEmpty(resolved.prompt)) {
    errors.push("resolved prompt is empty")
  }
  return { ok: errors.length === 0, errors: errors }
}

function nextStatusAllowed(from, to) {
  var node = LEGAL_TRANSITIONS[from]
  if (!node) return false
  return !!node[to]
}

function fieldPresent(row, name) {
  if (!row || !Object.prototype.hasOwnProperty.call(row, name)) return false
  var v = row[name]
  if (v == null || v === "") return false
  return true
}

function provenanceComplete(row) {
  var missing = []
  for (var i = 0; i < PROVENANCE_FIELDS.length; i++) {
    var name = PROVENANCE_FIELDS[i]
    if (!fieldPresent(row, name) && !(name === "seed" && row && typeof row.seed === "number")) {
      missing.push(name)
    }
  }
  return { ok: missing.length === 0, missing: missing }
}

function validateArtworkOf(table, schema, pack) {
  var issues = []
  var t = table || {}
  var keys = Object.keys(t)
  for (var i = 0; i < keys.length; i++) {
    var name = keys[i]
    var spec = t[name] || {}
    var col = schema && schema[name]
    if (!col) {
      issues.push("unknown collection " + name)
      continue
    }
    if (!col.hasScope) {
      issues.push("unscoped collection " + name)
    }
    var facts = spec.facts
    if (!Array.isArray(facts) || facts.length < 1) {
      issues.push("empty facts list for " + name)
    } else {
      var fields = col.fields || []
      for (var f = 0; f < facts.length; f++) {
        if (fields.indexOf(facts[f]) < 0) {
          issues.push("unknown field " + facts[f] + " on " + name)
        }
      }
    }
    var roles = spec.roles || []
    var recipes = (pack && pack.roles) || {}
    for (var r = 0; r < roles.length; r++) {
      if (!recipes[roles[r]]) {
        issues.push("unknown role " + roles[r])
      }
    }
    var styles = (pack && pack.styles) || {}
    var styleName = spec.style
    if (!styleName || !styles[styleName]) {
      issues.push("unknown style " + (styleName || "(missing)"))
    }
    var keyFields = spec.subjectKey || []
    var colFields = col.fields || []
    for (var k = 0; k < keyFields.length; k++) {
      if (keyFields[k] === "id") continue
      if (colFields.indexOf(keyFields[k]) < 0) {
        issues.push("unknown subjectKey field " + keyFields[k] + " on " + name)
      }
    }
  }
  return { ok: issues.length === 0, issues: issues }
}

function leaseClaimAllowed(existing, incoming, now) {
  if (!existing) return { ok: true }
  if (!incoming || incoming.status !== "generating") return { ok: true }
  if (existing.status !== "generating") return { ok: true }
  if (!nonEmpty(existing.lease_token)) return { ok: true }
  var t = now instanceof Date ? now : new Date(now || Date.now())
  if (!existing.lease_expires) return { ok: false, error: "lease held" }
  var exp = existing.lease_expires instanceof Date
    ? existing.lease_expires
    : new Date(existing.lease_expires)
  if (!isFinite(exp.getTime())) return { ok: false, error: "lease held" }
  if (exp.getTime() <= t.getTime()) return { ok: true }
  if (String(existing.lease_token) === String(incoming.lease_token || "")) {
    return { ok: true }
  }
  return { ok: false, error: "lease held" }
}

function reproduceCheck(row, spec, style, context) {
  var ctx = context
  if (!ctx || (!nonEmpty(ctx.season) && !nonEmpty(ctx.timeOfDay))) {
    ctx = contextFromSubject(row)
  }
  var resolved = resolvePrompt(row, spec, style, ctx)
  var expected = promptHash(resolved.prompt, resolved.negative)
  var stored = row && row.prompt_hash
  return { ok: expected === stored, expected: expected, stored: stored }
}

module.exports = {
  ACTIVE_ARTWORK_PACK_VERSION: ACTIVE_ARTWORK_PACK_VERSION,
  PROVENANCE_FIELDS: PROVENANCE_FIELDS,
  SUBJECT_IDENTITY_FIELDS: SUBJECT_IDENTITY_FIELDS,
  WORKER_ONLY_FIELDS: WORKER_ONLY_FIELDS,
  subjectFacts: subjectFacts,
  subjectKey: subjectKey,
  isRecordIdOccasionKey: isRecordIdOccasionKey,
  rekeyOccasionArtworkRow: rekeyOccasionArtworkRow,
  rekeyOccasionArtworksOnApp: rekeyOccasionArtworksOnApp,
  getUniqueID: getUniqueID,
  slugPart: slugPart,
  derivePrompt: derivePrompt,
  resolvePrompt: resolvePrompt,
  copySubjectFacts: copySubjectFacts,
  readPromptContext: readPromptContext,
  contextFromSubject: contextFromSubject,
  contextFromOccasion: contextFromOccasion,
  enrichOccasionFromDay: enrichOccasionFromDay,
  deriveBundleKey: deriveBundleKey,
  renderFact: renderFact,
  promptHash: promptHash,
  seedFor: seedFor,
  EMPTY_INPUT_SHA256: EMPTY_INPUT_SHA256,
  defaultInputPins: defaultInputPins,
  fillArtworkCreate: fillArtworkCreate,
  likenessConsentRecorded: likenessConsentRecorded,
  validateRequest: validateRequest,
  nextStatusAllowed: nextStatusAllowed,
  provenanceComplete: provenanceComplete,
  reproduceCheck: reproduceCheck,
  validateArtworkOf: validateArtworkOf,
  leaseClaimAllowed: leaseClaimAllowed,
  stableStringify: stableStringify,
  sha256WithBackend: sha256WithBackend,
  sha256Bytes: sha256Bytes,
  imagePresent: imagePresent,
  normalizeAttempt: normalizeAttempt,
}
