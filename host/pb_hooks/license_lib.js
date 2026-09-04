/// <reference path="../pb_data/types.d.ts" />
/**
 * Source licensing (tdd-01-architecture.md 6.3b Plane 7, gap C28).
 *
 * "Nothing enforces source licensing." Enrichment stores claims taken from
 * somebody else's page, and the export chokepoint (6.8.6) then puts facts into
 * a bundle that leaves the device. Two different questions, and they have
 * different answers for the same licence: `mayStore` asks whether the row may
 * sit in `pb_data` at all, `mayRedistribute` asks whether it may leave in a
 * bundle, an album or a printed brochure.
 *
 * FAIL CLOSED. A licence nobody declared is `unknown`, and `unknown` stores
 * nothing and redistributes nothing. That is the only safe reading: the cost of
 * guessing wrong on redistribution is a printed book that infringes, and no
 * undo exists after it is printed.
 *
 * This is a Plane 7 domain rule, so it lives in one lib and both the store-time
 * check (`assertSourceLicense`, AFTER_WRITE on `sources`) and the export-time
 * check read it. No database, no clock, no network.
 */

/**
 * The licence table. `store` and `redistribute` are the two answers; `attribute`
 * says whether a redistribution must carry the attribution line.
 *
 * `official_terms` is a port authority or cruise line publishing its own hours:
 * fine to hold, never fine to republish, because the terms are per-source and
 * nobody has read them all. `cc_by_nc` stores and does not redistribute, because
 * a Blurb print run is a commercial press even when the book is a gift.
 */
var LICENSES = {
  public_domain: { store: true, redistribute: true, attribute: false },
  cc_by: { store: true, redistribute: true, attribute: true },
  cc_by_sa: { store: true, redistribute: true, attribute: true },
  cc_by_nc: { store: true, redistribute: false, attribute: true },
  official_terms: { store: true, redistribute: false, attribute: true },
  proprietary: { store: false, redistribute: false, attribute: true },
  unknown: { store: false, redistribute: false, attribute: true },
}

/** The licence key a value names, or "unknown". Never throws. */
function licenseOf(value) {
  var key = String(value == null ? "" : value).trim()
  return Object.prototype.hasOwnProperty.call(LICENSES, key) ? key : "unknown"
}

/** Every licence key, for a select column and for a test that wants the set. */
function licenseKeys() {
  return Object.keys(LICENSES).sort()
}

/** May a row taken under this licence be held in pb_data at all? */
function mayStore(value) {
  return LICENSES[licenseOf(value)].store
}

/** May it leave in a bundle, an album or a print run? */
function mayRedistribute(value) {
  return LICENSES[licenseOf(value)].redistribute
}

/**
 * The attribution line a redistribution must carry, or "" when this source may
 * not be redistributed at all - the caller then has nothing to print and must
 * drop the row rather than print it bare.
 */
function attributionFor(source) {
  var s = source && typeof source === "object" ? source : {}
  if (!mayRedistribute(s.license)) return ""
  var name = String(s.attribution || s.name || "").trim()
  if (!name) return ""
  var url = String(s.license_url || s.url || "").trim()
  return url ? name + " (" + url + ")" : name
}

/**
 * Why this `sources` row may not be saved. Empty is the pass.
 *
 * The columns are all optional in migration 020, so this function is the single
 * author of the refusal and there is one message - the shape step 2b.7 settled
 * for `quota_targets`.
 *
 * @param {object} values plain values bag, never a PocketBase record
 * @returns {string[]}
 */
function decideSourceLicense(values) {
  var v = values && typeof values === "object" ? values : {}
  var errors = []
  var raw = String(v.license == null ? "" : v.license).trim()
  if (!raw) {
    errors.push(
      "sources.license must be declared; leaving it blank reads as 'unknown', " +
        "which stores nothing and redistributes nothing (C28)"
    )
    return errors
  }
  if (!Object.prototype.hasOwnProperty.call(LICENSES, raw)) {
    errors.push(
      "sources.license '" + raw + "' is not one of " + licenseKeys().join(", ")
    )
    return errors
  }
  var rule = LICENSES[raw]
  if (!rule.store) {
    errors.push(
      "sources.license '" + raw + "' may not be stored, so this row cannot exist"
    )
  }
  if (rule.attribute && !String(v.attribution || "").trim()) {
    errors.push("sources.license '" + raw + "' requires an attribution line")
  }
  if (raw === "cc_by" || raw === "cc_by_sa" || raw === "cc_by_nc") {
    if (!String(v.license_url || "").trim()) {
      errors.push("sources.license '" + raw + "' requires license_url")
    }
  }
  return errors
}

module.exports = {
  LICENSES: LICENSES,
  licenseOf: licenseOf,
  licenseKeys: licenseKeys,
  mayStore: mayStore,
  mayRedistribute: mayRedistribute,
  attributionFor: attributionFor,
  decideSourceLicense: decideSourceLicense,
}
