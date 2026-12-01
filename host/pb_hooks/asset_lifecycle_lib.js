/**
 * The lifecycle rules artwork and caption genuinely share.
 *
 * WHY THIS FILE EXISTS
 * --------------------
 * Three rules are the same rule over each asset type's own field list, not two
 * rules that happen to look alike:
 *
 *   - a status may only move where that asset's ladder allows;
 *   - `approved` requires every provenance field the asset declares;
 *   - after `approved` or `published` those same fields are frozen.
 *
 * They were byte-identical inside `artwork.pb.js` and `caption.pb.js`, where
 * the JSVM hid them from the coverage gate and jscpd could not see past the
 * surrounding hand-stamp blocks. TDD step 2.3 moved both lifecycles into libs,
 * which put the copies side by side and the duplication gate failed on them
 * immediately - the intended outcome, and the reason that gate exists.
 *
 * The parameter is the ASSET LIBRARY (`artwork_prompt_lib.js` or
 * `caption_lib.js`), never an asset name: nothing here branches on which type
 * it is serving, so a third asset type is a caller, not an edit. What stays
 * per-asset is what genuinely differs - artwork's image requirement and lease
 * claim, caption's generating-prompt restamp rule, and the two create bodies.
 */

/** The row as it was before this write, or null when it cannot be read. */
function originalOf(record) {
  try {
    return record.original()
  } catch (err) {
    return null
  }
}

/**
 * Re-raise a PocketBase ApiError untouched; wrap anything else so a raw JS
 * failure reaches the client as a 400 that names the stage it came from.
 */
function fail(prefix, err) {
  if (err && err.value) throw err
  throw new BadRequestError(prefix + err)
}

/** A status write may only follow the asset's own ladder. */
function assertStatusLadder(assetLib, from, to) {
  if (from && to && from !== to && !assetLib.nextStatusAllowed(from, to)) {
    throw new BadRequestError("illegal status transition " + from + " -> " + to)
  }
}

/** Every provenance field the asset declares must be present to approve. */
function assertProvenanceComplete(assetLib, record) {
  var row = {}
  var fields = assetLib.PROVENANCE_FIELDS
  for (var i = 0; i < fields.length; i++) {
    row[fields[i]] = record.get(fields[i])
  }
  var check = assetLib.provenanceComplete(row)
  if (!check.ok) {
    throw new BadRequestError(
      "provenance incomplete: " + check.missing.join(", ")
    )
  }
}

/**
 * Once a row is approved or published its provenance is history, so it may not
 * be edited. `from` is the STORED status, not the incoming one: an update that
 * moves approved -> published must still be judged against approved.
 */
function assertProvenanceFrozen(assetLib, existing, record, from) {
  if (from !== "approved" && from !== "published") return
  if (!existing) return
  var fields = assetLib.PROVENANCE_FIELDS
  for (var i = 0; i < fields.length; i++) {
    var name = fields[i]
    if (String(existing.get(name)) !== String(record.get(name))) {
      throw new BadRequestError("cannot edit provenance after approved")
    }
  }
}

/**
 * The try/catch every asset create shares. kindHooks.apply does the fill.
 * kindHooks.prefix names the stage when a raw error becomes a 400.
 */
function stampCreate(e, kindHooks) {
  try {
    kindHooks.apply(e)
  } catch (err) {
    fail(kindHooks.prefix, err)
  }
}

module.exports = {
  originalOf: originalOf,
  fail: fail,
  assertStatusLadder: assertStatusLadder,
  assertProvenanceComplete: assertProvenanceComplete,
  assertProvenanceFrozen: assertProvenanceFrozen,
  stampCreate: stampCreate,
}
