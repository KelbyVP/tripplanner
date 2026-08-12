/// <reference path="../pb_data/types.d.ts" />
/**
 * Evaluation + task upsert (loaded via require inside cron callback).
 * Callers set state only; status is derived by the tasks hook.
 */

function loadUtil() {
  return require(`${__hooks}/reminders_util.js`)
}

function loadLib() {
  return require(`${__hooks}/reminders_lib.js`)
}

function loadAll(app, name) {
  try {
    return app.findAllRecords(name)
  } catch (err) {
    return []
  }
}

function loadEntryRules() {
  return require(`${__hooks}/entry_rules_lib.js`)
}

function recordToPlainDoc(rec, u) {
  var plain = {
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
  var issued = rec.get("issued_on")
  if (issued) plain.issued_on = String(issued).slice(0, 10)
  var issuing = rec.get("issuing_country")
  if (issuing) plain.issuing_country = issuing
  return plain
}

function resolveCreatedBy(app, notice, u) {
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

function applyNoticeToRecord(rec, notice) {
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
  // Clear stale meta on rewrite. SelectField authority must use null (not "").
  // Text fields pack_version/detail also null-clear so SDK/JSVM stay consistent.
  rec.set("authority", notice.authority ? notice.authority : null)
  rec.set("pack_version", notice.pack_version ? notice.pack_version : null)
  rec.set("detail", notice.detail ? notice.detail : null)
  rec.set("state", "due")
  // status derived by tasks hook on create/update
}

function upsertTask(app, notice, u) {
  u = u || loadUtil()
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

  var createdBy = resolveCreatedBy(app, notice, u)
  if (!existing && !createdBy) {
    console.log(
      "reminders: skip " + notice.concern_key + " (no users id for created_by)"
    )
    return null
  }

  var RecType = typeof Record !== "undefined" ? Record : globalThis.Record
  if (!existing && typeof RecType !== "function") {
    throw new Error("upsertTask: Record constructor unavailable")
  }
  var rec = existing || new RecType(col)
  if (!existing) {
    rec.set("scope", notice.scope_id)
    rec.set("created_by", createdBy)
  }

  var prevState = existing ? existing.get("state") : ""
  if (prevState === "confirmed" || prevState === "dismissed") {
    return existing
  }

  applyNoticeToRecord(rec, notice)
  try {
    app.save(rec)
    return rec
  } catch (err) {
    // Unique/constraint race on create: re-fetch by concern_key and update
    // unless confirmed/dismissed. Re-throw unrelated save failures.
    if (existing) throw err
    var raced = null
    try {
      raced = app.findFirstRecordByFilter(
        "tasks",
        "concern_key = {:k}",
        { k: notice.concern_key }
      )
    } catch (e2) {
      raced = null
    }
    if (!raced) throw err
    var racedState = raced.get("state") || ""
    if (racedState === "confirmed" || racedState === "dismissed") {
      return raced
    }
    applyNoticeToRecord(raced, notice)
    app.save(raced)
    return raced
  }
}

function runEvaluation(app) {
  var u = loadUtil()
  var lib = loadLib()
  var entry = loadEntryRules()
  var pack = entry.loadPack()
  var docs = loadAll(app, "documents")
  var travelers = loadAll(app, "travelers")
  var trips = loadAll(app, "trips")
  var days = loadAll(app, "days")
  var scopes = loadAll(app, "scopes")

  var plainDocs = []
  for (var i = 0; i < docs.length; i++) plainDocs.push(recordToPlainDoc(docs[i], u))

  var plainTrav = []
  for (var j = 0; j < travelers.length; j++) {
    var trv = travelers[j]
    var travPlain = {
      id: trv.id,
      user: u.asId(trv.get("user")),
      scope: u.asId(trv.get("scope")),
      scope_id: u.asId(trv.get("scope")),
    }
    var nationality = trv.get("nationality")
    if (nationality) travPlain.nationality = nationality
    plainTrav.push(travPlain)
  }

  var plainScopes = []
  for (var s = 0; s < scopes.length; s++) {
    var sc = scopes[s]
    plainScopes.push({
      id: sc.id,
      members: u.asIdList(sc.get("members")),
      trip: u.asId(sc.get("trip")),
    })
  }

  var daysByTrip = {}
  for (var d = 0; d < days.length; d++) {
    var dayRec = days[d]
    var dayTripId = u.asId(dayRec.get("trip"))
    if (!dayTripId) continue
    if (!daysByTrip[dayTripId]) daysByTrip[dayTripId] = []
    daysByTrip[dayTripId].push({
      date: dayRec.get("date") ? String(dayRec.get("date")).slice(0, 10) : "",
      country: dayRec.get("country") || "",
      kind: dayRec.get("kind"),
    })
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
    // Cron path: party filter + party docs only into passport/entry expand.
    var party = entry.selectTripParty(plain, plainTrav, plainScopes, {})
    var partyIds = {}
    for (var p = 0; p < party.length; p++) {
      var pid = u.asId(party[p].id)
      if (pid) partyIds[pid] = true
    }
    var partyDocs = []
    for (var pd = 0; pd < plainDocs.length; pd++) {
      var docTrav = u.asId(plainDocs[pd].traveler_id || plainDocs[pd].traveler)
      if (docTrav && partyIds[docTrav]) partyDocs.push(plainDocs[pd])
    }
    var daysForTrip = daysByTrip[plain.id] || []
    plain.prompts = entry.buildTripPromptBundle(
      plain,
      daysForTrip,
      party,
      partyDocs,
      pack
    )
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
      if (upsertTask(app, notice, u)) written++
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
  applyNoticeToRecord: applyNoticeToRecord,
}
