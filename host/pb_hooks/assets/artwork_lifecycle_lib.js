/**
 * The artwork request-path lifecycle (Brief 08), as a library.
 *
 * WHY THIS FILE EXISTS (TDD step 2.3, gap C9)
 * -------------------------------------------
 * These two bodies used to sit inside `artwork.pb.js`. PocketBase runs a
 * `.pb.js` in its own JSVM, so `node --test --experimental-test-coverage`
 * cannot see a line of it: 172 executable lines of status transitions, lease
 * claims, provenance freezes and the create-request hand-stamp were reported
 * by nothing while the gate printed 99.6% line coverage. Moved here they are
 * ordinary CommonJS, measured like every other lib, and `artwork.pb.js` is
 * left doing the one thing a wired half should do - registering.
 *
 * Nothing about the RULES changed in the move. Both functions take the hook
 * event, mutate `e.record`, and raise `BadRequestError` exactly where they did
 * before; the caller still owns `e.next()`.
 *
 * Requires are relative, not `${__hooks}/...`, so this module loads from a
 * plain unit test as well as from the JSVM - the same reason dispatch/ and
 * ashore_lib.js do it that way.
 */

var promptLib = require("./artwork_prompt_lib.js")
var catalog = require("../catalog.js")
var stylePack = require("../artwork_style_pack.js")
var engine = require("../pipeline/enqueue.js")
var contextLib = require("../pipeline/context.js")
var descriptors = require("../pipeline/descriptors.js")
var shared = require("./asset_lifecycle_lib.js")

/**
 * Read the subject row, or 400. A create that names a subject the collection
 * does not hold is a curation error, not an empty artwork.
 */
function findSubject(app, collection, subjectId) {
  try {
    return app.findRecordById(collection, subjectId)
  } catch (lookupErr) {
    throw new BadRequestError(
      "artwork create: subject not found: " + collection + "/" + subjectId
    )
  }
}

/** The trip's start date, for the prompt. A missing trip is not fatal here. */
function tripStartOf(app, subject) {
  var tripRef = typeof subject.get === "function" ? subject.get("trip") : subject.trip
  if (!tripRef) return null
  try {
    var tripId = tripRef.id ? tripRef.id : String(tripRef)
    return String(app.findRecordById("trips", tripId).get("start") || "")
  } catch (tripErr) {
    return ""
  }
}

/**
 * Fill an `artworks` create with everything the client may not choose: the
 * subject key, the prompt and its provenance, the seed, the attempt, and the
 * status. Every worker-only field is blanked, so a create cannot post itself
 * a rendered image.
 */
function stampCreate(e) {
  shared.stampCreate(e, {
    prefix: "artwork create: ",
    apply: applyArtworkCreate,
  })
}

function applyArtworkCreate(e) {
    var descriptor = descriptors.ARTWORK_DESCRIPTOR
    var collection = String(e.record.get("subject_collection") || "")
    var spec = (catalog.ARTWORK_OF || {})[collection]
    var merged = {
      subject_collection: collection,
      subject_id: e.record.get("subject_id"),
      role: e.record.get("role"),
      prompt_override: e.record.get("prompt_override"),
      attempt: e.record.get("attempt"),
    }
    var subject = null
    var subjectId = String(e.record.get("subject_id") || "")
    if (subjectId && spec) {
      subject = findSubject(e.app, collection, subjectId)
      // Facts, the unique id, the context field, and the parent merge all come
      // from the catalog row. This used to branch on `occasions` for the last
      // three; that branch is ARTWORK_OF data now (invariant I3), so a new
      // subject type is a table row and never an edit here.
      engine.buildFacts(
        e.app,
        descriptor,
        collection,
        subject,
        { promptLib: promptLib, catalog: catalog },
        merged
      )
      var tripStart = tripStartOf(e.app, subject)
      if (tripStart !== null) merged.trip_start = tripStart
    }
    var styleName = spec && spec.style
    var style = styleName && stylePack.styles ? stylePack.styles[styleName] : null
    if (spec && !style) {
      throw new BadRequestError(
        "artwork create: unknown style " + (styleName || "(missing)")
      )
    }
    var context = contextLib.build(
      e.app,
      descriptor,
      spec,
      collection,
      subject,
      promptLib,
      merged
    )
    var filled = promptLib.fillArtworkCreate(merged, spec, style, context)
    if (!filled.ok) {
      throw new BadRequestError(
        "artwork create: " + (filled.errors || []).join(", ")
      )
    }
    e.record.set("subject_key", filled.subject_key)
    if (filled.bundle_key) e.record.set("bundle_key", filled.bundle_key)
    e.record.set("prompt", filled.prompt)
    e.record.set("negative", filled.negative)
    e.record.set("prompt_source", filled.prompt_source)
    e.record.set("prompt_hash", filled.prompt_hash)
    e.record.set("prompt_version", filled.prompt_version)
    e.record.set("style_version", filled.style_version)
    e.record.set("seed", filled.seed)
    e.record.set("attempt", filled.attempt)
    e.record.set("status", filled.status)
    var workerOnly = promptLib.WORKER_ONLY_FIELDS
    for (var w = 0; w < workerOnly.length; w++) {
      e.record.set(
        workerOnly[w],
        workerOnly[w] === "width" || workerOnly[w] === "height" ? 0 : ""
      )
    }
}

/**
 * Guard an `artworks` update. The status ladder, the provenance completeness
 * gate and the post-approval freeze are the shared rules, run over artwork's
 * own field list. What is artwork's alone stays here: a rendered image must
 * exist before review, and a claim on `generating` must hold a live lease.
 */
function assertUpdate(e) {
  try {
    var existing = shared.originalOf(e.record)
    var from = existing ? String(existing.get("status") || "") : ""
    var to = String(e.record.get("status") || "")
    shared.assertStatusLadder(promptLib, from, to)
    if (to === "generating" && existing) {
      var claim = promptLib.leaseClaimAllowed(
        {
          status: from,
          lease_token: existing.get("lease_token"),
          lease_expires: existing.get("lease_expires"),
        },
        {
          status: to,
          lease_token: e.record.get("lease_token"),
        },
        new Date()
      )
      if (!claim.ok) {
        throw new BadRequestError(claim.error)
      }
    }
    if (to === "review" || to === "approved") {
      if (!promptLib.imagePresent({ image: e.record.get("image") })) {
        throw new BadRequestError("image is empty")
      }
    }
    if (to === "approved") {
      shared.assertProvenanceComplete(promptLib, e.record)
    }
    if (existing) {
      var identity = promptLib.SUBJECT_IDENTITY_FIELDS
      for (var s = 0; s < identity.length; s++) {
        var idName = identity[s]
        if (
          String(existing.get(idName) || "") !== String(e.record.get(idName) || "")
        ) {
          throw new BadRequestError("cannot edit " + idName + " after create")
        }
      }
    }
    shared.assertProvenanceFrozen(promptLib, existing, e.record, from)
  } catch (err) {
    shared.fail("artwork update: ", err)
  }
}

module.exports = {
  stampCreate: stampCreate,
  assertUpdate: assertUpdate,
}
