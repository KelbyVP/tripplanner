/**
 * Likeness consent and input provenance for artwork. TDD step 2.9, gap C29.
 *
 * The try-on descriptor generates an image OF A PERSON from photographs of
 * that person. Two things have to be true before one exists, and neither was
 * checked anywhere:
 *
 *   1. the traveller whose likeness it is has said yes;
 *   2. the row records what it was made from - which media, and a hash over
 *      those bytes - so the answer survives the request that produced it.
 *
 * This is the single author of the 400 for all of it. `018_likeness_consent.js`
 * leaves every column optional precisely so that this file, and not PocketBase's
 * generic required-field error, decides what is refused and says why (the shape
 * Brief 12 K19 established).
 *
 * Try-on itself is not built. Landing the check first is deliberate: a
 * descriptor added later cannot skip a rule that is already wired into
 * AFTER_WRITE, whereas a rule added later has to be remembered.
 *
 * Pure apart from one lookup. No clock, no network, no randomness.
 */

var SHA256 = /^[0-9a-f]{64}$/i

function asId(value) {
  if (!value) return ""
  if (typeof value === "string") return value
  if (typeof value === "object" && value.id) return String(value.id)
  return ""
}

function asIdList(value) {
  if (!value) return []
  var raw = Array.isArray(value) ? value : [value]
  var out = []
  for (var i = 0; i < raw.length; i++) {
    var id = asId(raw[i])
    if (id) out.push(id)
  }
  return out
}

/**
 * Does this artwork row depend on someone's likeness?
 *
 * Two independent answers, either of which is enough. A row whose SUBJECT is a
 * traveller is a picture of that person by definition. And a row that names
 * any `source_media` was derived from photographs, whatever it calls its
 * subject - provenance, not subject type, so a try-on cannot escape the rule
 * by pointing its subject somewhere else.
 */
function usesLikeness(record) {
  if (!record) return false
  if (String(record.get("subject_collection") || "") === "travelers") return true
  return asIdList(record.get("source_media")).length > 0
}

/**
 * Every `source_media` row must sit in the artwork's own scope (invariant I6).
 *
 * `018_likeness_consent.js` made `source_media` a relation to `memories`, and
 * `assertArtworkSubjectScope` reads only the SUBJECT - so without this an
 * artwork in one scope could be built from another scope's photographs and
 * then carry them into a bundle that scope exports. `assertAlbumMediaScope` is
 * the same rule over `albums`/`memories` and is the shape followed here.
 *
 * An absent scope on either side is not a mismatch: the artwork's own scope is
 * stamped by the kernel on this same save, and a scopeless row crosses no
 * boundary.
 */
function assertSourceMediaScope(app, record) {
  var ownScope = asId(record.get("scope"))
  var media = asIdList(record.get("source_media"))
  for (var i = 0; i < media.length; i++) {
    var memory
    try {
      memory = app.findRecordById("memories", media[i])
    } catch (err) {
      throw new BadRequestError("likeness: source media not found: " + media[i])
    }
    var mediaScope = asId(memory.get("scope"))
    if (!ownScope || !mediaScope) continue
    if (mediaScope !== ownScope) {
      throw new BadRequestError(
        "likeness: source_media " +
          media[i] +
          " must share the artwork scope (promote or copy it first)"
      )
    }
  }
}

/**
 * Refuse an artwork that uses a likeness without consent or without
 * provenance. A row that uses no likeness is not this check's business.
 */
function assertLikenessConsent(app, record) {
  if (!usesLikeness(record)) return
  var travelerId = ""
  if (String(record.get("subject_collection") || "") === "travelers") {
    travelerId = asId(record.get("subject_id"))
  }
  if (!travelerId) {
    throw new BadRequestError(
      "artwork built from source_media must name the traveller it depicts " +
        "(subject_collection travelers)"
    )
  }
  var traveler
  try {
    traveler = app.findRecordById("travelers", travelerId)
  } catch (err) {
    throw new BadRequestError("likeness: traveller not found: " + travelerId)
  }
  // Absent is not yes. The column was added to rows that predate the question,
  // and refusal is the only safe reading of a row that was never asked.
  if (traveler.get("likeness_consent") !== true) {
    throw new BadRequestError(
      "traveller " + travelerId + " has not consented to a likeness"
    )
  }
  if (asIdList(record.get("source_media")).length < 1) {
    throw new BadRequestError("likeness: source_media is required")
  }
  assertSourceMediaScope(app, record)
  var hash = String(record.get("input_sha256") || "")
  if (!hash) {
    throw new BadRequestError("likeness: input_sha256 is required")
  }
  if (!SHA256.test(hash)) {
    // A provenance field that accepts anything records nothing.
    throw new BadRequestError("likeness: input_sha256 must be 64 hex characters")
  }
}

module.exports = {
  SHA256: SHA256,
  asId: asId,
  asIdList: asIdList,
  assertSourceMediaScope: assertSourceMediaScope,
  usesLikeness: usesLikeness,
  assertLikenessConsent: assertLikenessConsent,
}
