/// <reference path="../../pb_data/types.d.ts" />
/**
 * The reference-data read route, pure half (contract 7.2, gap C11, step 1.17).
 *
 * `places`, `facts` and `sources` are T5 and stay T5. Contract 7.2 rejects the
 * obvious repair outright: an open `listRule` on `facts` lets any session read
 * the whole fact store, and `subject_ref` can point at a scoped subject, so an
 * open list leaks by construction. The client reads reference data through one
 * server route that TAKES THE SUBJECT FROM THE CALLER'S SCOPE and returns only
 * the facts matching it. One route, one place to audit.
 *
 * This file holds the two decisions the route makes and nothing that reads a
 * database: what subject the request names, and what a matching fact looks like
 * once its source licence is applied.
 *
 * No database, no clock, no network.
 */

var licenseLib = require("../license_lib.js")

/**
 * Collections whose rows may be a reference subject.
 *
 * A list, because `subject_ref` is free text and a route that accepted any
 * collection would let a caller name a collection the scope check does not
 * cover. Each entry is a scoped collection, so "is the caller a member" has an
 * answer for every one of them.
 */
var SUBJECT_COLLECTIONS = ["days", "occasions", "activities", "trips", "currency"]

/** `collection/id`, the one shape a `facts.subject_ref` takes. */
function subjectRef(collection, id) {
  return String(collection) + "/" + String(id)
}

/**
 * What the request names, and why it may not be served.
 *
 * @param {object} query the parsed query or body
 * @returns {{ collection: string, id: string, errors: string[] }}
 */
function decideReferenceRequest(query) {
  var v = query && typeof query === "object" && !Array.isArray(query) ? query : {}
  var collection = String(v.subject_collection || "").trim()
  var id = String(v.subject_id || "").trim()
  var errors = []
  if (!collection) errors.push("reference: subject_collection is required")
  else if (SUBJECT_COLLECTIONS.indexOf(collection) < 0) {
    errors.push(
      "reference: subject_collection '" +
        collection +
        "' is not one of " +
        SUBJECT_COLLECTIONS.join(", ")
    )
  }
  if (!id) errors.push("reference: subject_id is required")
  return { collection: collection, id: id, errors: errors }
}

/**
 * One fact, as the client sees it.
 *
 * A fact whose source may not be stored is dropped rather than returned: the
 * row should not exist, and answering with it would make the route the second
 * author of the licence decision. A fact whose source may be redistributed
 * carries its attribution line, so a client that puts it in an album has the
 * credit at hand and never has to reconstruct one.
 *
 * @param {object} fact
 * @param {object|null} source the `sources` row, or null
 * @returns {object|null} null when the fact must not be returned
 */
function projectFact(fact, source) {
  var f = fact && typeof fact === "object" ? fact : {}
  var s = source && typeof source === "object" ? source : null
  if (s && !licenseLib.mayStore(s.license)) return null
  return {
    key: String(f.key || ""),
    value: f.value === undefined ? null : f.value,
    observed_on: String(f.observed_on || ""),
    confidence: f.confidence === undefined || f.confidence === null
      ? null
      : Number(f.confidence),
    source: s ? String(s.name || "") : "",
    attribution: s ? licenseLib.attributionFor(s) : "",
    redistributable: s ? licenseLib.mayRedistribute(s.license) : false,
  }
}

/** Every returnable fact for one subject, ordered by key then observed_on. */
function projectFacts(facts, sourceById) {
  var list = Array.isArray(facts) ? facts : []
  var by = sourceById && typeof sourceById === "object" ? sourceById : {}
  var out = []
  for (var i = 0; i < list.length; i++) {
    var fact = list[i] || {}
    var ids = Array.isArray(fact.source) ? fact.source : [fact.source]
    // `facts.source` is multi since migration 020 (S28). The first source that
    // resolves decides the licence; a fact folded from several sources carries
    // the strictest one, which is the first that refuses.
    var source = null
    for (var j = 0; j < ids.length; j++) {
      var candidate = by[String(ids[j] || "")]
      if (!candidate) continue
      if (!source) source = candidate
      if (!licenseLib.mayStore(candidate.license)) {
        source = candidate
        break
      }
    }
    var row = projectFact(fact, source)
    if (row) out.push(row)
  }
  out.sort(function (a, b) {
    if (a.key !== b.key) return a.key < b.key ? -1 : 1
    if (a.observed_on !== b.observed_on) {
      return a.observed_on < b.observed_on ? -1 : 1
    }
    return a.source < b.source ? -1 : a.source > b.source ? 1 : 0
  })
  return out
}

module.exports = {
  SUBJECT_COLLECTIONS: SUBJECT_COLLECTIONS,
  subjectRef: subjectRef,
  decideReferenceRequest: decideReferenceRequest,
  projectFact: projectFact,
  projectFacts: projectFacts,
}
