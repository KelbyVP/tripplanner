/**
 * Facet cover predicates (Brief 07).
 * No database, no network, no clock, no filesystem.
 */

var attrs = require("./packing_attributes.js")
var climate = require("./packing_climate.js")

function formalityCats(need) {
  if (need <= 0) return attrs.FORMALITY_LAYER_OK[1]
  return attrs.FORMALITY_LAYER_OK[need] || attrs.FORMALITY_LAYER_OK[1]
}

function isShoe(item) {
  return String(item.attributes.layer || "") === "shoe" || item.category === "shoe"
}

function coversFormality(item, occ) {
  var need = occ.need_formality
  if (attrs.formalityOfItem(item) < need) return false
  return formalityCats(need).indexOf(item.category) >= 0
}

function coversWarmth(item, occ) {
  if (!(occ.need_warmth > 0)) return false
  var w = Number(item.attributes.warmth)
  if (!isFinite(w) || w < occ.need_warmth) return false
  var layer = String(item.attributes.layer || "")
  var cat = String(item.category || "")
  if (layer === "mid" || layer === "outer" || layer === "layer" || layer === "jacket") {
    return true
  }
  return cat === "jacket" || cat === "layer" || cat === "outer"
}

function coversShell(item, occ) {
  if (!occ.need_shell) return false
  if (item.attributes.waterproof === true) return true
  var cat = String(item.category || "")
  return (
    climate.RAIN_SHELL_CATEGORIES.indexOf(cat) >= 0 && item.roles.indexOf("rain") >= 0
  )
}

function coversFootClosed(item, occ) {
  if (!occ.need_foot_closed) return false
  return isShoe(item) && item.attributes.shoe_type === "closed"
}

function coversFootWater(item, occ) {
  if (!occ.need_foot_water) return false
  if (!isShoe(item)) return false
  return item.attributes.shoe_type === "water" || item.attributes.wet_ok === true
}

function isClimateBase(item) {
  var cat = String(item.category || "")
  if (cat === "underwear" || cat === "sleep") return false
  var layer = String(item.attributes.layer || "")
  return layer === "base" || cat === "base"
}

function isMidOuter(item) {
  var layer = String(item.attributes.layer || "")
  var cat = String(item.category || "")
  return (
    layer === "mid" ||
    layer === "outer" ||
    cat === "jacket" ||
    cat === "layer" ||
    cat === "outer"
  )
}

function isSwim(item) {
  return item.category === "swim" || String(item.attributes.layer || "") === "swim"
}

module.exports = {
  formalityCats: formalityCats,
  isShoe: isShoe,
  coversFormality: coversFormality,
  coversWarmth: coversWarmth,
  coversShell: coversShell,
  coversFootClosed: coversFootClosed,
  coversFootWater: coversFootWater,
  isClimateBase: isClimateBase,
  isMidOuter: isMidOuter,
  isSwim: isSwim,
}
