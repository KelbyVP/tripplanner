/// <reference path="../../pb_data/types.d.ts" />
/**
 * Artwork and caption create/update policy.
 * A .pb.js file runs in the JSVM, so node --test cannot measure it.
 */

function wrap(prefix, err) {
  if (err && err.value) throw err
  throw new BadRequestError(prefix + err)
}

function createArtwork(e) {
  var lib = require("../artwork_prompt_lib.js")
  var catalog = require("../catalog.js")
  var pack = require("../artwork_style_pack.js")
  var engine = require("./engine.js")
  var artworkDesc = require("./artwork.js")
  try {
    var collection = String(e.record.get("subject_collection") || "")
    var spec =
      (catalog.ARTWORK_OF || {})[collection] || (catalog.TRYON_OF || {})[collection]
    var merged = {
      subject_collection: collection,
      subject_id: e.record.get("subject_id"),
      role: e.record.get("role"),
      prompt_override: e.record.get("prompt_override"),
      attempt: e.record.get("attempt"),
      source_media: e.record.get("source_media"),
      input_sha256: e.record.get("input_sha256"),
    }
    var subjectId = String(e.record.get("subject_id") || "")
    if (subjectId && spec) {
      var subject
      try {
        subject = e.app.findRecordById(collection, subjectId)
      } catch (lookupErr) {
        throw new BadRequestError(
          "artwork create: subject not found: " + collection + "/" + subjectId
        )
      }
      lib.copySubjectFacts(merged, subject, spec)
      if (collection === "occasions") {
        merged.id = lib.getUniqueID(subject)
        var dayRef = typeof subject.get === "function" ? subject.get("day") : subject.day
        var dayId = dayRef && dayRef.id ? String(dayRef.id) : String(dayRef || "")
        if (dayId) {
          try {
            var day = e.app.findRecordById("days", dayId)
            lib.enrichOccasionFromDay(merged, day)
          } catch (dayErr) {
            // Occasion can still enqueue; prompt just omits the port.
          }
        }
      }
      var tripRef = typeof subject.get === "function" ? subject.get("trip") : subject.trip
      if (tripRef) {
        try {
          var tripId = tripRef.id ? tripRef.id : String(tripRef)
          var trip = e.app.findRecordById("trips", tripId)
          merged.trip_start = String(trip.get("start") || "")
        } catch (tripErr) {
          merged.trip_start = ""
        }
      }
    }
    var styleName = spec && spec.style
    var style = styleName && pack.styles ? pack.styles[styleName] : null
    if (spec && !style) {
      throw new BadRequestError(
        "artwork create: unknown style " + (styleName || "(missing)")
      )
    }
    var context = engine.resolveContext(artworkDesc, collection, merged)
    var filled = lib.fillArtworkCreate(merged, spec, style, context)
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
    e.record.set("source_media", filled.source_media)
    e.record.set("input_sha256", filled.input_sha256)
    var workerOnly = lib.WORKER_ONLY_FIELDS
    for (var w = 0; w < workerOnly.length; w++) {
      e.record.set(workerOnly[w], workerOnly[w] === "width" || workerOnly[w] === "height" ? 0 : "")
    }
  } catch (err) {
    wrap("artwork create: ", err)
  }
}

function updateArtwork(e) {
  var lib = require("../artwork_prompt_lib.js")
  try {
    var existing = null
    try {
      existing = e.record.original()
    } catch (err) {
      existing = null
    }
    var from = existing ? String(existing.get("status") || "") : ""
    var to = String(e.record.get("status") || "")
    if (from && to && from !== to && !lib.nextStatusAllowed(from, to)) {
      throw new BadRequestError("illegal status transition " + from + " -> " + to)
    }
    if (to === "generating" && existing) {
      var claim = lib.leaseClaimAllowed(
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
      if (!lib.imagePresent({ image: e.record.get("image") })) {
        throw new BadRequestError("image is empty")
      }
    }
    if (to === "approved") {
      var row = {}
      var prov = lib.PROVENANCE_FIELDS
      for (var p = 0; p < prov.length; p++) {
        row[prov[p]] = e.record.get(prov[p])
      }
      var check = lib.provenanceComplete(row)
      if (!check.ok) {
        throw new BadRequestError(
          "provenance incomplete: " + check.missing.join(", ")
        )
      }
    }
    if (existing) {
      var identity = lib.SUBJECT_IDENTITY_FIELDS
      for (var s = 0; s < identity.length; s++) {
        var idName = identity[s]
        if (String(existing.get(idName) || "") !== String(e.record.get(idName) || "")) {
          throw new BadRequestError("cannot edit " + idName + " after create")
        }
      }
    }
    var frozen = from === "approved" || from === "published"
    if (frozen && existing) {
      var fields = lib.PROVENANCE_FIELDS
      for (var i = 0; i < fields.length; i++) {
        var name = fields[i]
        if (String(existing.get(name)) !== String(e.record.get(name))) {
          throw new BadRequestError("cannot edit provenance after approved")
        }
      }
    }
  } catch (err) {
    wrap("artwork update: ", err)
  }
}

function createCaption(e) {
  var lib = require("../caption_lib.js")
  var catalog = require("../catalog.js")
  var helper = require("./enqueue.js")
  var voice = require("../caption_voice_pack.js")
  var engine = require("./engine.js")
  var captionDesc = require("./caption.js")
  try {
    if (captionDesc.collection !== "captions" || typeof engine.resolveContext !== "function") {
      throw new BadRequestError("caption pipeline descriptor missing")
    }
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
    var day = helper.dayPlain(subject)
    if (!day || !day.trip) {
      throw new BadRequestError("trip is required")
    }
    var context = helper.buildContext(e.app, day, lib)
    var merged = {
      subject_collection: collection,
      subject_id: subjectId,
      role: e.record.get("role"),
      date: day.date,
      kind: day.kind,
      place_name: day.place_name,
      country: day.country,
      currency: day.currency,
      segment_time_offset_min: day.segment_time_offset_min,
      prompt_override: e.record.get("prompt_override"),
      hold: String(e.record.get("review_note") || "") === "hold",
      attempt: e.record.get("attempt"),
    }
    var filled = lib.fillCaptionCreate(merged, spec, voice, context, [])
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
  } catch (err) {
    wrap("caption create: ", err)
  }
}

function updateCaption(e) {
  var lib = require("../caption_lib.js")
  try {
    var existing = null
    try {
      existing = e.record.original()
    } catch (err) {
      existing = null
    }
    var from = existing ? String(existing.get("status") || "") : ""
    var to = String(e.record.get("status") || "")
    if (from && to && from !== to && !lib.nextStatusAllowed(from, to)) {
      throw new BadRequestError("illegal status transition " + from + " -> " + to)
    }
    if (to === "approved") {
      var row = {}
      var prov = lib.PROVENANCE_FIELDS
      for (var p = 0; p < prov.length; p++) {
        row[prov[p]] = e.record.get(prov[p])
      }
      var check = lib.provenanceComplete(row)
      if (!check.ok) {
        throw new BadRequestError(
          "provenance incomplete: " + check.missing.join(", ")
        )
      }
      if (!e.record.get("text")) {
        throw new BadRequestError("text is empty")
      }
    }
    var frozen = from === "approved" || from === "published"
    if (frozen && existing) {
      var fields = lib.PROVENANCE_FIELDS
      for (var i = 0; i < fields.length; i++) {
        var name = fields[i]
        if (String(existing.get(name)) !== String(e.record.get(name))) {
          throw new BadRequestError("cannot edit provenance after approved")
        }
      }
    }
    if (from === "generating" && existing) {
      if (String(existing.get("prompt") || "") !== String(e.record.get("prompt") || "")) {
        var oldHash = String(existing.get("facts_hash") || "")
        var newHash = String(e.record.get("facts_hash") || "")
        if (oldHash === newHash) {
          throw new BadRequestError("cannot edit prompt while generating")
        }
      }
    }
  } catch (err) {
    wrap("caption update: ", err)
  }
}

function runHook(e, event, collection) {
  if (!e || !e.collection || e.collection.name !== collection) return
  if (collection === "artworks") {
    if (event === "create") createArtwork(e)
    else if (event === "update") updateArtwork(e)
    return
  }
  if (collection === "captions") {
    if (event === "create") createCaption(e)
    else if (event === "update") updateCaption(e)
  }
}

module.exports = {
  runHook: runHook,
}
