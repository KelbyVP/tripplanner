/// <reference path="../../pb_data/types.d.ts" />
/**
 * HTTP commit for an in-town itinerary. Reads and writes stay here.
 * Window grouping stays in intown_lib.js.
 */

var intown = require("../intown/intown_lib.js")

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

  var body = intown.requestBody(e)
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

  if (!intown.mayCommit(auth, scopeRecord)) {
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
  postCommit: postCommit,
}
