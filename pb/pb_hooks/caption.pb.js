/// <reference path="../pb_data/types.d.ts" />
/**
 * Thin caption lifecycle hook (Brief 09).
 * Loads the library inside each callback. No file-level helpers:
 * the JSVM does not reliably close over them.
 */

onRecordCreateRequest((e) => {
  if (!e.collection || e.collection.name !== "captions") {
    e.next()
    return
  }
  var lib = require(`${__hooks}/caption_lib.js`)
  var catalog = require(`${__hooks}/catalog.js`)
  var voice = require(`${__hooks}/caption_voice_pack.js`)
  var resolve = require(`${__hooks}/pipeline/resolve.js`)
  var contextLib = require(`${__hooks}/pipeline/context.js`)
  var descriptors = require(`${__hooks}/pipeline/descriptors.js`)
  try {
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
    // The projection and the trip-wide envelope are the SAME code the
    // after-success engine runs (invariant I3). A second copy here is what let
    // the tool and the hook disagree about what a caption was derived from.
    var day = resolve.project(subject, spec)
    if (!day || !day.trip) {
      throw new BadRequestError("trip is required")
    }
    var context = contextLib.build(e.app, descriptor, spec, collection, subject, lib, day)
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
    if (err && err.value) throw err
    throw new BadRequestError("caption create: " + err)
  }
  e.next()
})

onRecordUpdateRequest((e) => {
  if (!e.collection || e.collection.name !== "captions") {
    e.next()
    return
  }
  var lib = require(`${__hooks}/caption_lib.js`)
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
    if (err && err.value) throw err
    throw new BadRequestError("caption update: " + err)
  }
  e.next()
})
