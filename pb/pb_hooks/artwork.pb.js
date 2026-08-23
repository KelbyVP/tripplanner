/// <reference path="../pb_data/types.d.ts" />
/**
 * Thin artwork lifecycle hook (Brief 08).
 * Loads the library inside each callback. No file-level helpers:
 * the JSVM does not reliably close over them.
 */

onRecordCreateRequest((e) => {
  if (!e.collection || e.collection.name !== "artworks") {
    e.next()
    return
  }
  var lib = require(`${__hooks}/artwork_prompt_lib.js`)
  var catalog = require(`${__hooks}/catalog.js`)
  var pack = require(`${__hooks}/artwork_style_pack.js`)
  var engine = require(`${__hooks}/pipeline/enqueue.js`)
  var contextLib = require(`${__hooks}/pipeline/context.js`)
  var descriptors = require(`${__hooks}/pipeline/descriptors.js`)
  try {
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
      try {
        subject = e.app.findRecordById(collection, subjectId)
      } catch (lookupErr) {
        throw new BadRequestError(
          "artwork create: subject not found: " + collection + "/" + subjectId
        )
      }
      // Facts, the unique id, the context field, and the parent merge all come
      // from the catalog row. This hook used to branch on `occasions` for the
      // last three; that branch is ARTWORK_OF data now (invariant I3), so a new
      // subject type is a table row and never an edit here.
      engine.buildFacts(
        e.app,
        descriptor,
        collection,
        subject,
        { promptLib: lib, catalog: catalog },
        merged
      )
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
    var context = contextLib.build(
      e.app,
      descriptor,
      spec,
      collection,
      subject,
      lib,
      merged
    )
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
    var workerOnly = lib.WORKER_ONLY_FIELDS
    for (var w = 0; w < workerOnly.length; w++) {
      e.record.set(workerOnly[w], workerOnly[w] === "width" || workerOnly[w] === "height" ? 0 : "")
    }
  } catch (err) {
    if (err && err.value) throw err
    throw new BadRequestError("artwork create: " + err)
  }
  e.next()
})

onRecordUpdateRequest((e) => {
  if (!e.collection || e.collection.name !== "artworks") {
    e.next()
    return
  }
  var lib = require(`${__hooks}/artwork_prompt_lib.js`)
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
    if (err && err.value) throw err
    throw new BadRequestError("artwork update: " + err)
  }
  e.next()
})
