/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 02: daily reminder evaluation + task upsert.
 * Does not send FCM; delivery is reminders_deliver.pb.js.
 */

function asId(v) {
  if (!v) return ""
  if (typeof v === "string") return v
  if (v.id) return String(v.id)
  return ""
}

function todayUTC() {
  var d = new Date()
  var y = d.getUTCFullYear()
  var m = String(d.getUTCMonth() + 1)
  if (m.length < 2) m = "0" + m
  var day = String(d.getUTCDate())
  if (day.length < 2) day = "0" + day
  return y + "-" + m + "-" + day
}

function loadAll(app, name) {
  try {
    return app.findAllRecords(name)
  } catch (err) {
    return []
  }
}

function recordToPlainDoc(rec) {
  return {
    id: rec.id,
    kind: rec.get("kind"),
    expires_on: rec.get("expires_on") ? String(rec.get("expires_on")).slice(0, 10) : "",
    watch_rule: rec.get("watch_rule"),
    last_confirmed_on: rec.get("last_confirmed_on")
      ? String(rec.get("last_confirmed_on")).slice(0, 10)
      : "",
    traveler: asId(rec.get("traveler")),
    traveler_id: asId(rec.get("traveler")),
    scope: asId(rec.get("scope")),
    scope_id: asId(rec.get("scope")),
    label: rec.get("label"),
  }
}

function recordToPlainTraveler(rec) {
  return {
    id: rec.id,
    user: asId(rec.get("user")),
    scope: asId(rec.get("scope")),
  }
}

/**
 * Trip-triggered prompts for the Escape sailing (and any trip with start/end).
 * Deadlines are data here until enrichment owns them.
 */
function buildTripPrompts(trip) {
  var start = trip.get("start") ? String(trip.get("start")).slice(0, 10) : ""
  var end = trip.get("end") ? String(trip.get("end")).slice(0, 10) : ""
  if (!start) return []
  var id = trip.id
  var scope = asId(trip.get("scope"))
  // Escape-oriented defaults from Brief 02 §2
  return [
    {
      concern_key: "trip:" + id + ":final_payment",
      deadline: "2026-07-15",
      remediation_days: 0,
      buffer_days: 0,
      title: "Final cruise payment",
      module: "timeline",
      scope_id: scope,
    },
    {
      concern_key: "trip:" + id + ":dining_window",
      deadline: "2026-05-29",
      remediation_days: 0,
      buffer_days: 0,
      title: "Specialty dining reservations open",
      module: "timeline",
      scope_id: scope,
    },
    {
      concern_key: "trip:" + id + ":excursion_window",
      deadline: "2026-05-29",
      remediation_days: 0,
      buffer_days: 0,
      title: "Shore excursion booking window",
      module: "timeline",
      scope_id: scope,
    },
    {
      concern_key: "trip:" + id + ":cash_order",
      deadline: start,
      remediation_days: 14,
      buffer_days: 3,
      title: "Order foreign cash",
      module: "budget",
      scope_id: scope,
    },
    {
      concern_key: "trip:" + id + ":card_notice",
      deadline: start,
      remediation_days: 0,
      buffer_days: 7,
      title: "Card travel notice",
      module: "timeline",
      scope_id: scope,
    },
    {
      concern_key: "trip:" + id + ":checkin",
      deadline: start,
      remediation_days: 0,
      buffer_days: 1,
      title: "Online check-in opens",
      module: "timeline",
      scope_id: scope,
    },
    {
      concern_key: "trip:" + id + ":passport_trip",
      deadline: end || start,
      remediation_days: 42,
      buffer_days: 14,
      title: "Passport validity for this sailing",
      module: "documents",
      scope_id: scope,
    },
  ]
}

function upsertTask(app, notice, systemUserId) {
  var col = app.findCollectionByNameOrId("tasks")
  var existing = null
  try {
    existing = app.findFirstRecordByFilter(
      "tasks",
      "concern_key = {:k}",
      { k: notice.concern_key }
    )
  } catch (err) {
    existing = null
  }

  var rec = existing || new Record(col)
  if (!existing) {
    rec.set("scope", notice.scope_id)
    rec.set("created_by", systemUserId || notice.scope_id)
  }
  rec.set("title", notice.title || "A document needs attention")
  rec.set("module", notice.module || "documents")
  rec.set("source", notice.source)
  rec.set("concern_key", notice.concern_key)
  rec.set("fire_date", notice.fire_date)
  rec.set("deadline", notice.deadline)
  rec.set("remediation_days", notice.remediation_days || 0)
  rec.set("buffer_days", notice.buffer_days || 0)
  rec.set("lead_days", notice.offset_days || notice.remediation_days || 0)
  rec.set("due_rule", "fire_date=" + notice.fire_date)
  if (notice.traveler_id) rec.set("traveler", notice.traveler_id)
  if (notice.document_id) rec.set("document", notice.document_id)
  if (notice.trip_id) rec.set("trip", notice.trip_id)

  var state = existing ? existing.get("state") : "open"
  if (state === "confirmed" || state === "dismissed") {
    // Do not reopen confirmed/dismissed unless fire_date moved earlier (renewal path clears confirm)
    return existing
  }
  rec.set("state", "due")
  rec.set("status", "open")

  // created_by required: use first owner of scope if no system user
  if (!asId(rec.get("created_by"))) {
    try {
      var scope = app.findRecordById("scopes", notice.scope_id)
      var owners = scope.get("owners") || []
      if (owners.length) rec.set("created_by", owners[0])
    } catch (err) {}
  }

  app.save(rec)
  return rec
}

function runEvaluation(app) {
  var lib = require(`${__hooks}/reminders_lib.cjs`)
  var docs = loadAll(app, "documents")
  var travelers = loadAll(app, "travelers")
  var trips = loadAll(app, "trips")

  var plainDocs = []
  for (var i = 0; i < docs.length; i++) plainDocs.push(recordToPlainDoc(docs[i]))
  var plainTrav = []
  for (var j = 0; j < travelers.length; j++) plainTrav.push(recordToPlainTraveler(travelers[j]))
  var plainTrips = []
  for (var k = 0; k < trips.length; k++) {
    var tr = trips[k]
    plainTrips.push({
      id: tr.id,
      scope: asId(tr.get("scope")),
      scope_id: asId(tr.get("scope")),
      prompts: buildTripPrompts(tr),
    })
  }

  var notices = lib.evaluate({
    today: todayUTC(),
    travelers: plainTrav,
    documents: plainDocs,
    trips: plainTrips,
  })

  var written = 0
  for (var n = 0; n < notices.length; n++) {
    var notice = notices[n]
    if (!notice.scope_id) continue
    try {
      upsertTask(app, notice, null)
      written++
    } catch (err) {
      console.log("reminders: upsert failed " + notice.concern_key + ": " + err)
    }
  }
  console.log(
    "reminders: evaluated " + notices.length + " notices, wrote/updated " + written
  )
  return { notices: notices.length, written: written }
}

// Daily 06:15 UTC
cronAdd("reminder-eval-daily", "15 6 * * *", () => {
  try {
    runEvaluation($app)
  } catch (err) {
    console.log("reminders: cron failed: " + err)
  }
})

// Manual trigger for tests / ops: POST not available without route;
// expose via onBootstrap log and export for other hooks.
onBootstrap((e) => {
  e.next()
  // no-op: cron registered at load
})
