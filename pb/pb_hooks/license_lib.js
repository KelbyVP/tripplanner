/// <reference path="../pb_data/types.d.ts" />
/**
 * Source license helpers. Fail closed: a missing source, a missing bool,
 * or an empty license forbids store and redistribute, and requires a line.
 */

var NO_ATTRIBUTION = ["CC0-1.0", "CC0"]

function asSource(raw) {
  if (!raw || typeof raw !== "object") return {}
  return raw
}

function mayStore(source) {
  return asSource(source).may_store_raw === true
}

function mayRedistribute(source) {
  return asSource(source).may_redistribute === true
}

function attributionFor(source) {
  return String(asSource(source).attribution || "").trim()
}

function requiresAttribution(source) {
  var license = String(asSource(source).license || "").trim()
  if (!license) return true
  return NO_ATTRIBUTION.indexOf(license) < 0
}

module.exports = {
  mayStore: mayStore,
  mayRedistribute: mayRedistribute,
  attributionFor: attributionFor,
  requiresAttribution: requiresAttribution,
}
