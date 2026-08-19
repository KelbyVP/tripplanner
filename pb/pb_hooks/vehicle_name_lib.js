/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure copy helpers for moving a trip vehicle label onto segments.
 * Tagged returns; never throws. 028 throws after reading the tags.
 */

function asText(val) {
  if (val == null) return ""
  return String(val).trim()
}

function asId(val) {
  if (!val) return ""
  if (typeof val === "string") return val
  if (val.id) return String(val.id)
  return ""
}

function fieldOf(row, name) {
  if (!row) return undefined
  if (typeof row.get === "function") {
    try {
      var got = row.get(name)
      if (got !== undefined && got !== null && got !== "") return got
    } catch (err) {}
  }
  if (name === "id" && row.id) return row.id
  return row[name]
}

function recipientsForTrip(segments, tripId) {
  var tid = asId(tripId)
  var list = segments || []
  var ofTrip = []
  for (var i = 0; i < list.length; i++) {
    var seg = list[i]
    if (asId(fieldOf(seg, "trip")) !== tid) continue
    ofTrip.push(seg)
  }
  var sails = []
  for (var j = 0; j < ofTrip.length; j++) {
    if (fieldOf(ofTrip[j], "kind") === "sail") sails.push(ofTrip[j])
  }
  if (sails.length > 0) return { ok: true, recipients: sails }
  if (ofTrip.length === 1) return { ok: true, recipients: ofTrip }
  if (ofTrip.length === 0) {
    return { ok: false, recipients: [], error: "no-segment" }
  }
  return { ok: false, recipients: [], error: "ambiguous" }
}

function applyCopy(ship, currentVehicleName) {
  var src = asText(ship)
  if (!src) return { action: "skip" }
  var dest = asText(currentVehicleName)
  if (!dest) return { action: "write", value: src }
  if (dest === src) return { action: "skip" }
  return { action: "error", error: "disagree" }
}

module.exports = {
  asText: asText,
  asId: asId,
  fieldOf: fieldOf,
  recipientsForTrip: recipientsForTrip,
  applyCopy: applyCopy,
}
