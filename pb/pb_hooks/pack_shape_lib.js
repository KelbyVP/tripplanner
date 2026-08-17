/// <reference path="../pb_data/types.d.ts" />
/**
 * Shared pack loader, country normalizer, and prompt builder for cash and entry.
 * No database, no network, no clock, no filesystem.
 */

var DETAIL_MAX = 1000

function loadPack(override, fallback, spec) {
  spec = spec || {}
  var name = spec.name || "loadPack"
  var pack = override || fallback
  if (!pack || typeof pack !== "object") {
    throw new Error(name + ": pack object required")
  }
  if (!pack.pack_version) {
    throw new Error(name + ": pack_version required")
  }
  var fields = spec.fields || {}
  var keys = Object.keys(fields)
  for (var i = 0; i < keys.length; i++) {
    var key = keys[i]
    var rule = fields[key]
    var val = pack[key]
    if (rule === "array") {
      if (!Array.isArray(val)) {
        throw new Error(name + ": " + key + " array required")
      }
    } else if (rule === "object") {
      if (!val || typeof val !== "object") {
        throw new Error(name + ": " + key + " object required")
      }
    } else if (rule === "number") {
      if (val == null || typeof val !== "number" || !isFinite(val)) {
        throw new Error(name + ": " + key + " number required")
      }
    }
  }
  return pack
}

/**
 * Exact map key, then lowercase alias, then case-fold of map keys.
 * knownKeys (when map is omitted) is an identity map.
 */
function normalizeCountry(str, opts) {
  if (str == null) return ""
  var s = String(str).trim()
  if (!s) return ""
  opts = opts || {}
  var map = opts.map
  if (!map) {
    map = {}
    var known = opts.knownKeys
    if (Array.isArray(known)) {
      for (var i = 0; i < known.length; i++) {
        var k = known[i]
        if (k != null && k !== "") map[k] = k
      }
    }
  }
  if (Object.prototype.hasOwnProperty.call(map, s)) {
    return map[s]
  }
  var lower = s.toLowerCase()
  var aliases = opts.aliases || {}
  if (Object.prototype.hasOwnProperty.call(aliases, lower)) {
    return aliases[lower]
  }
  var keys = Object.keys(map)
  for (var j = 0; j < keys.length; j++) {
    if (String(keys[j]).toLowerCase() === lower) {
      return map[keys[j]]
    }
  }
  return ""
}

function buildPrompt(fields) {
  fields = fields || {}
  var out = {}
  var keys = Object.keys(fields)
  for (var i = 0; i < keys.length; i++) {
    out[keys[i]] = fields[keys[i]]
  }
  if (typeof out.detail === "string" && out.detail.length > DETAIL_MAX) {
    out.detail = out.detail.slice(0, DETAIL_MAX)
  }
  return out
}

module.exports = {
  loadPack: loadPack,
  normalizeCountry: normalizeCountry,
  buildPrompt: buildPrompt,
  DETAIL_MAX: DETAIL_MAX,
}
