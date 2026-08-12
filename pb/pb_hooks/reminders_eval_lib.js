/// <reference path="../pb_data/types.d.ts" />
/**
 * Evaluation + task upsert (loaded via require inside cron callback).
 */

function loadUtil() {
  return require(`${__hooks}/reminders_util.js`)
}

function loadAll(app, name) {
  try {
    return app.findAllRecords(name)
  } catch (err) {
    return []
  }
}

function recordToPlainDoc(rec) {
  var u = loadUtil()
  return {
    id: rec.id,
    kind: rec.get("kind"),
    expires_on: rec.get("expires_on") ? String(rec.get("expires_on")).slice(0, 10) : "",
    watch_rule: rec.get("watch_rule"),
    last_confirmed_on: rec.get("last_confirmed_on")
      ? String(rec.get("last_confirmed_on")).slice(0, 10)
      : "",
    traveler: u.asId(rec.get("traveler")),
    traveler_id: u.asId(rec.get("traveler")),
    scope: u.asId(rec.get("scope")),
    scope_id: u.asId(rec.get("scope")),
  }
}

function recordToPlainTraveler(rec) {
  var u = loadUtil()
  return {
    id: rec.id,
    user: u.asId(rec.get("user")),
    scope: u.asId(rec.get("scope")),
  }
}

function resolveCreatedBy(app, notice) {
  var u = loadUtil()
  if (notice.created_by && u.asId(notice.created_by)) {
    return u.asId(notice.created_by)
  }
  if (notice.document_id) {
    try {
      var doc = app.findRecordById("documents", notice.document_id)
      var by = u.asId(doc.get("created_by"))
      if (by) return by
    } catch (err) {}
  }
  if (notice.traveler_id) {
    try {
      var tr = app.findRecordById("travelers", notice.traveler_id)
      var user = u.asId(tr.get("user"))
      if (user) return user
      var tby = u.asId(tr.get("created_by"))
      if (tby) return tby
    } catch (err) {}
  }
  if (notice.scope_id) {
    try {
      var scope = app.findRecordById("scopes", notice.scope_id)
      var owners = scope.get("owners") || []
      if (owners.length) {
        var oid = u.asId(owners[0])
        if (oid) return oid
      }
    } catch (err) {}
  }
  return ""
}

function upsertTask(app, notice) {
  var u = loadUtil()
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

  var createdBy = resolveCreatedBy(app, notice)
  if (!existing && !createdBy) {
    console.log(
      "reminders: skip " + notice.concern_key + " (no users id for created_by)"
    )
    return null
  }

  var rec = existing || new Record(col)
  if (!existing) {
    rec.set("scope", notice.scope_id)
    rec.set("created_by", createdBy)
  }

  var prevState = existing ? existing.get("state") : ""
  if (prevState === "confirmed" || prevState === "dismissed") {
    return existing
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

  rec.set("state", "due")
  rec.set("status", u.statusFromState("due"))

  app.save(rec)
  return rec
}

function runEvaluation(app) {
  var u = loadUtil()
  var lib = require(`${__hooks}/reminders_lib.js`)
  var docs = loadAll(app, "documents")
  var travelers = loadAll(app, "travelers")
  var trips = loadAll(app, "trips")

  var plainDocs = []
  for (var i = 0; i < docs.length; i++) plainDocs.push(recordToPlainDoc(docs[i]))
  var plainTrav = []
  for (var j = 0; j < travelers.length; j++) {
    plainTrav.push(recordToPlainTraveler(travelers[j]))
  }
  var plainTrips = []
  for (var k = 0; k < trips.length; k++) {
    var tr = trips[k]
    var plain = {
      id: tr.id,
      scope: u.asId(tr.get("scope")),
      scope_id: u.asId(tr.get("scope")),
      start: tr.get("start") ? String(tr.get("start")).slice(0, 10) : "",
      end: tr.get("end") ? String(tr.get("end")).slice(0, 10) : "",
    }
    plain.prompts = u.buildRelativeTripPrompts(plain)
    plainTrips.push(plain)
  }

  var notices = lib.evaluate({
    today: u.todayUTC(),
    travelers: plainTrav,
    documents: plainDocs,
    trips: plainTrips,
  })

  var written = 0
  for (var n = 0; n < notices.length; n++) {
    var notice = notices[n]
    if (!notice.scope_id) continue
    try {
      if (upsertTask(app, notice)) written++
    } catch (err) {
      console.log("reminders: upsert failed " + notice.concern_key + ": " + err)
    }
  }
  console.log(
    "reminders: evaluated " + notices.length + " notices, wrote/updated " + written
  )
  return { notices: notices.length, written: written }
}

module.exports = {
  runEvaluation: runEvaluation,
  upsertTask: upsertTask,
  resolveCreatedBy: resolveCreatedBy,
}
