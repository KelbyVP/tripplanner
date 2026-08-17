/// <reference path="../pb_data/types.d.ts" />
/**
 * Evaluation + task upsert (loaded via require inside cron callback).
 * Callers set state only; status is derived by the tasks hook.
 */

/** PB JSVM: __hooks absolute. Node tests: relative next to this file. */
function hookRequire(name) {
  if (typeof __hooks !== "undefined" && __hooks) {
    return require(__hooks + "/" + name)
  }
  return require("./" + name)
}

function loadUtil() {
  return hookRequire("reminders_util.js")
}

function loadLib() {
  return hookRequire("reminders_lib.js")
}

function loadAll(app, name) {
  try {
    return app.findAllRecords(name)
  } catch (err) {
    return []
  }
}

function loadEntryRules() {
  return hookRequire("entry_rules_lib.js")
}

function loadCashPlanner() {
  return hookRequire("cash_planner_lib.js")
}

function loadPromptBundle() {
  return hookRequire("prompt_bundle_lib.js")
}

function loadCutover() {
  return hookRequire("task_cutover_lib.js")
}

function loadLastRun() {
  return hookRequire("reminders_last_run_lib.js")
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

/**
 * Upsert task by concern_key.
 * Policy (K21, amount_bearing) lives in task_cutover_lib — pure; this is I/O only.
 */
function upsertTask(app, notice, u) {
  u = u || loadUtil()
  var cutover = loadCutover()
  var sanitized = cutover.sanitizeCashOrderNotice(
    notice,
    notice.trip_primary_scope_id
  )

  var existingRec = null
  try {
    existingRec = app.findFirstRecordByFilter(
      "tasks",
      "concern_key = {:k}",
      { k: sanitized.concern_key }
    )
  } catch (err) {
    existingRec = null
  }

  var existingPlain = null
  if (existingRec) {
    existingPlain = {
      scope_id: u.asId(existingRec.get("scope")),
      state: existingRec.get("state") || "",
    }
  }

  var plan = cutover.planTaskUpsert(existingPlain, sanitized)
  if (plan.action === "skip") {
    if (plan.reason === "terminal_state") return existingRec
    if (plan.reason === "no_scope" || plan.reason === "no_concern") return null
    return existingRec
  }

  var workNotice = plan.notice
  var createdBy = resolveCreatedBy(app, workNotice, u)

  if (plan.action === "delete_then_create" && existingRec) {
    try {
      app.delete(existingRec)
      console.log(
        "reminders: cutover deleted scope-mismatch row for " +
          workNotice.concern_key
      )
    } catch (delErr) {
      console.log(
        "reminders: cutover delete failed " +
          workNotice.concern_key +
          ": " +
          delErr
      )
      throw delErr
    }
    existingRec = null
  }

  if (!existingRec && !createdBy) {
    console.log(
      "reminders: skip " + workNotice.concern_key + " (no users id for created_by)"
    )
    return null
  }

  var col = app.findCollectionByNameOrId("tasks")
  var RecType = typeof Record !== "undefined" ? Record : globalThis.Record
  if (!existingRec && typeof RecType !== "function") {
    throw new Error("upsertTask: Record constructor unavailable")
  }
  var rec = existingRec || new RecType(col)
  if (!existingRec) {
    rec.set("scope", workNotice.scope_id)
    rec.set("created_by", createdBy)
  }

  applyNoticeToRecord(rec, workNotice)
  try {
    app.save(rec)
    return rec
  } catch (err) {
    if (existingRec) throw err
    var raced = null
    try {
      raced = app.findFirstRecordByFilter(
        "tasks",
        "concern_key = {:k}",
        { k: workNotice.concern_key }
      )
    } catch (e2) {
      raced = null
    }
    if (!raced) throw err
    var racedState = raced.get("state") || ""
    if (racedState === "confirmed" || racedState === "dismissed") {
      return raced
    }
    var racedPlan = cutover.planTaskUpsert(
      {
        scope_id: u.asId(raced.get("scope")),
        state: racedState,
      },
      workNotice
    )
    if (racedPlan.action === "delete_then_create") {
      try {
        app.delete(raced)
      } catch (e3) {}
      throw err
    }
    applyNoticeToRecord(raced, workNotice)
    app.save(raced)
    return raced
  }
}

function runEvaluation(app) {
  var u = loadUtil()
  var lib = loadLib()
  var entry = loadEntryRules()
  var cash = loadCashPlanner()
  var bundle = loadPromptBundle()
  var pack = entry.loadPack()
  var cashPack = cash.loadCashPack()
  var docs = loadAll(app, "documents")
  var travelers = loadAll(app, "travelers")
  var trips = loadAll(app, "trips")
  var days = loadAll(app, "days")
  var scopes = loadAll(app, "scopes")
  var cashPlanRecs = loadAll(app, "cash_plans")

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

  var plainCashPlans = []
  for (var cp = 0; cp < cashPlanRecs.length; cp++) {
    var cpr = cashPlanRecs[cp]
    var country = cpr.get("country") || ""
    plainCashPlans.push({
      id: cpr.id,
      trip_id: u.asId(cpr.get("trip")),
      scope_id: u.asId(cpr.get("scope")),
      scope: u.asId(cpr.get("scope")),
      country: country,
      currency: cpr.get("currency") || "",
      amount: cpr.get("amount"),
      include_in_bank_order: cash.includeInBankOrder(cashPack, country),
      pack_version: cpr.get("pack_version") || "",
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
  var primaryByTrip = {}
  for (var k = 0; k < trips.length; k++) {
    var tr = trips[k]
    var plain = {
      id: tr.id,
      scope: u.asId(tr.get("scope")),
      scope_id: u.asId(tr.get("scope")),
      start: tr.get("start") ? String(tr.get("start")).slice(0, 10) : "",
      end: tr.get("end") ? String(tr.get("end")).slice(0, 10) : "",
      reservation: tr.get("reservation") || "",
    }
    primaryByTrip[plain.id] = plain.scope_id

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

    var tripPlans = []
    var planScopeIds = []
    for (var tpi = 0; tpi < plainCashPlans.length; tpi++) {
      if (plainCashPlans[tpi].trip_id !== plain.id) continue
      tripPlans.push(plainCashPlans[tpi])
      if (plainCashPlans[tpi].scope_id) planScopeIds.push(plainCashPlans[tpi].scope_id)
    }
    var bankScope = cash.resolveBankOrderScope({}, planScopeIds, plain)
    // Always pass cashOpts so two bank scopes still emit a named prompt (C33).
    var cashOpts = {
      bank_order_scope_id: bankScope || "",
      plan_scope_ids: planScopeIds,
      cash_plans: tripPlans,
      pack_version: cashPack.pack_version,
      home_currency: cashPack.home_currency || "USD",
    }

    plain.prompts = bundle.buildTripPromptBundle(
      plain,
      daysForTrip,
      party,
      partyDocs,
      pack,
      cashOpts
    )
    plain.trip_primary_scope_id = plain.scope_id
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
    if (notice.trip_id && primaryByTrip[notice.trip_id]) {
      notice.trip_primary_scope_id = primaryByTrip[notice.trip_id]
    }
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

function findOrCreateEvalLastRunTask(app) {
  var lastRun = loadLastRun()
  var concern = lastRun.EVAL_LAST_RUN_CONCERN
  var existing = null
  try {
    existing = app.findFirstRecordByFilter(
      "tasks",
      "concern_key = {:k}",
      { k: concern }
    )
  } catch (err) {}
  if (existing) {
    // confirmed is terminal for shouldResend; sent would FCM this observer.
    if (existing.get("state") !== "confirmed") {
      existing.set("state", "confirmed")
      app.save(existing)
    }
    return existing
  }
  var scopes = loadAll(app, "scopes")
  var users = loadAll(app, "users")
  if (!scopes.length || !users.length) {
    throw new Error("eval last-run: no scope or user to record the run")
  }
  var col = app.findCollectionByNameOrId("tasks")
  var RecType = typeof Record !== "undefined" ? Record : globalThis.Record
  if (typeof RecType !== "function") {
    throw new Error("eval last-run: Record constructor unavailable")
  }
  var rec = new RecType(col)
  rec.set("scope", scopes[0].id)
  rec.set("created_by", users[0].id)
  rec.set("title", "Evaluation last run")
  rec.set("concern_key", concern)
  rec.set("module", "reminders")
  rec.set("source", "trip")
  rec.set("state", "confirmed")
  app.save(rec)
  return rec
}

function writeEvalLastRun(app, record) {
  var lastRun = loadLastRun()
  var fields = lastRun.noticeLogFields(record)
  var task = findOrCreateEvalLastRunTask(app)
  var col = app.findCollectionByNameOrId("notice_log")
  var RecType = typeof Record !== "undefined" ? Record : globalThis.Record
  if (typeof RecType !== "function") {
    throw new Error("eval last-run: Record constructor unavailable")
  }
  var rec = new RecType(col)
  rec.set("task", task.id)
  rec.set("scope", task.get("scope"))
  rec.set("created_by", task.get("created_by"))
  rec.set("outcome", fields.outcome)
  rec.set("detail", fields.detail)
  rec.set("attempted_on", fields.attempted_on)
  app.save(rec)
  return rec
}

/**
 * Cron body. Write the last-run record, then rethrow so a failed
 * evaluation is not silent (C33).
 */
function runDailyEvaluation(app, opts) {
  opts = opts || {}
  var evaluate = opts.evaluate || runEvaluation
  var writeLastRun = opts.writeLastRun || writeEvalLastRun
  var today = opts.today || loadUtil().todayUTC()
  var lastRun = loadLastRun()
  try {
    var result = evaluate(app)
    writeLastRun(
      app,
      lastRun.buildLastRunRecord({
        outcome: "ok",
        attempted_on: today,
      })
    )
    return result
  } catch (err) {
    try {
      writeLastRun(
        app,
        lastRun.buildLastRunRecord({
          outcome: "failed",
          attempted_on: today,
          detail: String(err && err.message ? err.message : err),
        })
      )
    } catch (writeErr) {}
    throw err
  }
}

module.exports = {
  runEvaluation: runEvaluation,
  runDailyEvaluation: runDailyEvaluation,
  writeEvalLastRun: writeEvalLastRun,
  upsertTask: upsertTask,
  resolveCreatedBy: resolveCreatedBy,
  applyNoticeToRecord: applyNoticeToRecord,
}
