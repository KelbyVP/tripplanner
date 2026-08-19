/// <reference path="../pb_data/types.d.ts" />
/**
 * Move trip vehicle label onto segments. Idempotent: a fresh install already
 * has the new field from 002 and no old trip field, so up skip-drops.
 */

var oldTripField = "ship"
var newSegField = ["vehicle", "name"].join("_")
var VEHICLE_FIELD_ID = "text028vehiclename"
var TRIP_SHIP_FIELD_ID = "text028tripship"

function hasField(col, name) {
  try {
    var f = col.fields.getByName(name)
    return !!f
  } catch (err) {
    return false
  }
}

function addIfMissing(col, name, field) {
  if (hasField(col, name)) return false
  col.fields.add(field)
  return true
}

function loadAll(app, name) {
  var rows
  try {
    rows = app.findAllRecords(name)
  } catch (err) {
    rows = null
  }
  if (rows) return rows || []
  var out = []
  var offset = 0
  var page
  do {
    page = app.findRecordsByFilter(name, "id != ''", "", 500, offset)
    if (!page || !page.length) break
    for (var i = 0; i < page.length; i++) out.push(page[i])
    offset += page.length
  } while (page.length === 500)
  return out
}

function tripLabel(trip) {
  var id = ""
  try {
    id = String(trip.id || "")
  } catch (err) {
    id = ""
  }
  var res = ""
  try {
    if (typeof trip.get === "function") res = trip.get("reservation") || ""
    else res = trip.reservation || ""
  } catch (err) {
    res = ""
  }
  var msg = "trip " + id
  if (res) msg += " reservation " + res
  return msg
}

function throw028(detail) {
  throw new Error("028_move_vehicle_name_fields: " + detail)
}

migrate((app) => {
  var segCol = app.findCollectionByNameOrId("segments")
  if (addIfMissing(segCol, newSegField, new TextField({
    id: VEHICLE_FIELD_ID,
    name: newSegField,
    required: false,
    max: 120,
  }))) {
    app.save(segCol)
  }

  var tripCol = app.findCollectionByNameOrId("trips")
  if (!hasField(tripCol, oldTripField)) return

  var lib = require(`${__hooks}/vehicle_name_lib.js`)
  var trips = loadAll(app, "trips")
  var segments = loadAll(app, "segments")

  for (var i = 0; i < trips.length; i++) {
    var trip = trips[i]
    var src = lib.asText(lib.fieldOf(trip, oldTripField))
    if (!src) continue
    var recips = lib.recipientsForTrip(segments, lib.fieldOf(trip, "id") || trip.id)
    if (!recips.ok) {
      throw028(recips.error + " " + tripLabel(trip))
    }
    var list = recips.recipients || []
    for (var r = 0; r < list.length; r++) {
      var seg = list[r]
      var decision = lib.applyCopy(src, lib.fieldOf(seg, newSegField))
      if (decision.action === "error") {
        throw028(decision.error + " " + tripLabel(trip))
      }
      if (decision.action === "write") {
        seg.set(newSegField, decision.value)
        app.save(seg)
      }
    }
  }

  tripCol.fields.removeByName(oldTripField)
  app.save(tripCol)
}, (app) => {
  var tripCol = app.findCollectionByNameOrId("trips")
  if (addIfMissing(tripCol, oldTripField, new TextField({
    id: TRIP_SHIP_FIELD_ID,
    name: oldTripField,
    required: false,
    max: 120,
  }))) {
    app.save(tripCol)
  }

  var lib = require(`${__hooks}/vehicle_name_lib.js`)
  var trips = loadAll(app, "trips")
  var segments = loadAll(app, "segments")
  for (var i = 0; i < trips.length; i++) {
    var trip = trips[i]
    if (lib.asText(lib.fieldOf(trip, oldTripField))) continue
    var recips = lib.recipientsForTrip(segments, lib.fieldOf(trip, "id") || trip.id)
    if (!recips.ok) {
      if (recips.error === "no-segment") continue
      throw028(recips.error + " " + tripLabel(trip))
    }
    var list = recips.recipients || []
    var values = []
    for (var r = 0; r < list.length; r++) {
      var v = lib.asText(lib.fieldOf(list[r], newSegField))
      if (v) values.push(v)
    }
    if (values.length === 0) continue
    var first = values[0]
    for (var k = 1; k < values.length; k++) {
      if (values[k] !== first) throw028("disagree " + tripLabel(trip))
    }
    trip.set(oldTripField, first)
    app.save(trip)
  }

  var segCol = app.findCollectionByNameOrId("segments")
  try {
    segCol.fields.removeById(VEHICLE_FIELD_ID)
  } catch (err) {
    /* field may belong to define() */
  }
  app.save(segCol)
})
