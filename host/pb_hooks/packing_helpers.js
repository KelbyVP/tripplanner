/**
 * Pure packing helpers and named constants (Brief 07).
 * No database, no network, no clock, no filesystem.
 * Climate via require("./packing_climate_pack.js") only.
 * Split modules: climate, attributes, covers, validate.
 */

var climate = require("./packing_climate.js")
var attributes = require("./packing_attributes.js")
var covers = require("./packing_covers.js")
var validate = require("./packing_validate.js")
var ncl = require("./packing_ncl_stub.js")
var packLib = require("./pack_lib.js")

var ACTIVE_PACKING_ENGINE_VERSION = "2026.08.1"

// Spares (tops / similar base layers counted by category in {shirt, top})
var SPARE_TOPS_DIVISOR_NO_LAUNDRY = 3
var SPARE_TOPS_DIVISOR_LAUNDRY = 5
var SPARE_TOPS_CAP = 6
var SPARE_BOTTOMS_BASE = 3
var SPARE_BOTTOMS_LAUNDRY = 2

// Staples â€” not formality facets; Stage F only (R1)
var SPARE_UNDERWEAR_CAP = 10
var SPARE_SLEEP_BASE = 2
var SPARE_SLEEP_LAUNDRY = 2

// Selection score (Stage C only) â€” all integers
var SCORE_NEW_FORMALITY_OCC = 10
var SCORE_NEUTRAL_COLOR = 3
var SCORE_BASE_MATCH = 5
var SCORE_MULTI_FORMALITY_BAND = 2
var PENALTY_WARMTH_OVER = 4
var PENALTY_ALREADY_HAVE_CAT = 1

var NEUTRAL_COLORS = ["navy", "grey", "black", "white", "khaki", "blue"]

// The three of pack_lib.PACKING_ITEM_STATES that put an item in play. `to_buy`
// is the fourth and is deliberately not here: an item nobody owns yet cannot be
// packed. The list itself lives in pack_lib because a boot-time AFTER_WRITE
// check reads it, and this file pulls the whole recommender in behind it.
var CANDIDATE_STATES = { owned: true, packed: true, worn: true }

function asId(v) {
  if (v == null) return ""
  if (typeof v === "string") return v
  if (typeof v === "object") {
    if (v.id != null) return String(v.id)
    return ""
  }
  return String(v)
}

function occasionNaturalKey(occ, day) {
  var date = String((day && day.date) || "").slice(0, 10)
  var kind = String((occ && occ.kind) || "")
  var start = String((occ && occ.start) || "")
  var label = String((occ && occ.label) || "")
  return date + "|" + kind + "|" + start + "|" + label
}

function startMinutes(str) {
  var s = String(str || "").trim()
  var m = /^(\d{1,2}):(\d{2})$/.exec(s)
  if (!m) return 0
  var h = parseInt(m[1], 10)
  var min = parseInt(m[2], 10)
  if (h > 23 || min > 59) return 0
  return h * 60 + min
}

function nightsOfTrip(trip) {
  var start = String((trip && trip.start) || "").slice(0, 10)
  var end = String((trip && trip.end) || "").slice(0, 10)
  if (!start || !end) return 0
  var a = Date.parse(start + "T00:00:00Z")
  var b = Date.parse(end + "T00:00:00Z")
  if (!isFinite(a) || !isFinite(b) || b < a) return 0
  return Math.round((b - a) / 86400000)
}

function uniquePush(arr, v) {
  if (v == null || v === "") return
  if (arr.indexOf(v) < 0) arr.push(v)
}

function cmpText(a, b) {
  var sa = String(a || "")
  var sb = String(b || "")
  if (sa < sb) return -1
  if (sa > sb) return 1
  return 0
}

function cmpItem(a, b) {
  var c = cmpText(a.category, b.category)
  if (c) return c
  c = cmpText(a.name, b.name)
  if (c) return c
  return cmpText(a.id, b.id)
}

function indexDays(days) {
  var byId = {}
  var list = Array.isArray(days) ? days : []
  for (var i = 0; i < list.length; i++) {
    var d = list[i] || {}
    var id = asId(d.id || d)
    if (id) byId[id] = d
  }
  return byId
}

function dayForOccasion(occ, dayById) {
  var o = occ || {}
  if (o.day && typeof o.day === "object" && o.day.date) return o.day
  var id = asId(o.day)
  if (id && dayById[id]) return dayById[id]
  if (o.date) return { date: String(o.date).slice(0, 10) }
  return { date: "" }
}

function wrapItem(raw) {
  var it = raw || {}
  var norm = attributes.normalizeItemAttributes(it)
  var itemAttrs = norm.attributes
  var roles = Array.isArray(itemAttrs.roles) ? itemAttrs.roles.slice() : []
  return {
    id: asId(it.id) || String(it.name || ""),
    name: String(it.name || ""),
    category: String(it.category || "").trim(),
    state: String(it.state || ""),
    traveler: asId(it.traveler || it.traveler_id),
    attributes: itemAttrs,
    roles: roles,
    warnings: norm.warnings,
    raw: it,
  }
}

function isCandidate(item) {
  return !!CANDIDATE_STATES[item.state]
}

function pickColorBase(prefs, candidates) {
  if (prefs && prefs.color_base) return String(prefs.color_base)
  var counts = {}
  for (var i = 0; i < candidates.length; i++) {
    var c = candidates[i]
    var layer = String(c.attributes.layer || "")
    if (layer !== "base" && layer !== "bottom") continue
    if (attributes.formalityOfItem(c) < 1) continue
    var col = String(c.attributes.color_family || "")
    if (!col) continue
    counts[col] = (counts[col] || 0) + 1
  }
  var keys = Object.keys(counts)
  if (!keys.length) return "navy"
  keys.sort(function (a, b) {
    if (counts[b] !== counts[a]) return counts[b] - counts[a]
    return cmpText(a, b)
  })
  return keys[0]
}

function findWrapped(id, items) {
  for (var i = 0; i < items.length; i++) {
    if (items[i].id === id) return items[i]
  }
  return null
}

function labelForKey(key, occasions) {
  for (var i = 0; i < occasions.length; i++) {
    if (occasions[i].key === key) return occasions[i].label || key
  }
  return key
}

function buildOccasionViews(inputOccasions, dayById, pack) {
  var list = Array.isArray(inputOccasions) ? inputOccasions.slice() : []
  var views = []
  for (var i = 0; i < list.length; i++) {
    var occ = list[i] || {}
    var day = dayForOccasion(occ, dayById)
    var band = climate.resolveClimateForDay(day, pack)
    var exposure = String(occ.exposure || "")
    var kind = String(occ.kind || "")
    var activity = String(occ.activity_level || "")
    var tags = Array.isArray(band.port_tags) ? band.port_tags : []
    var outdoorish = exposure === "outdoor" || exposure === "mixed"
    var indoorish = exposure === "indoor" || exposure === "mixed"
    var needFormality = attributes.formalityOfDressCode(occ.dress_code)
    var needWarmth = 0
    if (indoorish && (kind === "dinner" || kind === "show")) {
      needWarmth = Math.max(needWarmth, climate.INDOOR_AC_MIN_WARMTH)
    }
    if (band.t_low_c <= 12 && outdoorish) {
      needWarmth = Math.max(needWarmth, climate.COOL_OUTDOOR_MIN_WARMTH)
    }
    var view = {
      raw: occ,
      day: day,
      band: band,
      key: occasionNaturalKey(occ, day),
      label: String(occ.label || ""),
      kind: kind,
      start: String(occ.start || ""),
      date: String(day.date || "").slice(0, 10),
      need_formality: needFormality,
      need_warmth: needWarmth,
      need_shell: !!(band.precip_likely && outdoorish),
      need_foot_closed: activity === "high" && outdoorish,
      need_foot_water: activity === "high" && outdoorish && tags.indexOf("water") >= 0,
      covered: {
        formality: false,
        warmth: false,
        shell: false,
        foot_closed: false,
        foot_water: false,
      },
    }
    views.push(view)
  }
  views.sort(function (a, b) {
    var c = cmpText(a.date, b.date)
    if (c) return c
    var ma = startMinutes(a.start)
    var mb = startMinutes(b.start)
    if (ma !== mb) return ma - mb
    c = cmpText(a.label, b.label)
    if (c) return c
    return cmpText(a.key, b.key)
  })
  return views
}

function weightSumIfPresent(items) {
  var list = Array.isArray(items) ? items : []
  var any = false
  var sum = 0
  for (var i = 0; i < list.length; i++) {
    var w = Number(list[i] && list[i].attributes && list[i].attributes.weight_g)
    if (!climate.isFiniteNumber(w)) continue
    any = true
    sum += w
  }
  return any ? sum : null
}

module.exports = {
  ACTIVE_PACKING_ENGINE_VERSION: ACTIVE_PACKING_ENGINE_VERSION,
  ACTIVE_CLIMATE_PACK_VERSION: climate.ACTIVE_CLIMATE_PACK_VERSION,
  SPARE_TOPS_DIVISOR_NO_LAUNDRY: SPARE_TOPS_DIVISOR_NO_LAUNDRY,
  SPARE_TOPS_DIVISOR_LAUNDRY: SPARE_TOPS_DIVISOR_LAUNDRY,
  SPARE_TOPS_CAP: SPARE_TOPS_CAP,
  SPARE_BOTTOMS_BASE: SPARE_BOTTOMS_BASE,
  SPARE_BOTTOMS_LAUNDRY: SPARE_BOTTOMS_LAUNDRY,
  SPARE_UNDERWEAR_CAP: SPARE_UNDERWEAR_CAP,
  SPARE_SLEEP_BASE: SPARE_SLEEP_BASE,
  SPARE_SLEEP_LAUNDRY: SPARE_SLEEP_LAUNDRY,
  CLIMATE_SPAN_LAYER_C: climate.CLIMATE_SPAN_LAYER_C,
  INDOOR_AC_MIN_WARMTH: climate.INDOOR_AC_MIN_WARMTH,
  COOL_OUTDOOR_MIN_WARMTH: climate.COOL_OUTDOOR_MIN_WARMTH,
  RAIN_SHELL_CATEGORIES: climate.RAIN_SHELL_CATEGORIES,
  SCORE_NEW_FORMALITY_OCC: SCORE_NEW_FORMALITY_OCC,
  SCORE_NEUTRAL_COLOR: SCORE_NEUTRAL_COLOR,
  SCORE_BASE_MATCH: SCORE_BASE_MATCH,
  SCORE_MULTI_FORMALITY_BAND: SCORE_MULTI_FORMALITY_BAND,
  PENALTY_WARMTH_OVER: PENALTY_WARMTH_OVER,
  PENALTY_ALREADY_HAVE_CAT: PENALTY_ALREADY_HAVE_CAT,
  NEUTRAL_COLORS: NEUTRAL_COLORS,
  FORMALITY_LAYER_OK: attributes.FORMALITY_LAYER_OK,
  FORMALITY_MAP: attributes.FORMALITY_MAP,
  CATEGORY_DEFAULTS: attributes.CATEGORY_DEFAULTS,
  loadClimatePack: climate.loadClimatePack,
  resolveClimateForDay: climate.resolveClimateForDay,
  formalityOfDressCode: attributes.formalityOfDressCode,
  formalityOfItem: attributes.formalityOfItem,
  normalizeItemAttributes: attributes.normalizeItemAttributes,
  validateItemAttributes: attributes.validateItemAttributes,
  occasionNaturalKey: occasionNaturalKey,
  asId: asId,
  validatePlanDraft: validate.validatePlanDraft,
  assertNoPrivateLeak: validate.assertNoPrivateLeak,
  startMinutes: startMinutes,
  nightsOfTrip: nightsOfTrip,
  uniquePush: uniquePush,
  cmpText: cmpText,
  cmpItem: cmpItem,
  indexDays: indexDays,
  wrapItem: wrapItem,
  isCandidate: isCandidate,
  PACKING_ITEM_STATES: packLib.PACKING_ITEM_STATES,
  decideItemStates: packLib.decideItemStates,
  formalityCats: covers.formalityCats,
  coversFormality: covers.coversFormality,
  coversWarmth: covers.coversWarmth,
  coversShell: covers.coversShell,
  coversFootClosed: covers.coversFootClosed,
  coversFootWater: covers.coversFootWater,
  pickColorBase: pickColorBase,
  isClimateBase: covers.isClimateBase,
  isMidOuter: covers.isMidOuter,
  isSwim: covers.isSwim,
  findWrapped: findWrapped,
  labelForKey: labelForKey,
  buildOccasionViews: buildOccasionViews,
  climateRange: climate.climateRange,
  weightSumIfPresent: weightSumIfPresent,
  nclProhibitedWarnings: ncl.nclProhibitedWarnings,
}
