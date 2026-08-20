/**
 * Climate pack load, resolve, and trip range (Brief 07).
 * No database, no network, no clock, no filesystem.
 * Climate via require("./packing_climate_pack.js") only.
 */

var climateTwin = require("./packing_climate_pack.js")
var dayKinds = require("./day_kinds_lib.js")

var ACTIVE_CLIMATE_PACK_VERSION = climateTwin.pack_version

var CLIMATE_SPAN_LAYER_C = 12
var INDOOR_AC_MIN_WARMTH = 2
var COOL_OUTDOOR_MIN_WARMTH = 3
var RAIN_SHELL_CATEGORIES = ["outer", "jacket"]

function isFiniteNumber(n) {
  return typeof n === "number" && isFinite(n)
}

function assertBand(band, loc) {
  var where = loc || "band"
  if (!band || typeof band !== "object") {
    throw new Error("loadClimatePack: " + where + " object required")
  }
  if (!isFiniteNumber(band.t_low_c)) {
    throw new Error("loadClimatePack: " + where + " t_low_c must be finite")
  }
  if (!isFiniteNumber(band.t_high_c)) {
    throw new Error("loadClimatePack: " + where + " t_high_c must be finite")
  }
  if (band.t_high_c < band.t_low_c) {
    throw new Error("loadClimatePack: " + where + " t_high_c below t_low_c")
  }
  if (typeof band.precip_likely !== "boolean") {
    throw new Error("loadClimatePack: " + where + " precip_likely must be boolean")
  }
  if (band.port_tags != null && !Array.isArray(band.port_tags)) {
    throw new Error("loadClimatePack: " + where + " port_tags must be an array")
  }
}

function loadClimatePack(override) {
  var pack = override === undefined || override === null ? climateTwin : override
  if (!pack || typeof pack !== "object") {
    throw new Error("loadClimatePack: pack object required")
  }
  if (!pack.pack_version) {
    throw new Error("loadClimatePack: pack_version required")
  }
  assertBand(pack.default_band, "default_band")
  var byDate = pack.by_date || {}
  var dateKeys = Object.keys(byDate)
  for (var i = 0; i < dateKeys.length; i++) {
    assertBand(byDate[dateKeys[i]], "by_date." + dateKeys[i])
  }
  var byKind = pack.by_kind || {}
  var kindKeys = Object.keys(byKind)
  for (var j = 0; j < kindKeys.length; j++) {
    assertBand(byKind[kindKeys[j]], "by_kind." + kindKeys[j])
  }
  return pack
}

function resolveClimateForDay(day, pack, dayKindsOverride) {
  var p = loadClimatePack(pack)
  var d = day || {}
  var date = String(d.date || "").slice(0, 10)
  if (date && p.by_date && p.by_date[date]) return p.by_date[date]
  var kind = String(d.kind || "")
  if (kind && arguments.length >= 3) {
    var loaded = dayKinds.loadDayKinds(dayKindsOverride)
    var row = loaded.ok ? dayKinds.kindRow(loaded.pack, kind) : { ok: false }
    if (!row.ok) throw new Error("unknown day kind: " + kind)
  }
  if (kind && p.by_kind && p.by_kind[kind]) return p.by_kind[kind]
  return p.default_band
}

function daysFromOccasions(occasions) {
  var list = []
  var arr = Array.isArray(occasions) ? occasions : []
  for (var i = 0; i < arr.length; i++) {
    var occ = arr[i] || {}
    if (occ.day && typeof occ.day === "object") {
      list.push(occ.day)
    } else if (occ.date) {
      list.push({ date: String(occ.date).slice(0, 10), kind: occ.kind })
    }
  }
  return list
}

function climateRange(days, pack, occasions) {
  var list = Array.isArray(days) ? days : []
  if (!list.length) list = daysFromOccasions(occasions)
  var tLow = null
  var tHigh = null
  for (var i = 0; i < list.length; i++) {
    var band = resolveClimateForDay(list[i], pack)
    if (tLow == null || band.t_low_c < tLow) tLow = band.t_low_c
    if (tHigh == null || band.t_high_c > tHigh) tHigh = band.t_high_c
  }
  if (tLow == null) return { t_low_c_min: 0, t_high_c_max: 0 }
  return { t_low_c_min: tLow, t_high_c_max: tHigh }
}

module.exports = {
  ACTIVE_CLIMATE_PACK_VERSION: ACTIVE_CLIMATE_PACK_VERSION,
  CLIMATE_SPAN_LAYER_C: CLIMATE_SPAN_LAYER_C,
  INDOOR_AC_MIN_WARMTH: INDOOR_AC_MIN_WARMTH,
  COOL_OUTDOOR_MIN_WARMTH: COOL_OUTDOOR_MIN_WARMTH,
  RAIN_SHELL_CATEGORIES: RAIN_SHELL_CATEGORIES,
  isFiniteNumber: isFiniteNumber,
  loadClimatePack: loadClimatePack,
  resolveClimateForDay: resolveClimateForDay,
  climateRange: climateRange,
}
