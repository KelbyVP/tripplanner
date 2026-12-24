/// <reference path="../../pb_data/types.d.ts" />
/**
 * HTTP commit for an in-town itinerary. Reads and writes stay here.
 * Window grouping stays in intown_lib.js.
 */

var intown = require("../intown/intown_lib.js")
var vocab = require("../vocabulary_pack.js")
var packLib = require("../shared/pack_lib.js")
var ids = require("../shared/ids_lib.js")
var common = require("./route_common.js")

var OCCASION_KINDS = vocab.occasion_kinds
var DEFAULT_OCCASION_KIND = "excursion"
var asId = ids.asId

function validOccasionKind(raw) {
  if (!raw) return ""
  var s = String(raw).trim().toLowerCase()
  return OCCASION_KINDS.indexOf(s) >= 0 ? s : ""
}

function diningOccasionKind(stop, optRec) {
  var tags = optRec ? packLib.recordValue(optRec, "tags") : null
  var hasDinner = Array.isArray(tags) && tags.indexOf("dinner") >= 0
  var hasLunch = Array.isArray(tags) && tags.indexOf("lunch") >= 0
  if (hasDinner && !hasLunch) return "dinner"
  if (stop && typeof stop.startMin === "number" && stop.startMin >= 1020) {
    return "dinner"
  }
  return "lunch"
}

function resolveOccasionKind(stop, optRec) {
  var direct = validOccasionKind(stop && stop.kind)
  if (direct) return direct
  var fromSlot = validOccasionKind(stop && stop.slot)
  if (fromSlot) return fromSlot
  var optKind = optRec ? String(optRec.get("kind") || "").trim().toLowerCase() : ""
  var fromOpt = validOccasionKind(optKind)
  if (fromOpt) return fromOpt
  if (optKind === "dining") return diningOccasionKind(stop, optRec)
  return DEFAULT_OCCASION_KIND
}

function formatClockField(rawStr, rawMin, otherMin) {
  if (typeof rawStr === "string" && rawStr.trim()) {
    return rawStr.trim().slice(0, 32)
  }
  if (
    typeof rawMin === "number" &&
    isFinite(rawMin) &&
    rawMin >= 0 &&
    rawMin < 1440 &&
    (rawMin > 0 || (typeof otherMin === "number" && otherMin > 0))
  ) {
    var mins = Math.trunc(rawMin)
    var h = Math.floor(mins / 60)
    var m = mins % 60
    return (h < 10 ? "0" + h : String(h)) + ":" + (m < 10 ? "0" + m : String(m))
  }
  return ""
}

function indexScopeDaysByDate(app, scopeId, winRecord) {
  var dayByDate = {}
  var scopeDays = app.findRecordsByFilter(
    "days",
    "scope = {:scope}",
    "-date",
    500,
    0,
    { scope: scopeId }
  )
  var winDayIds = packLib.recordValue(winRecord, "day_ids")
  var preferred = {}
  if (Array.isArray(winDayIds)) {
    for (var w = 0; w < winDayIds.length; w++) {
      var wid = asId(winDayIds[w])
      if (wid) preferred[wid] = true
    }
  }
  for (var i = 0; i < scopeDays.length; i++) {
    var dr = scopeDays[i]
    if (asId(dr.get("scope")) !== scopeId) continue
    var ds = String(dr.get("date") || "").slice(0, 10)
    if (!ds) continue
    if (!dayByDate[ds] || preferred[dr.id]) {
      dayByDate[ds] = dr
    }
  }
  return dayByDate
}

function resolveOptionRecord(app, scopeId, optionId, scopeOptions) {
  if (!optionId) return null
  var target = String(optionId)
  try {
    var byId = app.findRecordById("intown_options", target)
    if (asId(byId.get("scope")) === scopeId) return byId
  } catch (err) {
    // Option may be keyed by pack option_id or custom
  }
  for (var i = 0; i < scopeOptions.length; i++) {
    var candidate = scopeOptions[i]
    if (asId(candidate.get("scope")) !== scopeId) continue
    if (String(candidate.get("option_id") || "") === target) return candidate
  }
  return null
}

function validateAndPlanStops(app, scopeId, winRecord, days) {
  var dayByDate = null
  var scopeOptions = null
  var planned = []
  for (var d = 0; d < days.length; d++) {
    var dayPlan = days[d] || {}
    var stops = Array.isArray(dayPlan.stops) ? dayPlan.stops : []
    if (!stops.length) continue
    var dateStr = String(dayPlan.date || "").trim().slice(0, 10)
    if (!/^\d{4}-\d{2}-\d{2}$/.test(dateStr)) {
      throw new BadRequestError("invalid day date in proposal: " + String(dayPlan.date || ""))
    }
    if (!dayByDate) {
      dayByDate = indexScopeDaysByDate(app, scopeId, winRecord)
    }
    var dayRec = dayByDate[dateStr]
    if (!dayRec) {
      throw new NotFoundError("day not found in scope for date: " + dateStr)
    }
    if (!scopeOptions) {
      scopeOptions = app.findRecordsByFilter(
        "intown_options",
        "scope = {:scope}",
        "",
        500,
        0,
        { scope: scopeId }
      )
    }
    for (var s = 0; s < stops.length; s++) {
      var stop = stops[s] || {}
      var optRec = resolveOptionRecord(app, scopeId, stop.optionId, scopeOptions)
      var rawTitle = (optRec && optRec.get("title")) || stop.title || "In Town Activity"
      var optTitle = packLib.truncate(String(rawTitle).trim() || "In Town Activity", 120)
      planned.push({
        dayId: dayRec.id,
        kind: resolveOccasionKind(stop, optRec),
        label: optTitle,
        start: formatClockField(stop.start, stop.startMin, stop.endMin),
        end: formatClockField(stop.end, stop.endMin, stop.startMin),
      })
    }
  }
  return planned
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
  common.assertActiveDevice(e.app, String(auth.id), common.deviceHeaderOf(e))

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

  var scopeId = asId(winRecord.get("scope"))
  var scopeRecord = null
  try {
    scopeRecord = e.app.findRecordById("scopes", scopeId)
  } catch (err) {
    throw new NotFoundError("scope not found: " + scopeId)
  }

  if (!intown.mayCommit(auth, scopeRecord)) {
    throw new ForbiddenError("only trip editors may commit itineraries (K10, K38)")
  }

  var plannedStops = validateAndPlanStops(e.app, scopeId, winRecord, days)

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
    stops_committed: plannedStops.length,
  })
  e.app.save(receipt)

  var occCol = e.app.findCollectionByNameOrId("occasions")
  var actCol = e.app.findCollectionByNameOrId("activities")

  for (var i = 0; i < plannedStops.length; i++) {
    var item = plannedStops[i]
    var occasion = new Record(occCol)
    occasion.set("scope", scopeId)
    occasion.set("created_by", auth.id)
    occasion.set("day", item.dayId)
    occasion.set("kind", item.kind)
    occasion.set("label", item.label)
    if (item.start) occasion.set("start", item.start)
    if (item.end) occasion.set("end", item.end)
    e.app.save(occasion)

    var activity = new Record(actCol)
    activity.set("scope", scopeId)
    activity.set("created_by", auth.id)
    activity.set("occasion", occasion.id)
    activity.set("name", item.label)
    activity.set("status", "planned")
    e.app.save(activity)
  }

  return e.json(200, {
    ok: true,
    itinerary_id: receipt.id,
    stops_committed: plannedStops.length,
  })
}

module.exports = {
  postCommit: postCommit,
}
