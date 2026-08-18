/**
 * Typed quota_targets.target. A number cannot carry a unit, a comparator,
 * a subset filter, a group-by, and a bound at once.
 * Vocabulary comes from packing_attributes.js. Unknown keys fail closed.
 */

var packing = require("./packing_attributes.js")

var UNITS = { percent: true, count: true }
var COMPARATORS = { gte: true, lte: true, eq: true }
var EXPR_KEYS = {
  unit: true,
  comparator: true,
  subset: true,
  group_by: true,
  bound: true,
}

function fail(msg) {
  throw new Error(msg)
}

function hasOwn(obj, key) {
  return Object.prototype.hasOwnProperty.call(obj, key)
}

function isPlainObject(value) {
  return value != null && typeof value === "object" && !Array.isArray(value)
}

function finiteNumber(value) {
  return typeof value === "number" && isFinite(value)
}

/**
 * Item attrs packing_attributes.js already names, plus dress_code from
 * FORMALITY_MAP. A new key is a vocabulary change, not a silent pass.
 */
function attributeKinds() {
  return {
    formality: "number",
    warmth: "number",
    color_family: "string",
    layer: "layer",
    category: "category",
    dress_code: "dress_code",
  }
}

function layerValues() {
  var out = {}
  var cats = Object.keys(packing.CATEGORY_DEFAULTS)
  for (var i = 0; i < cats.length; i++) {
    var layer = packing.CATEGORY_DEFAULTS[cats[i]].layer
    if (layer) out[layer] = true
  }
  return out
}

function isKnownAttribute(name) {
  return hasOwn(attributeKinds(), name)
}

function parseJsonString(value) {
  try {
    return JSON.parse(value)
  } catch (err) {
    fail("quota_targets.target is not valid json")
  }
}

/**
 * PocketBase JSON fields arrive as JSONRaw: a byte array with string().
 * Node tests pass a plain object. Both must parse the same way.
 */
function coerceStored(value) {
  if (value == null) return value
  if (
    typeof value === "string" ||
    typeof value === "number" ||
    typeof value === "boolean"
  ) {
    return value
  }
  if (value && typeof value.string === "function") {
    try {
      return String(value.string())
    } catch (err) {
      return value
    }
  }
  if (Array.isArray(value) && value.length > 0) {
    var allBytes = true
    for (var i = 0; i < value.length; i++) {
      if (typeof value[i] !== "number") {
        allBytes = false
        break
      }
    }
    if (allBytes) {
      var text = ""
      for (var j = 0; j < value.length; j++) {
        text += String.fromCharCode(value[j])
      }
      var ch = text.charAt(0)
      if (
        ch === "{" ||
        ch === "[" ||
        ch === '"' ||
        ch === "-" ||
        (ch >= "0" && ch <= "9") ||
        ch === "t" ||
        ch === "f" ||
        ch === "n"
      ) {
        return text
      }
    }
  }
  return value
}

function parseLeaf(name, kind, value) {
  if (kind === "number") {
    if (!finiteNumber(value)) {
      fail("quota_targets.target.subset." + name + " must be a finite number")
    }
    return value
  }
  if (typeof value !== "string" || !value) {
    fail("quota_targets.target.subset." + name + " must be a non-empty string")
  }
  if (kind === "dress_code") {
    var folded = value.trim().toLowerCase()
    if (!hasOwn(packing.FORMALITY_MAP, folded)) {
      fail("quota_targets.target.subset.dress_code is unknown")
    }
    return folded
  }
  if (kind === "category") {
    if (!hasOwn(packing.CATEGORY_DEFAULTS, value)) {
      fail("quota_targets.target.subset.category is unknown")
    }
    return value
  }
  if (kind === "layer") {
    if (!hasOwn(layerValues(), value)) {
      fail("quota_targets.target.subset.layer is unknown")
    }
    return value
  }
  return value
}

function parseSubsetValue(name, kind, value) {
  if (isPlainObject(value)) {
    var keys = Object.keys(value)
    if (keys.length !== 1) {
      fail("quota_targets.target.subset." + name + " comparator must have one key")
    }
    var cmp = keys[0]
    if (!hasOwn(COMPARATORS, cmp)) {
      fail("quota_targets.target.subset." + name + " comparator is unknown")
    }
    if (kind !== "number" && cmp !== "eq") {
      fail("quota_targets.target.subset." + name + " is not numeric")
    }
    var leaf = {}
    leaf[cmp] = parseLeaf(name, kind, value[cmp])
    return leaf
  }
  return parseLeaf(name, kind, value)
}

function parseSubset(value) {
  if (!isPlainObject(value)) {
    fail("quota_targets.target.subset must be an object")
  }
  var kinds = attributeKinds()
  var keys = Object.keys(value)
  var out = {}
  for (var i = 0; i < keys.length; i++) {
    var key = keys[i]
    if (!hasOwn(kinds, key)) {
      fail("quota_targets.target.subset has unknown attribute '" + key + "'")
    }
    out[key] = parseSubsetValue(key, kinds[key], value[key])
  }
  return out
}

function parseGroupBy(value) {
  if (value === null) return null
  if (typeof value !== "string" || !value) {
    fail("quota_targets.target.group_by must be null or a known attribute")
  }
  if (!isKnownAttribute(value)) {
    fail("quota_targets.target.group_by is unknown attribute '" + value + "'")
  }
  return value
}

function parseBound(value, unit) {
  if (!finiteNumber(value)) {
    fail("quota_targets.target.bound must be a finite number")
  }
  if (unit === "percent" && (value < 0 || value > 100)) {
    fail("quota_targets.target.bound for percent must be 0-100")
  }
  return value
}

function parseTarget(value) {
  value = coerceStored(value)
  if (value == null) fail("quota_targets.target is required")
  if (typeof value === "number") {
    fail("quota_targets.target must be a structured object, not a number")
  }
  var obj = value
  if (typeof value === "string") {
    obj = parseJsonString(value)
  }
  if (typeof obj === "number") {
    fail("quota_targets.target must be a structured object, not a number")
  }
  if (!isPlainObject(obj)) {
    fail("quota_targets.target must be a structured object")
  }
  var keys = Object.keys(obj)
  for (var i = 0; i < keys.length; i++) {
    if (!hasOwn(EXPR_KEYS, keys[i])) {
      fail("quota_targets.target has unknown key '" + keys[i] + "'")
    }
  }
  if (!hasOwn(obj, "unit")) fail("quota_targets.target.unit is required")
  if (!hasOwn(obj, "comparator")) fail("quota_targets.target.comparator is required")
  if (!hasOwn(obj, "subset")) fail("quota_targets.target.subset is required")
  if (!hasOwn(obj, "group_by")) fail("quota_targets.target.group_by is required")
  if (!hasOwn(obj, "bound")) fail("quota_targets.target.bound is required")

  var unit = obj.unit
  if (!hasOwn(UNITS, unit)) fail("quota_targets.target.unit is unknown")
  var comparator = obj.comparator
  if (!hasOwn(COMPARATORS, comparator)) {
    fail("quota_targets.target.comparator is unknown")
  }

  return {
    unit: unit,
    comparator: comparator,
    subset: parseSubset(obj.subset),
    group_by: parseGroupBy(obj.group_by),
    bound: parseBound(obj.bound, unit),
  }
}

function serializeTarget(value) {
  var expr = parseTarget(value)
  return JSON.stringify({
    unit: expr.unit,
    comparator: expr.comparator,
    subset: expr.subset,
    group_by: expr.group_by,
    bound: expr.bound,
  })
}

function wrapLegacyNumber(n) {
  if (!finiteNumber(n)) fail("legacy target must be a finite number")
  return {
    unit: "count",
    comparator: "eq",
    subset: {},
    group_by: null,
    bound: n,
  }
}

function convertStoredTarget(raw) {
  raw = coerceStored(raw)
  if (typeof raw === "number") return wrapLegacyNumber(raw)
  if (typeof raw === "string") {
    var parsed
    try {
      parsed = JSON.parse(raw)
    } catch (err) {
      parsed = null
    }
    if (typeof parsed === "number") return wrapLegacyNumber(parsed)
  }
  return parseTarget(raw)
}

module.exports = {
  parseTarget: parseTarget,
  serializeTarget: serializeTarget,
  wrapLegacyNumber: wrapLegacyNumber,
  convertStoredTarget: convertStoredTarget,
}
