/**
 * Pure packing recommender (Brief 07).
 * No database, no network, no clock, no filesystem.
 * Public export surface for tests and hooks.
 * Helpers live in packing_helpers.js. Stages stay in packing_stages.js.
 */

var helpers = require("../packing_helpers.js")
var stages = require("./packing_stages.js")
var packLib = require("../shared/pack_lib.js")

/** `tasks.detail` column width. One number, three libraries (gap S18). */
var DETAIL_LIMIT = require("../shared/text_lib.js").DETAIL_LIMIT

function mapIdList(list, keyToIdMap, values, errors, loc) {
  var out = []
  var arr = Array.isArray(list) ? list : []
  for (var i = 0; i < arr.length; i++) {
    var v = String(arr[i] || "")
    if (Object.prototype.hasOwnProperty.call(keyToIdMap, v)) {
      helpers.uniquePush(out, keyToIdMap[v])
    } else if (values[v]) {
      helpers.uniquePush(out, v)
    } else {
      errors.push(loc + ": " + v)
    }
  }
  return out
}

function mapOccasionKeysToIds(plan, keyToIdMap) {
  var map = keyToIdMap && typeof keyToIdMap === "object" ? keyToIdMap : {}
  var values = {}
  var keys = Object.keys(map)
  for (var i = 0; i < keys.length; i++) values[String(map[keys[i]])] = true
  var cloned = JSON.parse(JSON.stringify(plan || {}))
  var errors = []
  var lines = Array.isArray(cloned.lines) ? cloned.lines : []
  for (var l = 0; l < lines.length; l++) {
    lines[l].covers_occasion_ids = mapIdList(
      lines[l].covers_occasion_ids,
      map,
      values,
      errors,
      "line " + (lines[l].name || l)
    )
  }
  var gaps = Array.isArray(cloned.gaps) ? cloned.gaps : []
  for (var g = 0; g < gaps.length; g++) {
    gaps[g].closes_occasion_ids = mapIdList(
      gaps[g].closes_occasion_ids,
      map,
      values,
      errors,
      "gap " + (gaps[g].id || g)
    )
  }
  if (errors.length) {
    throw new Error("mapOccasionKeysToIds: unknown occasion key: " + errors.join("; "))
  }
  return cloned
}

function travelerIdsFrom(input) {
  var opts = (input && input.opts) || {}
  var out = []
  if (Array.isArray(opts.traveler_ids) && opts.traveler_ids.length) {
    for (var i = 0; i < opts.traveler_ids.length; i++) {
      helpers.uniquePush(out, helpers.asId(opts.traveler_ids[i]))
    }
    if (!out.length) out.push("")
    return out
  }
  var travelers = Array.isArray(input.travelers) ? input.travelers : []
  for (var t = 0; t < travelers.length; t++) {
    helpers.uniquePush(out, helpers.asId(travelers[t].id || travelers[t]))
  }
  if (out.length) return out
  var items = Array.isArray(input.items) ? input.items : []
  for (var j = 0; j < items.length; j++) {
    helpers.uniquePush(out, helpers.asId(items[j].traveler || items[j].traveler_id))
  }
  if (!out.length) out.push("")
  return out
}

function mergePackingPlan(existing, built, opts) {
  opts = opts || {}
  if (opts.forcePack === true) {
    var forced = Object.assign({}, built)
    forced.user_edited = false
    return forced
  }
  if (!existing) {
    var fresh = Object.assign({}, built)
    fresh.user_edited = false
    return fresh
  }
  if (existing.user_edited === true) {
    return {
      trip_id: existing.trip_id || built.trip_id,
      scope_id: existing.scope_id || built.scope_id,
      traveler_id: existing.traveler_id || built.traveler_id,
      status: existing.status || "draft",
      user_edited: true,
      engine_version: existing.engine_version || built.engine_version,
      climate_pack_version:
        existing.climate_pack_version || built.climate_pack_version,
      prefs: existing.prefs || {},
      lines: existing.lines || [],
      leave_out: existing.leave_out || [],
      gaps: existing.gaps || [],
      stats: existing.stats || {},
      notes: existing.notes || "",
    }
  }
  var rebuilt = Object.assign({}, built)
  rebuilt.user_edited = false
  return rebuilt
}

function travelerLabel(plan) {
  return String(plan.traveler_id || plan.traveler || "traveler")
}

function summarizeForPackTask(plans, opts) {
  opts = opts || {}
  var list = Array.isArray(plans) ? plans : []
  var lineCount = 0
  var gapCount = 0
  var parts = []
  for (var i = 0; i < list.length; i++) {
    var pl = list[i] || {}
    var n = Array.isArray(pl.lines) ? pl.lines.length : 0
    var g = Array.isArray(pl.gaps) ? pl.gaps.length : 0
    if (pl.stats && typeof pl.stats.gap_count === "number") g = pl.stats.gap_count
    lineCount += n
    gapCount += g
    parts.push("~" + n + " lines " + travelerLabel(pl))
  }
  var engine = opts.engine_version || helpers.ACTIVE_PACKING_ENGINE_VERSION
  var climate = opts.climate_pack_version || helpers.ACTIVE_CLIMATE_PACK_VERSION
  var who = parts.length ? parts.join(", ") : "0 lines"
  var detail =
    "Pack for Escape (" +
    who +
    "). " +
    gapCount +
    " gaps. Climate " +
    climate +
    ". Engine " +
    engine +
    "."
  detail = packLib.truncate(detail, DETAIL_LIMIT, "...")
  return { detail: detail, gap_count: gapCount, line_count: lineCount }
}

function packPromptBase(tripPlain, opts, concernSuffix, title, detail) {
  opts = opts || {}
  var packScope = helpers.asId(opts.pack_scope_id)
  if (!packScope) return []
  var trip = tripPlain || {}
  var start = trip.start ? String(trip.start).slice(0, 10) : ""
  if (!start) return []
  var tripId = helpers.asId(trip.id || "t")
  var text = String(detail || "")
  text = packLib.truncate(text, DETAIL_LIMIT, "...")
  return [
    packLib.makeNotice({
      concern_key: "trip:" + tripId + ":" + concernSuffix,
      deadline: start,
      remediation_days: 7,
      buffer_days: 3,
      title: title,
      module: "wardrobe",
      source: "trip",
      scope_id: packScope,
      detail: text,
      trip_id: tripId,
    }),
  ]
}

function buildPackSuitcasePrompt(tripPlain, summary, opts) {
  var sum = summary || { detail: "", gap_count: 0, line_count: 0 }
  return packPromptBase(
    tripPlain,
    opts,
    "pack_suitcase",
    "Pack suitcase",
    sum.detail || "Pack suitcase."
  )
}

function buildPackingGapsPrompt(tripPlain, plans, opts) {
  var sum = summarizeForPackTask(plans, opts)
  if (!sum.gap_count) return []
  return packPromptBase(
    tripPlain,
    opts,
    "packing_gaps",
    "Resolve packing gaps",
    sum.detail
  )
}

function recommendPacking(input) {
  var inp = input && typeof input === "object" ? input : {}
  var pack = helpers.loadClimatePack(inp.climatePack)
  var climate = helpers.climateRange(inp.days, pack, inp.occasions)
  var nights = helpers.nightsOfTrip(inp.trip)
  var ids = travelerIdsFrom(inp)
  var plans = []
  for (var i = 0; i < ids.length; i++) {
    plans.push(stages.recommendForTraveler(inp, ids[i], pack, climate, nights))
  }
  return {
    plans: plans,
    engine_version: helpers.ACTIVE_PACKING_ENGINE_VERSION,
    climate_pack_version: pack.pack_version,
  }
}

module.exports = {
  ACTIVE_PACKING_ENGINE_VERSION: helpers.ACTIVE_PACKING_ENGINE_VERSION,
  ACTIVE_CLIMATE_PACK_VERSION: helpers.ACTIVE_CLIMATE_PACK_VERSION,
  SPARE_TOPS_DIVISOR_NO_LAUNDRY: helpers.SPARE_TOPS_DIVISOR_NO_LAUNDRY,
  SPARE_TOPS_DIVISOR_LAUNDRY: helpers.SPARE_TOPS_DIVISOR_LAUNDRY,
  SPARE_TOPS_CAP: helpers.SPARE_TOPS_CAP,
  SPARE_BOTTOMS_BASE: helpers.SPARE_BOTTOMS_BASE,
  SPARE_BOTTOMS_LAUNDRY: helpers.SPARE_BOTTOMS_LAUNDRY,
  SPARE_UNDERWEAR_CAP: helpers.SPARE_UNDERWEAR_CAP,
  SPARE_SLEEP_BASE: helpers.SPARE_SLEEP_BASE,
  SPARE_SLEEP_LAUNDRY: helpers.SPARE_SLEEP_LAUNDRY,
  CLIMATE_SPAN_LAYER_C: helpers.CLIMATE_SPAN_LAYER_C,
  INDOOR_AC_MIN_WARMTH: helpers.INDOOR_AC_MIN_WARMTH,
  COOL_OUTDOOR_MIN_WARMTH: helpers.COOL_OUTDOOR_MIN_WARMTH,
  RAIN_SHELL_CATEGORIES: helpers.RAIN_SHELL_CATEGORIES,
  SCORE_NEW_FORMALITY_OCC: helpers.SCORE_NEW_FORMALITY_OCC,
  SCORE_NEUTRAL_COLOR: helpers.SCORE_NEUTRAL_COLOR,
  SCORE_BASE_MATCH: helpers.SCORE_BASE_MATCH,
  SCORE_MULTI_FORMALITY_BAND: helpers.SCORE_MULTI_FORMALITY_BAND,
  PENALTY_WARMTH_OVER: helpers.PENALTY_WARMTH_OVER,
  PENALTY_ALREADY_HAVE_CAT: helpers.PENALTY_ALREADY_HAVE_CAT,
  NEUTRAL_COLORS: helpers.NEUTRAL_COLORS,
  FORMALITY_LAYER_OK: helpers.FORMALITY_LAYER_OK,
  FORMALITY_MAP: helpers.FORMALITY_MAP,
  CATEGORY_DEFAULTS: helpers.CATEGORY_DEFAULTS,
  loadClimatePack: helpers.loadClimatePack,
  resolveClimateForDay: helpers.resolveClimateForDay,
  formalityOfDressCode: helpers.formalityOfDressCode,
  formalityOfItem: helpers.formalityOfItem,
  normalizeItemAttributes: helpers.normalizeItemAttributes,
  validateItemAttributes: helpers.validateItemAttributes,
  occasionNaturalKey: helpers.occasionNaturalKey,
  asId: helpers.asId,
  recommendPacking: recommendPacking,
  validatePlanDraft: helpers.validatePlanDraft,
  assertNoPrivateLeak: helpers.assertNoPrivateLeak,
  mapOccasionKeysToIds: mapOccasionKeysToIds,
  mergePackingPlan: mergePackingPlan,
  summarizeForPackTask: summarizeForPackTask,
  buildPackSuitcasePrompt: buildPackSuitcasePrompt,
  buildPackingGapsPrompt: buildPackingGapsPrompt,
}
