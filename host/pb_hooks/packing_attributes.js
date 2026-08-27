/**
 * Item attribute adapter and formality maps (Brief 07).
 * No database, no network, no clock, no filesystem.
 */

var FORMALITY_LAYER_OK = {
  1: ["shirt", "top", "bottom", "dress", "jacket", "layer", "other"],
  2: ["shirt", "top", "bottom", "dress", "jacket", "layer"],
  3: ["jacket", "dress", "shirt", "bottom", "layer"],
  4: ["jacket", "dress", "shirt", "bottom"],
}

var FORMALITY_MAP = {
  casual: 1,
  "active / sportswear": 1,
  active: 1,
  sportswear: 1,
  "smart casual": 2,
  evening: 3,
}

var CATEGORY_DEFAULTS = {
  jacket: { formality: 3, layer: "outer", warmth: 3 },
  shirt: { formality: 2, layer: "base", warmth: 1 },
  top: { formality: 1, layer: "base", warmth: 1 },
  bottom: { formality: 2, layer: "bottom", warmth: 1 },
  dress: { formality: 3, layer: "base", warmth: 1 },
  shoe: { formality: 1, layer: "shoe", warmth: 0 },
  swim: { formality: 1, layer: "swim", warmth: 0 },
  outer: { formality: 1, layer: "outer", warmth: 3 },
  layer: { formality: 2, layer: "mid", warmth: 2 },
  accessory: { formality: 1, layer: "accessory", warmth: 0 },
  underwear: { formality: 0, layer: "base", warmth: 0 },
  sleep: { formality: 0, layer: "base", warmth: 1 },
  other: { formality: 1, layer: "base", warmth: 1 },
}

function formalityOfDressCode(str) {
  var s = str == null ? "" : String(str).trim().toLowerCase()
  if (Object.prototype.hasOwnProperty.call(FORMALITY_MAP, s)) {
    return FORMALITY_MAP[s]
  }
  return 2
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
  if (!isFinite(f)) return 1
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
