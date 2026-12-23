/// <reference path="../../pb_data/types.d.ts" />
/**
 * Brief 20: In Town host library for window grouping, rebuild, and commit authorization.
 */

var intownPack = require("../intown_pack.js")
var scopeLib = require("../shared/scope_lib.js")
var dayKindLib = require("../shared/day_kind_lib.js")

function windowKey(placeName, country, firstDate, lastDate) {
  return (
    String(placeName || "").trim() +
    "\n" +
    String(country || "").trim() +
    "\n" +
    String(firstDate || "").slice(0, 10) +
    "\n" +
    String(lastDate || "").slice(0, 10)
  )
}

function groupWindows(days) {
  if (!days || !days.length) return []

  // Sort days by date, then id. Same-day rows at two places must not
  // trade order between runs; id is the tie the schema guarantees.
  var sorted = days.slice().sort(function (a, b) {
    var da = (a.date || "").slice(0, 10)
    var db = (b.date || "").slice(0, 10)
    if (da < db) return -1
    if (da > db) return 1
    var ia = a.id || ""
    var ib = b.id || ""
    return ia < ib ? -1 : ia > ib ? 1 : 0
  })

  var windows = []
  var current = null

  for (var i = 0; i < sorted.length; i++) {
    var d = sorted[i]
    var place = (d.place_name || "").trim()
    var country = (d.country || "").trim()
    var isMoving = !!d.is_moving
    var spendsCash = d.spends_local_cash != null ? !!d.spends_local_cash : true

    var eligible = !isMoving && spendsCash && place.length > 0

    if (eligible) {
      if (!current) {
        current = {
          place_name: place,
          country: country,
          first_date: (d.date || "").slice(0, 10),
          last_date: (d.date || "").slice(0, 10),
          day_ids: [d.id],
        }
      } else if (current.place_name === place && current.country === country) {
        current.last_date = (d.date || "").slice(0, 10)
        current.day_ids.push(d.id)
      } else {
        windows.push(current)
        current = {
          place_name: place,
          country: country,
          first_date: (d.date || "").slice(0, 10),
          last_date: (d.date || "").slice(0, 10),
          day_ids: [d.id],
        }
      }
    } else {
      if (current) {
        windows.push(current)
        current = null
      }
    }
  }

  if (current) {
    windows.push(current)
  }

  return windows
}

function deleteDependentRows(app, collection, scopeId, windowId) {
  var rows = app.findRecordsByFilter(
    collection,
    "scope = {:scope} && window = {:w}",
    "",
    500,
    0,
    { scope: scopeId, w: windowId }
  )
  for (var i = 0; i < rows.length; i++) {
    if (scopeLib.asId(rows[i].get("window")) === windowId) {
      app.delete(rows[i])
    }
  }
}

function hasCommittedItinerary(app, scopeId, windowId) {
  var receipts = app.findRecordsByFilter(
    "intown_itineraries",
    "scope = {:scope} && window = {:w}",
    "",
    50,
    0,
    { scope: scopeId, w: windowId }
  )
  for (var i = 0; i < receipts.length; i++) {
    if (scopeLib.asId(receipts[i].get("window")) === windowId) return true
  }
  return false
}

function removeStaleTripWindows(app, scopeId, tripId, activeKeys) {
  if (!tripId || typeof app.delete !== "function") return
  var existingWins = app.findRecordsByFilter(
    "intown_windows",
    "scope = {:scope} && trip = {:trip}",
    "",
    500,
    0,
    { scope: scopeId, trip: tripId }
  )
  for (var i = 0; i < existingWins.length; i++) {
    var w = existingWins[i]
    if (scopeLib.asId(w.get("scope")) !== scopeId) continue
    if (scopeLib.asId(w.get("trip")) !== tripId) continue
    var key = windowKey(
      w.get("place_name"),
      w.get("country"),
      w.get("first_date"),
      w.get("last_date")
    )
    if (activeKeys[key]) continue
    var wid = String(w.id || "")
    if (hasCommittedItinerary(app, scopeId, wid)) continue
    deleteDependentRows(app, "intown_votes", scopeId, wid)
    deleteDependentRows(app, "intown_options", scopeId, wid)
    app.delete(w)
  }
}

function rebuildInTownWindows(app, dayRecord) {
  if (!dayRecord) return
  var scopeId = scopeLib.asId(dayRecord.get("scope"))
  if (!scopeId) return

  try {
    app.findCollectionByNameOrId("days")
    var tripId = ""
    try {
      tripId = scopeLib.asId(dayRecord.get("trip"))
    } catch (e) {
      tripId = ""
    }
    var filter = tripId ? "scope = {:scope} && trip = {:trip}" : "scope = {:scope}"
    var params = tripId ? { scope: scopeId, trip: tripId } : { scope: scopeId }
    var days = app.findRecordsByFilter("days", filter, "date", 500, 0, params)

    var dayList = []
    for (var i = 0; i < days.length; i++) {
      var r = days[i]
      if (tripId && scopeLib.asId(r.get("trip")) !== tripId) continue
      var kind = r.get("kind")
      dayList.push({
        id: r.id,
        date: r.get("date"),
        place_name: r.get("place_name"),
        country: r.get("country"),
        is_moving: dayKindLib.isMoving(kind),
        spends_local_cash: dayKindLib.spendsLocalCash(kind),
      })
    }

    var author = ""
    try {
      author = scopeLib.asId(dayRecord.get("created_by"))
    } catch (e) {}
    if (!author) {
      try {
        var scopeRec = app.findRecordById("scopes", scopeId)
        var owners = scopeLib.asIdList(scopeRec.get("owners"))
        if (owners.length > 0) author = owners[0]
      } catch (e) {}
    }

    var groups = groupWindows(dayList)
    var activeKeys = {}
    var windowsCol = app.findCollectionByNameOrId("intown_windows")

    for (var g = 0; g < groups.length; g++) {
      var grp = groups[g]
      activeKeys[windowKey(grp.place_name, grp.country, grp.first_date, grp.last_date)] = true
      var existing = null
      try {
        existing = app.findFirstRecordByFilter(
          "intown_windows",
          "scope = {:scope} && place_name = {:place} && country = {:country} && first_date = {:first} && last_date = {:last}",
          {
            scope: scopeId,
            place: grp.place_name,
            country: grp.country,
            first: grp.first_date,
            last: grp.last_date,
          }
        )
      } catch (e) {
        existing = null
      }

      var winRecord = existing || new Record(windowsCol)
      winRecord.set("scope", scopeId)
      if (!existing && author) {
        winRecord.set("created_by", author)
      }
      if (tripId) {
        winRecord.set("trip", tripId)
      }
      winRecord.set("place_name", grp.place_name)
      winRecord.set("country", grp.country)
      winRecord.set("first_date", grp.first_date)
      winRecord.set("last_date", grp.last_date)
      winRecord.set("day_ids", grp.day_ids)
      app.save(winRecord)

      // Seed candidate options from pack if window is new
      if (!existing) {
        var optionsCol = app.findCollectionByNameOrId("intown_options")
        var packOpts = intownPack.getOptionsForPlace(grp.country, grp.place_name)
        for (var o = 0; o < packOpts.length; o++) {
          var po = packOpts[o]
          var optRecord = new Record(optionsCol)
          optRecord.set("scope", scopeId)
          if (author) {
            optRecord.set("created_by", author)
          }
          optRecord.set("window", winRecord.id)
          optRecord.set("option_id", po.option_id)
          optRecord.set("title", po.title)
          optRecord.set("kind", po.kind)
          optRecord.set("lat", po.lat)
          optRecord.set("lon", po.lon)
          optRecord.set("duration_min", po.duration_min)
          optRecord.set("tags", po.tags)
          optRecord.set("hours_open", po.hours_open)
          optRecord.set("hours_close", po.hours_close)
          optRecord.set("activity_level", po.activity_level || "moderate")
          optRecord.set("reason", po.reason)
          app.save(optRecord)
        }
      }
    }

    removeStaleTripWindows(app, scopeId, tripId, activeKeys)
  } catch (err) {
    // Rebuild must not throw on legal ashore save (K23)
  }
}

function mayCommit(auth, scopeRecord) {
  if (!auth || !scopeRecord) return false
  var authId = String(auth.id || "").trim()
  if (!authId) return false

  var editors = scopeLib.asIdList(scopeRecord.get("editors"))
  var owners = scopeLib.asIdList(scopeRecord.get("owners"))

  if (editors.indexOf(authId) !== -1) return true
  if (owners.indexOf(authId) !== -1) return true

  return false
}

function requestBody(e) {
  var body = scopeLib.requestBody(e)
  if (body) return body
  return (e && e.body) || {}
}

function postCommit(e) {
  return require("../routes/intown_route_lib.js").postCommit(e)
}

module.exports = {
  groupWindows: groupWindows,
  rebuildInTownWindows: rebuildInTownWindows,
  mayCommit: mayCommit,
  postCommit: postCommit,
  requestBody: requestBody,
}
