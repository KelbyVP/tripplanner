/**
 * The caption request-path lifecycle (Brief 09), as a library.
 *
 * The mirror of artwork_lifecycle_lib.js, and here for the same reason (TDD
 * step 2.3, gap C9): 136 executable lines of status ladder, provenance freeze,
 * generating-prompt guard and the create-request hand-stamp sat inside
 * `caption.pb.js`, where the JSVM hides them from the coverage gate.
 *
 * Mirror, not twin. The two create bodies are genuinely different work -
 * artwork fills from a style pack and a stop key, a caption fills from a voice
 * pack, a day key and the K23 trip-wide envelope - and what they DO share
 * (projection, context, coalescing) they already share through `pipeline/`.
 * See CLAUDE.md: the two descriptor tables stay separate, one engine reads
 * both.
 */

var captionLib = require("./caption_lib.js")
var catalog = require("../catalog.js")
var voicePack = require("../caption_voice_pack.js")
var resolve = require("../pipeline/resolve.js")
var contextLib = require("../pipeline/context.js")
var descriptors = require("../pipeline/descriptors.js")
var shared = require("./asset_lifecycle_lib.js")

/**
 * Fill a `captions` create. The projection and the trip-wide envelope are the
 * SAME code the after-success engine runs (invariant I3). A second copy here
 * is what let the tool and the hook disagree about what a caption was derived
 * from.
 */
function stampCreate(e) {
  shared.stampCreate(e, {
    prefix: "caption create: ",
    apply: applyCaptionCreate,
  })
}

function applyCaptionCreate(e) {
    var descriptor = descriptors.CAPTION_DESCRIPTOR
    var collection = String(e.record.get("subject_collection") || "")
    var spec = (catalog.CAPTION_OF || {})[collection]
    if (!spec) {
      throw new BadRequestError("subject_collection is not a key of CAPTION_OF")
    }
    var subjectId = String(e.record.get("subject_id") || "")
    if (!subjectId) {
      throw new BadRequestError("subject_id is empty")
    }
    var subject
    try {
      subject = e.app.findRecordById(collection, subjectId)
    } catch (lookupErr) {
      throw new BadRequestError("caption create: subject not found")
    }
    var day = resolve.project(subject, spec)
    if (!day || !day.trip) {
      throw new BadRequestError("trip is required")
    }
    var context = contextLib.build(
      e.app,
      descriptor,
      spec,
      collection,
      subject,
      captionLib,
      day
    )
    var merged = resolve.copyFacts(
      {
        subject_collection: collection,
        subject_id: subjectId,
        role: e.record.get("role"),
        prompt_override: e.record.get("prompt_override"),
        hold: String(e.record.get("review_note") || "") === "hold",
        attempt: e.record.get("attempt"),
      },
      day,
      spec
    )
    var filled = captionLib.fillCaptionCreate(merged, spec, voicePack, context, [])
    if (!filled.ok) {
      throw new BadRequestError(
        "caption create: " + (filled.errors || []).join(", ")
      )
    }
    e.record.set("trip", day.trip)
    e.record.set("subject_key", filled.subject_key)
    e.record.set("status", filled.status)
    e.record.set("facts_json", JSON.stringify(context))
    e.record.set("facts_hash", filled.facts_hash || context.facts_hash)
    e.record.set("prompt", filled.prompt)
    e.record.set("prompt_source", filled.prompt_source)
    e.record.set("prompt_hash", filled.prompt_hash)
    e.record.set("prompt_version", filled.prompt_version)
    e.record.set("voice_version", filled.voice_version)
    e.record.set("provider_id", filled.provider_id)
    e.record.set("model_id", filled.model_id)
    e.record.set("seed", filled.seed)
    e.record.set("attempt", filled.attempt)
    e.record.set("params_json", filled.params_json)
    if (filled.text) {
      e.record.set("text", filled.text)
      e.record.set("text_raw", filled.text_raw)
      e.record.set("text_hash", filled.text_hash)
    }
}

/**
 * Guard a `captions` update. The status ladder, the provenance completeness
 * gate and the post-approval freeze are the shared rules, run over caption's
 * own field list. What is caption's alone stays here: an approved caption must
 * carry text, and a prompt may only move under a worker's feet when the facts
 * moved with it (K25/K26 restamp).
 */
function assertUpdate(e) {
  try {
    var existing = shared.originalOf(e.record)
    var from = existing ? String(existing.get("status") || "") : ""
    var to = String(e.record.get("status") || "")
    shared.assertStatusLadder(captionLib, from, to)
    if (to === "approved") {
      shared.assertProvenanceComplete(captionLib, e.record)
      if (!e.record.get("text")) {
        throw new BadRequestError("text is empty")
      }
    }
    shared.assertProvenanceFrozen(captionLib, existing, e.record, from)
    if (from === "generating" && existing) {
      if (
        String(existing.get("prompt") || "") !== String(e.record.get("prompt") || "")
      ) {
        var oldHash = String(existing.get("facts_hash") || "")
        var newHash = String(e.record.get("facts_hash") || "")
        if (oldHash === newHash) {
          throw new BadRequestError("cannot edit prompt while generating")
        }
      }
    }
  } catch (err) {
    shared.fail("caption update: ", err)
  }
}

module.exports = {
  stampCreate: stampCreate,
  assertUpdate: assertUpdate,
}
