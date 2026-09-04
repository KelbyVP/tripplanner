/**
 * Item attribute adapter and formality maps (Brief 07).
 * No database, no network, no clock, no filesystem.
 */

/**
 * TDD step 2b.6 (gap S27): these three tables were code. A new garment
 * category or a new dress code was a code edit, which is an I3 violation
 * already in tree - and the quota engine is this vocabulary's second consumer.
 * They are pack data now; sync-packing-attributes.mjs validates that every
 * category declares a whole formality and warmth and a DECLARED layer, that
 * every dress code maps to a formality and is already trimmed and lowercase
 * (formalityOfDressCode folds before the lookup, so a key that is not could
 * never be reached), and that formality_layer_ok names only real categories
 * and still carries the level-1 row packing_covers falls back to.
 */
var pack = require("./packing_attributes_pack.js")

var FORMALITY_LAYER_OK = pack.formality_layer_ok
var FORMALITY_MAP = pack.formality_map
var CATEGORY_DEFAULTS = pack.category_defaults

function formalityOfDressCode(str) {
  var s = str == null ? "" : String(str).trim().toLowerCase()
  if (Object.prototype.hasOwnProperty.call(FORMALITY_MAP, s)) {
    return FORMALITY_MAP[s]
  }
  return pack.default_dress_formality
}

function cloneAttributes(attrs) {
  var src = attrs && typeof attrs === "object" ? attrs : {}
  var out = {}
  var keys = Object.keys(src)
  for (var i = 0; i < keys.length; i++) {
    out[keys[i]] = src[keys[i]]
  }
  return out
}

function normalizeItemAttributes(item) {
  var it = item || {}
  var warnings = []
  var attrs = cloneAttributes(it.attributes)
  var hasFormality = attrs.formality != null
  var hasColorFamily = !!attrs.color_family
  var hasLegacyFormal = Object.prototype.hasOwnProperty.call(attrs, "formal")
  var hasLegacyColor = typeof attrs.color === "string" && attrs.color
  if (!hasFormality && hasLegacyFormal) {
    attrs.formality = attrs.formal === true ? 3 : 1
    warnings.push("legacy_formal")
  }
  if (!hasColorFamily && hasLegacyColor) {
    attrs.color_family = String(attrs.color).toLowerCase()
    warnings.push("legacy_color")
  }
  var cat = String(it.category || "").trim()
  var defaults = CATEGORY_DEFAULTS[cat]
  if (defaults) {
    if (attrs.formality == null) attrs.formality = defaults.formality
    if (!attrs.layer) attrs.layer = defaults.layer
    if (attrs.warmth == null) attrs.warmth = defaults.warmth
  }
  return { attributes: attrs, warnings: warnings }
}

function validateItemAttributes(item) {
  var it = item || {}
  var errors = []
  var warnings = []
  var cat = String(it.category || "").trim()
  if (!cat) {
    errors.push("category required")
  }
  var attrs = it.attributes && typeof it.attributes === "object" ? it.attributes : {}
  var hasFormality = attrs.formality != null
  var hasColorFamily = !!attrs.color_family
  var hasLegacyFormal = Object.prototype.hasOwnProperty.call(attrs, "formal")
  var hasLegacyColor = typeof attrs.color === "string" && attrs.color
  if ((hasLegacyFormal || hasLegacyColor) && !hasFormality && !hasColorFamily) {
    warnings.push("legacy_only")
  } else if (hasLegacyFormal || hasLegacyColor) {
    if (!hasFormality || !hasColorFamily) warnings.push("legacy_keys")
  }
  if (!hasFormality) warnings.push("missing_formality")
  return { ok: errors.length === 0, errors: errors, warnings: warnings }
}

function formalityOfItem(item) {
  var norm = normalizeItemAttributes(item)
  var f = Number(norm.attributes.formality)
  if (!isFinite(f)) return pack.default_item_formality
  return f
}

module.exports = {
  FORMALITY_LAYER_OK: FORMALITY_LAYER_OK,
  FORMALITY_MAP: FORMALITY_MAP,
  CATEGORY_DEFAULTS: CATEGORY_DEFAULTS,
  formalityOfDressCode: formalityOfDressCode,
  normalizeItemAttributes: normalizeItemAttributes,
  validateItemAttributes: validateItemAttributes,
  formalityOfItem: formalityOfItem,
}
