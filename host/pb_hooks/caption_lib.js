/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure caption library (Brief 09).
 * No database, no clock, no network, no randomness.
 * Spec-injected. No catalog or artwork prompt imports.
 */
var hashLib = require("./hash_lib.js")
var dayKindLib = require("./day_kind_lib.js")

var ACTIVE_CAPTION_PACK_VERSION = "2026.08.1"

function loadVoice(packOverride) {
  return packOverride || require("./caption_voice_pack.js")
}

function loadClimate() {
  return require("./packing_climate_pack.js")
}

var LEGAL_TRANSITIONS = {
  requested: { generating: true, failed: true },
  generating: { review: true, approved: true, failed: true, requested: true },
  review: { approved: true, rejected: true, requested: true },
  approved: { published: true, superseded: true },
  published: { superseded: true },
}

var PROVENANCE_FIELDS = [
  "prompt",
  "prompt_hash",
  "prompt_version",
  "voice_version",
  "provider_id",
  "model_id",
  "seed",
  "params_json",
]

var LIVE_LEDGER_STATUS = {
  requested: true,
  generating: true,
  review: true,
  approved: true,
  published: true,
}

// One copy of the hashing primitives, shared with artwork_prompt_lib.js. See
// hash_lib.js for why they are not held twice.
var stableStringify = hashLib.stableStringify
var sha256WithBackend = hashLib.sha256WithBackend
var sha256Hex = hashLib.sha256Hex

function isEmptyValue(v) {
  return v == null || v === ""
}

function nonEmpty(s) {
  return s != null && String(s) !== ""
}

function stripAccents(value) {
  var s = String(value == null ? "" : value).toLowerCase()
  if (s.normalize) s = s.normalize("NFD").replace(/[\u0300-\u036f]/g, "")
  return s
}

function slugPart(value) {
  if (value == null) return ""
  var s = stripAccents(value)
  s = s.replace(/[^a-z0-9]+/g, "-").replace(/-+/g, "-").replace(/^-|-$/g, "")
  return s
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

function subjectKey(collection, row, spec) {
  var fields = (spec && spec.subjectKey) || []
  var parts = []
  for (var i = 0; i < fields.length; i++) {
    parts.push(slugPart(row && row[fields[i]]))
  }
  return String(collection || "") + ":" + parts.join("/")
}

/**
 * The voice slot for a day kind (C43).
 *
 * The four-name list this replaced was the cruise itinerary written out, and
 * every other kind fell through to "port" - so a road trip's driving day was
 * captioned with the port slot's instruction, "one sensory or activity fact.
 * Not the place name. Not 'ashore in'." The voice pack now declares a slot for
 * every day kind the vocabulary has, `sync-caption-voice.mjs` refuses a pack
 * that leaves one out, and `default_slot` is the fail-closed answer for a kind
 * no column can hold.
 */
function slotOf(kind, packOverride) {
  var voice = loadVoice(packOverride)
  var key = String(kind == null ? "" : kind)
  return Object.prototype.hasOwnProperty.call(voice.slots, key)
    ? key
    : voice.default_slot
}

function captionDayIndex(tripStart, date) {
  if (!tripStart || !date) return 0
  var a = Date.parse(String(tripStart).slice(0, 10) + "T00:00:00Z")
  var b = Date.parse(String(date).slice(0, 10) + "T00:00:00Z")
  if (!isFinite(a) || !isFinite(b)) return 0
  return Math.round((b - a) / 86400000) + 1
}

function seasonFromDate(date) {
  var raw = String(date || "")
  var m = Number(raw.slice(5, 7))
  if (!isFinite(m) || m < 1) return ""
  if (m === 9 || m === 10) return "early autumn light"
  if (m === 11) return "late autumn light"
  if (m === 12 || m === 1 || m === 2) return "winter light"
  if (m === 3 || m === 4 || m === 5) return "spring light"
  if (m === 6 || m === 7 || m === 8) return "summer light"
  return ""
}

function climateWords(band) {
  if (!band || typeof band !== "object") return []
  var out = []
  if (band.precip_likely) out.push("wet")
  var t = Number(band.t_high_c)
  var temp = "warm"
  if (isFinite(t)) {
    if (t <= 12) temp = "cold"
    else if (t <= 15) temp = "cool"
    else if (t <= 22) temp = "mild"
    else temp = "warm"
  }
  out.push(temp)
  var tags = band.port_tags
  if (out.length < 2 && Array.isArray(tags)) {
    for (var i = 0; i < tags.length; i++) {
      if (tags[i] === "water") {
        out.push("harbour")
        break
      }
    }
  }
  return out.slice(0, 2)
}

function addToken(list, seen, raw) {
  var s = stripAccents(raw).replace(/\s+/g, " ").trim()
  if (!s || seen[s]) return
  seen[s] = true
  list.push(s)
}

function letterCount(s) {
  return s.replace(/[^a-z]/g, "").length
}

function placeTokens(day, siblingDays) {
  var list = []
  var seen = {}
  var passage = passageNameOf(day)
  addToken(list, seen, day && day.place_name)
  addToken(list, seen, day && day.country)
  addToken(list, seen, passage)
  var thisStrings = [day && day.place_name, day && day.country, passage]
  for (var i = 0; i < thisStrings.length; i++) {
    var raw = thisStrings[i]
    if (!raw) continue
    var parts = stripAccents(raw).split(/[\s,]+/)
    for (var p = 0; p < parts.length; p++) {
      if (letterCount(parts[p]) < 4) continue
      addToken(list, seen, parts[p])
    }
  }
  var siblings = siblingDays || []
  for (var s = 0; s < siblings.length; s++) {
    addToken(list, seen, siblings[s] && siblings[s].place_name)
    addToken(list, seen, siblings[s] && siblings[s].country)
  }
  return list
}

var PLACE_ALIASES = {
  gibraltar: ["rock"],
  "new york": ["hudson"],
}

function ownPlaceTokens(day) {
  var list = placeTokens(day, [])
  var seen = {}
  for (var i = 0; i < list.length; i++) seen[list[i]] = true
  var aliases = PLACE_ALIASES[stripAccents(day && day.place_name)] || []
  for (var a = 0; a < aliases.length; a++) addToken(list, seen, aliases[a])
  return list
}

function foreignPlaceTokens(day, siblingDays) {
  if (!day) return []
  var mine = {}
  var own = ownPlaceTokens(day)
  for (var i = 0; i < own.length; i++) mine[own[i]] = true
  var out = []
  var seen = {}
  var siblings = siblingDays || []
  for (var s = 0; s < siblings.length; s++) {
    var other = siblings[s]
    if (!other || other.date === day.date) continue
    var toks = ownPlaceTokens(other)
    for (var t = 0; t < toks.length; t++) {
      var token = toks[t]
      if (!token || mine[token] || letterCount(token) < 4) continue
      addToken(out, seen, token)
    }
  }
  return out
}

function mentionsToken(text, tokens) {
  var n = normalize(text)
  var words = n.split(" ").filter(Boolean)
  var set = {}
  var list = tokens || []
  for (var i = 0; i < list.length; i++) {
    var tok = normalize(list[i])
    if (tok) set[tok] = true
  }
  if (!Object.keys(set).length) return false
  for (var w = 0; w < words.length; w++) {
    if (set[words[w]]) return true
    if (w + 1 < words.length && set[words[w] + " " + words[w + 1]]) return true
  }
  return false
}

/**
 * The name of the passage a moving day is spent on, or "".
 *
 * A moving day's `place_name` is not a place you stand in - it is the water or
 * the road you are crossing - so it is read through the day kind's `is_moving`
 * flag rather than through the word "sea" (C43).
 */
function passageNameOf(day) {
  if (!day || !dayKindLib.isMoving(day.kind)) return ""
  return day.place_name || ""
}

/**
 * Where this day sits in an unbroken run of moving days, 1-based, and how long
 * that run is. `{index: 0, length: 0}` for a day spent at a place.
 *
 * Was `seaRun`, keyed on `kind === "sea"`: a road trip's three-day drive was
 * one undistinguished day repeated three times.
 */
function passageRun(row, siblingDays) {
  if (!row || !dayKindLib.isMoving(row.kind)) return { index: 0, length: 0 }
  var days = (siblingDays || []).slice().sort(function (a, b) {
    var c = String(a && a.date).localeCompare(String(b && b.date))
    if (c) return c
    // Final tiebreak (defect C46). Two day rows on the same date would
    // otherwise compare equal, and the sea-run index would depend on the order
    // the caller happened to build rather than on the data.
    return String((a && a.id) || "").localeCompare(String((b && b.id) || ""))
  })
  var i = -1
  for (var d = 0; d < days.length; d++) {
    if (days[d] && days[d].date === row.date) {
      i = d
      break
    }
  }
  if (i < 0) return { index: 0, length: 0 }
  var start = i
  while (start > 0 && days[start - 1] && dayKindLib.isMoving(days[start - 1].kind)) start--
  var end = i
  while (end + 1 < days.length && days[end + 1] && dayKindLib.isMoving(days[end + 1].kind)) end++
  return { index: i - start + 1, length: end - start + 1 }
}

function occasionTitle(row) {
  if (!row) return ""
  if (nonEmpty(row.title)) return String(row.title)
  if (nonEmpty(row.label)) return String(row.label)
  if (nonEmpty(row.kind)) return String(row.kind)
  return ""
}

function sortOccasions(occasions) {
  var list = (occasions || []).slice()
  list.sort(function (a, b) {
    var sa = String((a && a.start) || "")
    var sb = String((b && b.start) || "")
    if (sa < sb) return -1
    if (sa > sb) return 1
    var ia = String((a && a.id) || "")
    var ib = String((b && b.id) || "")
    if (ia < ib) return -1
    if (ia > ib) return 1
    return 0
  })
  return list.map(function (o) {
    return {
      id: String((o && o.id) || ""),
      title: occasionTitle(o),
      start: String((o && o.start) || ""),
    }
  })
}

function canonicalSnapshot(day, occasions, climate, token) {
  var band = climate && typeof climate === "object" ? climate : {}
  return {
    climate: {
      precip_likely: !!band.precip_likely,
      port_tags: Array.isArray(band.port_tags) ? band.port_tags.slice() : [],
      t_high_c: band.t_high_c == null ? null : band.t_high_c,
      t_low_c: band.t_low_c == null ? null : band.t_low_c,
    },
    country: String((day && day.country) || ""),
    date: String((day && day.date) || ""),
    kind: String((day && day.kind) || ""),
    occasions: sortOccasions(occasions),
    place_name: String((day && day.place_name) || ""),
    signed_token: String(token || ""),
  }
}

function factsHash(snapshot) {
  return sha256Hex(stableStringify(snapshot))
}

/**
 * Words a distinctive phrase may not be made of.
 *
 * These were two object literals in this file, and the second one held
 * `ashore`, `onboard`, `tender` and `ship` - cruise words that a road trip's
 * occasion titles never use and that no road-trip word replaced (C43). Both
 * lists are voice tuning, so they live beside the banned-word lists in the
 * voice pack and a rail trip's tuning is a pack edit.
 */
function wordSet(list) {
  var out = {}
  for (var i = 0; i < (list || []).length; i++) out[list[i]] = true
  return out
}

function distinctiveContentWords(title, placeSet, voice) {
  if (bannedPrefix(title, voice) || bannedAnywhere(title, voice)) return []
  var v = voice || loadVoice()
  var stop = wordSet(v.distinctive_stop_words)
  var generic = wordSet(v.distinctive_generic_words)
  var words = normalize(title).split(" ").filter(Boolean)
  var out = []
  for (var i = 0; i < words.length; i++) {
    var w = words[i]
    if (letterCount(w) < 4) continue
    if (stop[w] || generic[w]) continue
    if (placeSet[w]) continue
    out.push(w)
  }
  return out
}

/**
 * The phrase that distinguishes one day of a passage from the next, or "".
 *
 * "first swell" / "last swell" / "mid ocean" were six string literals in this
 * file behind `slot === "sea"` (C43). They are voice, not logic: a driving day
 * wants "first hours" rather than a swell, and a rail day wants neither. The
 * table is now `run_phrases` on the voice pack, keyed by slot, and a slot with
 * no row simply has no run phrase - which is how every non-passage slot behaves
 * and how `drive` behaves until someone writes its words.
 */
function runPhrase(slot, index, length, voice) {
  var table = (voice && voice.run_phrases) || {}
  var row = Object.prototype.hasOwnProperty.call(table, String(slot))
    ? table[String(slot)]
    : null
  if (!row) return ""
  var i = Number(index) || 0
  var n = Number(length) || 0
  if (n <= 1) return row.single
  if (i === 1) return row.first
  if (i === n) return row.last
  var middle = row.middle || []
  if (i - 2 < middle.length) return middle[i - 2]
  return row.otherwise
}

function deriveDistinctive(input) {
  var opts = input || {}
  var voice = opts.voice || loadVoice()
  var placeSet = {}
  var tokens = opts.placeTokens || []
  for (var t = 0; t < tokens.length; t++) placeSet[tokens[t]] = true
  var slot = opts.slot || voice.default_slot
  var phrase = runPhrase(slot, opts.passage_run_index, opts.passage_run_length, voice)
  if (phrase) return phrase

  var occ = opts.occasions || []
  for (var o = 0; o < occ.length; o++) {
    var title = occ[o] && (occ[o].title || occasionTitle(occ[o]))
    var words = distinctiveContentWords(title, placeSet, voice)
    if (words.length < 1) continue
    return words.slice(0, 4).join(" ")
  }
  // Was two more string literals behind two more slot names (C43). A slot's
  // fallback phrase is voice, so it lives beside the slot's instruction.
  var slotPhrase = voice.slot_phrases[slot]
  if (slotPhrase) return slotPhrase
  var climate = opts.climate || []
  if (climate.length) return climate.slice(0, 2).join(" ")
  return ""
}

function deriveContext(input) {
  var opts = input || {}
  var row = opts.row || {}
  var siblingDays = opts.siblingDays || []
  var climate = opts.climate
  if (climate == null) {
    var pack = loadClimate()
    climate = (pack.by_date && pack.by_date[row.date]) || pack.default_band || {}
  }
  var occasions = sortOccasions(opts.occasions)
  var run = passageRun(row, siblingDays)
  var climateList = climateWords(climate)
  var place = placeTokens(row, siblingDays)
  var token = deriveDistinctive({
    climate: climateList,
    occasions: occasions,
    placeTokens: place,
    passage_run_index: run.index,
    passage_run_length: run.length,
    slot: slotOf(row.kind),
    voice: opts.voice,
  })
  var snapshot = canonicalSnapshot(row, occasions, climate, "")
  return {
    climate: climateList,
    date: row.date,
    day_index: captionDayIndex(opts.tripStart, row.date),
    days_in_trip: siblingDays.length,
    distinctive: token,
    facts_hash: factsHash(snapshot),
    kind: row.kind,
    occasions: occasions,
    place_tokens: placeTokens(row, siblingDays),
    place_name: row.place_name || "",
    country: row.country || "",
    passage_name: passageNameOf(row),
    passage_run_index: run.index,
    passage_run_length: run.length,
    season: seasonFromDate(row.date),
    slot: slotOf(row.kind),
  }
}

function normalize(text) {
  var s = stripAccents(text == null ? "" : String(text))
  s = s.replace(/[^a-z0-9\s]+/g, " ").replace(/\s+/g, " ").trim()
  return s
}

function punctuate(raw) {
  if (raw == null) return { ok: false, text: "" }
  var s = String(raw).replace(/^\s+|\s+$/g, "")
  if (!s) return { ok: false, text: "" }
  return { ok: true, text: s }
}

function wordCount(text) {
  var n = String(text || "").replace(/[.!?]+$/g, "").trim()
  if (!n) return 0
  return n.split(/\s+/).filter(Boolean).length
}

function lengthOk(text, voice) {
  var v = voice || loadVoice()
  var words = wordCount(text)
  var chars = String(text || "").length
  var min = v.min_words == null ? 4 : v.min_words
  var max = v.max_words == null ? 6 : v.max_words
  var maxChars = v.max_chars == null ? 28 : v.max_chars
  return words >= min && words <= max && chars <= maxChars
}

function wordNgrams(text, n) {
  var words = normalize(text).split(" ").filter(Boolean)
  var size = n == null ? 3 : n
  var out = new Set()
  if (words.length < size) return out
  for (var i = 0; i <= words.length - size; i++) {
    out.add(words.slice(i, i + size).join(" "))
  }
  return out
}

function charNgrams(text, n) {
  var s = normalize(text)
  var size = n == null ? 4 : n
  var out = new Set()
  if (s.length < size) return out
  for (var i = 0; i <= s.length - size; i++) out.add(s.slice(i, i + size))
  return out
}

function jaccard(a, b) {
  var left = a || new Set()
  var right = b || new Set()
  if (left.size < 1 || right.size < 1) return 0
  var inter = 0
  left.forEach(function (x) {
    if (right.has(x)) inter++
  })
  return inter / (left.size + right.size - inter)
}

function placeOpener(text, tokens) {
  var n = normalize(text).replace(/^(the|a|an)\s+/, "")
  var words = n.split(" ").filter(Boolean)
  if (words.length < 1) return false
  var set = {}
  var list = tokens || []
  for (var i = 0; i < list.length; i++) set[list[i]] = true
  if (set[words[0]]) return true
  if (words.length >= 2 && set[words[0] + " " + words[1]]) return true
  return false
}

function bannedPrefix(text, voice) {
  var n = normalize(text)
  var stems = (voice && voice.banned_prefix_stems) || []
  for (var i = 0; i < stems.length; i++) {
    var stem = normalize(stems[i])
    if (!stem) continue
    if (n === stem || n.indexOf(stem + " ") === 0) return true
  }
  return false
}

function bannedAnywhere(text, voice) {
  var words = normalize(text).split(" ").filter(Boolean)
  var list = (voice && voice.banned_anywhere_words) || []
  var set = {}
  for (var i = 0; i < list.length; i++) set[normalize(list[i])] = true
  for (var w = 0; w < words.length; w++) {
    if (set[words[w]]) return true
  }
  return false
}

function bannedStem(text, voice) {
  return bannedPrefix(text, voice) || bannedAnywhere(text, voice)
}

function openingBigram(text) {
  var words = normalize(text).split(" ").filter(Boolean)
  if (words.length < 2) return ""
  return words[0] + " " + words[1]
}

function ledgerRows(rows, selfKey) {
  var out = []
  var list = rows || []
  for (var i = 0; i < list.length; i++) {
    var row = list[i]
    if (!row) continue
    if (row.subject_key === selfKey) continue
    if (!nonEmpty(row.text) || !String(row.text).trim()) continue
    if (!LIVE_LEDGER_STATUS[row.status]) continue
    out.push(row)
  }
  return out
}

function uniquenessCheck(text, ledger, spec, selfKey) {
  var original = text == null ? "" : String(text)
  var voice = (spec && spec.voice) || loadVoice()
  var tokens = (spec && spec.placeTokens) || []
  var reasons = []
  if (!original.replace(/^\s+|\s+$/g, "")) {
    reasons.push("empty")
    return { ok: false, reasons: reasons, uniqueness_score: 0, text: original }
  }
  var candidate = original
  if (wordCount(candidate) < (voice.min_words || 4) || wordCount(candidate) > (voice.max_words || 6)) {
    reasons.push("words")
  }
  if (candidate.length > (voice.max_chars || 28)) reasons.push("chars")
  if (placeOpener(candidate, tokens)) reasons.push("place opener")
  if (mentionsToken(candidate, (spec && spec.foreignTokens) || [])) reasons.push("wrong place")
  if (bannedPrefix(candidate, voice)) reasons.push("prefix stem")
  if (bannedAnywhere(candidate, voice)) reasons.push("anywhere-word")
  var peers = ledgerRows(ledger, selfKey)
  var score = 0
  var candBigram = openingBigram(candidate)
  var candWords = wordNgrams(candidate, 3)
  var candChars = charNgrams(candidate, 4)
  for (var i = 0; i < peers.length; i++) {
    var peer = peers[i]
    var peerText = peer.text
    var peerBigram = openingBigram(peerText)
    if (candBigram && peerBigram && candBigram === peerBigram) reasons.push("opening bigram")
    var wj = jaccard(candWords, wordNgrams(peerText, 3))
    var cj = jaccard(candChars, charNgrams(peerText, 4))
    var peerScore = wj > cj ? wj : cj
    if (peerScore > score) score = peerScore
    if (wj > 0.34) reasons.push("trigram jaccard")
    if (cj > 0.55) reasons.push("char jaccard")
  }
  var uniq = []
  var seen = {}
  for (var r = 0; r < reasons.length; r++) {
    if (seen[reasons[r]]) continue
    seen[reasons[r]] = true
    uniq.push(reasons[r])
  }
  return {
    ok: uniq.length === 0,
    reasons: uniq,
    uniqueness_score: score,
    text: original,
  }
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

function nextStatusAllowed(from, to) {
  var node = LEGAL_TRANSITIONS[from]
  if (!node) return false
  return !!node[to]
}

function fieldPresent(row, name) {
  if (!row || !Object.prototype.hasOwnProperty.call(row, name)) return false
  var v = row[name]
  if (name === "seed" && typeof v === "number") return true
  if (v == null || v === "") return false
  return true
}

function provenanceComplete(row) {
  var missing = []
  for (var i = 0; i < PROVENANCE_FIELDS.length; i++) {
    var name = PROVENANCE_FIELDS[i]
    if (!fieldPresent(row, name)) missing.push(name)
  }
  return { ok: missing.length === 0, missing: missing }
}

function factNamed(facts, name) {
  var list = facts || []
  for (var i = 0; i < list.length; i++) {
    if (list[i] && list[i].name === name) {
      return String(list[i].value == null ? "" : list[i].value)
    }
  }
  return ""
}

function displayDate(iso) {
  var raw = String(iso || "").slice(0, 10)
  if (!raw) return ""
  var parts = raw.split("-")
  if (parts.length !== 3) return raw
  var y = Number(parts[0])
  var m = Number(parts[1])
  var d = Number(parts[2])
  if (!y || m < 1 || m > 12 || d < 1) return raw
  var months = [
    "January",
    "February",
    "March",
    "April",
    "May",
    "June",
    "July",
    "August",
    "September",
    "October",
    "November",
    "December",
  ]
  return d + " " + months[m - 1] + " " + y
}

function placeLine(context, facts) {
  var ctx = context || {}
  var kind = ctx.kind || factNamed(facts, "kind")
  var port = ctx.place_name || factNamed(facts, "place_name")
  var country = ctx.country || factNamed(facts, "country")
  // A moving day has no place to name, so it reads the passage name and, when
  // the passage is nameless, the voice pack's phrase for one. `kind === "sea"`
  // and the literal "at sea" were the last two cruise words in this function.
  if (dayKindLib.isMoving(kind)) {
    if (nonEmpty(port)) return port
    var nameless = loadVoice().nameless_passage[slotOf(kind)]
    if (nameless) return nameless
  }
  if (nonEmpty(port) && nonEmpty(country)) return port + ", " + country
  if (nonEmpty(port)) return port
  if (nonEmpty(country)) return country
  return "on holiday"
}

function todayHint(context, voice) {
  var occ = (context && context.occasions) || []
  var tokens = (context && context.place_tokens) || []
  var placeSet = {}
  for (var t = 0; t < tokens.length; t++) placeSet[tokens[t]] = true
  var v = voice || loadVoice()
  for (var i = 0; i < occ.length; i++) {
    var title = occ[i] && occ[i].title
    if (!nonEmpty(title)) continue
    if (/pool|open deck|dinner|breakfast|ashore|onboard|off the ship|back aboard/i.test(title)) {
      continue
    }
    var words = distinctiveContentWords(title, placeSet, v)
    if (words.length) return String(title).trim()
  }
  return ""
}

function buildWriterPrompt(facts, context, voice, ledger, attempt) {
  var v = voice || loadVoice()
  var date = displayDate((context && context.date) || factNamed(facts, "date"))
  var today = todayHint(context, v)
  var minW = v.min_words || 4
  var maxW = v.max_words || 6
  var maxChars = v.max_chars || 28
  var retry =
    Number(attempt) >= 2
      ? "Previous drafts were rejected. Stay in " +
        minW +
        " to " +
        maxW +
        " words. The whole line must fit " +
        maxChars +
        " characters. A new first word.\n\n"
      : ""
  var prompt =
    "Write a handwritten caption for a polaroid from a cruise vacation taken at a place and time.  The caption must match the vibe of the polaroid.  Use your creativity to capture a feeling inspired by the moment, or a sensory or activity fact.  It must bring the reader into the picture and make the image feel more real to the viewer.  The polaroid is already stamped with the place and date, so do not mention the name of the place or the date.  However, circumstances such as the place, the time, the weather, and the activities may be reflected in the caption's content in a way that connects the caption to the moment.\n" +
    "\n" +
    "Place: " +
    placeLine(context, facts) +
    "\n" +
    (date ? "Date: " + date + "\n" : "") +
    (today ? "Today: " + today + "\n" : "") +
    "\n" +
    "Write " +
    minW +
    " to " +
    maxW +
    " words, at most " +
    maxChars +
    " characters including spaces and the period. Fit it on this ruler:\n" +
    "----------------------------\n" +
    "One sentence on one line, ending with a period. No quotation marks, no slogans. Do not write the month, weekday, or year. Landmarks that belong to this place are fine. Do not name other cities, islands, or landmarks.\n" +
    "\n" +
    retry +
    "Reply with the caption only."
  return { prompt: prompt, stop: ["\n"], max_tokens: 24 }
}

function defaultParams() {
  return JSON.stringify({
    max_tokens: 24,
    stop: ["\n"],
    temperature: 0.7,
    timeout_ms: 15000,
  })
}

function validateCaptionRequest(row, spec) {
  var errors = []
  if (row == null) {
    errors.push("row is null or undefined")
    return { ok: false, errors: errors }
  }
  if (isEmptyValue(row.subject_id)) errors.push("subject_id is empty")
  var roles = (spec && spec.roles) || []
  if (!row.role || roles.indexOf(row.role) < 0) errors.push("role is not in spec.roles")
  return { ok: errors.length === 0, errors: errors }
}

function fillCaptionCreate(row, spec, voice, context, ledger) {
  var check = validateCaptionRequest(row, spec)
  if (!check.ok) return check
  var v = voice || loadVoice()
  var ctx = context || {}
  var key = subjectKey(row.subject_collection || "days", row, spec)
  var attempt = Number(row.attempt)
  if (!isFinite(attempt) || attempt < 1) attempt = 1
  if (nonEmpty(row.prompt_override)) {
    var gated = uniquenessCheck(row.prompt_override, ledger || [], {
      voice: v,
      placeTokens: ctx.place_tokens || [],
    }, key)
    if (!gated.ok) {
      return { ok: false, errors: gated.reasons }
    }
    var ovHash = sha256Hex(gated.text)
    var ovSeed = seedFor(key, row.role, ovHash, attempt)
    var status = row.hold ? "review" : "approved"
    return {
      ok: true,
      errors: [],
      attempt: attempt,
      facts_hash: ctx.facts_hash || "",
      model_id: "kelby-override",
      params_json: JSON.stringify({ source: "override", timeout_ms: 0 }),
      prompt: gated.text,
      prompt_hash: ovHash,
      prompt_source: "override",
      prompt_version: v.prompt_version,
      provider_id: "none",
      role: row.role,
      seed: ovSeed,
      status: status,
      subject_key: key,
      text: gated.text,
      text_hash: ovHash,
      text_raw: String(row.prompt_override),
      uniqueness_score: gated.uniqueness_score,
      voice_version: v.pack_version,
    }
  }
  var built = buildWriterPrompt(
    subjectFacts(row.subject_collection, row, spec),
    ctx,
    v,
    ledger || [],
    attempt
  )
  var hash = sha256Hex(built.prompt)
  var seed = seedFor(key, row.role, hash, attempt)
  var provider = (v.providers && v.providers["ollama-local"]) || {}
  return {
    ok: true,
    errors: [],
    attempt: attempt,
    facts_hash: ctx.facts_hash || "",
    model_id: provider.model_id || "llama3.2:3b",
    params_json: defaultParams(),
    prompt: built.prompt,
    prompt_hash: hash,
    prompt_source: "derived",
    prompt_version: v.prompt_version,
    provider_id: "ollama-local",
    role: row.role,
    seed: seed,
    status: "requested",
    subject_key: key,
    voice_version: v.pack_version,
  }
}

function acceptGeneration(raw, row, ledger, voice) {
  var key = row && row.subject_key
    ? row.subject_key
    : subjectKey("days", row, { subjectKey: ["date"] })
  return uniquenessCheck(raw, ledger || [], {
    voice: voice || loadVoice(),
    placeTokens: placeTokens(row, []),
  }, key)
}

module.exports = {
  ACTIVE_CAPTION_PACK_VERSION: ACTIVE_CAPTION_PACK_VERSION,
  LEGAL_TRANSITIONS: LEGAL_TRANSITIONS,
  PROVENANCE_FIELDS: PROVENANCE_FIELDS,
  acceptGeneration: acceptGeneration,
  bannedStem: bannedStem,
  buildWriterPrompt: buildWriterPrompt,
  canonicalSnapshot: canonicalSnapshot,
  captionDayIndex: captionDayIndex,
  charNgrams: charNgrams,
  climateWords: climateWords,
  deriveContext: deriveContext,
  deriveDistinctive: deriveDistinctive,
  factsHash: factsHash,
  fillCaptionCreate: fillCaptionCreate,
  foreignPlaceTokens: foreignPlaceTokens,
  jaccard: jaccard,
  ledgerRows: ledgerRows,
  loadVoice: loadVoice,
  lengthOk: lengthOk,
  nextStatusAllowed: nextStatusAllowed,
  normalize: normalize,
  occasionTitle: occasionTitle,
  passageRun: passageRun,
  placeLine: placeLine,
  placeOpener: placeOpener,
  placeTokens: placeTokens,
  provenanceComplete: provenanceComplete,
  punctuate: punctuate,
  runPhrase: runPhrase,
  seedFor: seedFor,
  sha256Hex: sha256Hex,
  sha256WithBackend: sha256WithBackend,
  slotOf: slotOf,
  stableStringify: stableStringify,
  subjectFacts: subjectFacts,
  subjectKey: subjectKey,
  uniquenessCheck: uniquenessCheck,
  wordNgrams: wordNgrams,
}
