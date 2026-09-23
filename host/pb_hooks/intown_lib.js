/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 20: In Town host library for window grouping, rebuild, and commit authorization.
 */

var intownPack = require("./intown_pack.js")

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

function rebuildInTownWindows(app, dayRecord) {
  if (!dayRecord) return
  var scopeId = dayRecord.get("scope")
  if (!scopeId) return

  try {
    var daysCol = app.findCollectionByNameOrId("days")
    var days = app.findRecordsByFilter("days", "scope = {:scope}", "-date", 100, 0, { scope: scopeId })

    var dayList = []
    for (var i = 0; i < days.length; i++) {
      var r = days[i]
      dayList.push({
        id: r.id,
        date: r.get("date"),
        place_name: r.get("place_name"),
        country: r.get("country"),
        is_moving: r.get("is_moving"),
        spends_local_cash: r.get("spends_local_cash"),
      })
    }

    var author = ""
    if (dayRecord) {
      try {
        author = String(dayRecord.get("created_by") || "")
      } catch (e) {}
    }
    if (!author) {
      try {
        var scopeRec = app.findRecordById("scopes", scopeId)
        var owners = scopeRec.get("owners") || []
        if (owners.length > 0) author = String(owners[0])
      } catch (e) {}
    }

    var groups = groupWindows(dayList)
    var windowsCol = app.findCollectionByNameOrId("intown_windows")

    for (var g = 0; g < groups.length; g++) {
      var grp = groups[g]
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
  } catch (err) {
    // Rebuild must not throw on legal ashore save (K23)
  }
}

function mayCommit(auth, scopeRecord) {
  if (!auth || !scopeRecord) return false
  var authId = auth.id
  if (!authId) return false

  var editors = scopeRecord.get("editors") || []
  var owners = scopeRecord.get("owners") || []

  // Check if authId is an editor or owner
  if (Array.isArray(editors) && editors.indexOf(authId) !== -1) return true
  if (Array.isArray(owners) && owners.indexOf(authId) !== -1) return true

  return false
}

function requestBody(e) {
  if (!e) return {}
  if (typeof e.requestInfo === "function") {
    var info = e.requestInfo()
    if (info && info.body) return info.body
  }
  return e.body || {}
}

function postCommit(e) {
  var auth = e && e.auth
  if (!auth || !auth.id) {
    throw new UnauthorizedError("authentication required")
  }

  var collection = typeof auth.collection === "function" ? auth.collection() : null
  var colName = collection ? String(collection.name) : "users"
  if (colName !== "users") {
    throw new ForbiddenError("service accounts cannot commit itineraries")
  }

  var body = requestBody(e)
  var windowId = body.window
  var days = body.days

  if (!windowId || !Array.isArray(days)) {
    throw new BadRequestError("invalid proposal: window and days array required")
  }

  var winRecord = null
  try {
    winRecord = e.app.findRecordById("intown_windows", windowId)
  } catch (err) {
    throw new NotFoundError("window not found: " + windowId)
  }

  var scopeId = winRecord.get("scope")
  var scopeRecord = null
  try {
    scopeRecord = e.app.findRecordById("scopes", scopeId)
  } catch (err) {
    throw new NotFoundError("scope not found: " + scopeId)
  }

  if (!mayCommit(auth, scopeRecord)) {
    throw new ForbiddenError("only trip editors may commit itineraries (K10, K38)")
  }

  var stopsCount = 0
  for (var d = 0; d < days.length; d++) {
    stopsCount += (days[d].stops || []).length
  }

  // Create itinerary receipt row
  var itinCol = e.app.findCollectionByNameOrId("intown_itineraries")
  var receipt = new Record(itinCol)
  var nowIso = new Date().toISOString()
  receipt.set("scope", scopeId)
  receipt.set("created_by", auth.id)
  receipt.set("window", windowId)
  receipt.set("accepted_at", nowIso)
  receipt.set("committed_by", auth.id)
  receipt.set("is_split", !!body.split)
  receipt.set("total_score", Number(body.total_score) || 0)
  receipt.set("proposal", body)
  receipt.set("status", "accepted")
  e.app.save(receipt)

  receipt.set("receipt", {
    itinerary_id: receipt.id,
    window: windowId,
    committed_by: auth.id,
    accepted_at: nowIso,
    stops_committed: stopsCount,
  })
  e.app.save(receipt)

  var committedCount = 0
  var occCol = e.app.findCollectionByNameOrId("occasions")
  var actCol = e.app.findCollectionByNameOrId("activities")

  for (var d = 0; d < days.length; d++) {
    var dayPlan = days[d]
    var dateStr = String(dayPlan.date || "").slice(0, 10)
    var stops = dayPlan.stops || []

    for (var s = 0; s < stops.length; s++) {
      var stop = stops[s]
      var optTitle = "In Town Activity"
      try {
        var optRec = e.app.findRecordById("intown_options", stop.optionId)
        optTitle = optRec.get("title") || optTitle
      } catch (err) {
        // Option may be pack-level ID or custom
      }

      var occasion = new Record(occCol)
      occasion.set("scope", scopeId)
      occasion.set("created_by", auth.id)
      occasion.set("date", dateStr)
      occasion.set("title", optTitle)
      occasion.set("status", "planned")
      e.app.save(occasion)

      var activity = new Record(actCol)
      activity.set("scope", scopeId)
      activity.set("created_by", auth.id)
      activity.set("occasion", occasion.id)
      activity.set("title", optTitle)
      activity.set("party", stop.party || [])
      activity.set("status", "planned")
      e.app.save(activity)

      committedCount++
    }
  }

  return e.json(200, {
    ok: true,
    itinerary_id: receipt.id,
    stops_committed: committedCount,
  })
}

module.exports = {
  groupWindows: groupWindows,
  rebuildInTownWindows: rebuildInTownWindows,
  mayCommit: mayCommit,
  postCommit: postCommit,
}

