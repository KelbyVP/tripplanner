/// <reference path="../pb_data/types.d.ts" />
/**
 * Wired reminder evaluation I/O: load records, upsert tasks.
 * Pure assembly lives in reminders_eval_lib.js and stays app-free.
 *
 * This is a LIB, not an entry script. It held the `.pb.js` suffix until
 * 2026-08-25, when the live boot showed why that shape cannot work:
 * PocketBase executes every *.pb.js as a plain script with no `module`
 * defined, so its `module.exports` line raised ReferenceError at boot.
 * Only require() - Node's and the JSVM's - gives a file CommonJS exports,
 * and only libs are loaded that way. The cron in reminders.pb.js requires
 * this file; nothing executes it top-level.
 *
 * Libs are loaded lazily inside the functions that need them, matching the
 * kernel's require-inside-the-callback rule and keeping load order acyclic.
 */

function loadUtil() {
  return require("./reminders_util.js")
}

function loadEval() {
  return require("./reminders/reminders_eval_lib.js")
}

function loadCutover() {
  return require("./reminders/task_cutover_lib.js")
}

function loadAll(app, name) {
  try {
    return app.findAllRecords(name)
  } catch (err) {
    console.log("reminders: load " + name + " failed: " + err)
    throw err
  }
}

function loadTasksByConcern(app, concernKey) {
  if (!app || typeof app.findRecordsByFilter !== "function") {
    throw new Error("reminders: findRecordsByFilter unavailable")
  }
  try {
    return app.findRecordsByFilter(
      "tasks",
      "concern_key = {:k}",
      "",
      1,
      0,
      { k: concernKey }
    )
  } catch (err) {
    console.log("reminders: task lookup failed for " + concernKey + ": " + err)
    throw err
  }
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
    } catch (err) {
      console.log(
        "reminders: created_by document lookup failed for " +
          notice.document_id +
          ": " +
          err
      )
      throw err
    }
  }
  if (notice.traveler_id) {
    try {
      var tr = app.findRecordById("travelers", notice.traveler_id)
      var user = u.asId(tr.get("user"))
      if (user) return user
      var tby = u.asId(tr.get("created_by"))
      if (tby) return tby
    } catch (err) {
      console.log(
        "reminders: created_by traveler lookup failed for " +
          notice.traveler_id +
          ": " +
          err
      )
      throw err
    }
  }
  if (notice.scope_id) {
    try {
      var scope = app.findRecordById("scopes", notice.scope_id)
      var owners = scope.get("owners") || []
      if (owners.length) {
        var oid = u.asId(owners[0])
        if (oid) return oid
      }
    } catch (err) {
      console.log(
        "reminders: created_by scope lookup failed for " +
          notice.scope_id +
          ": " +
          err
      )
      throw err
    }
  }
  return ""
}

/**
 * Upsert task by concern_key.
 * Policy (K21, amount_bearing) lives in task_cutover_lib — pure; this is I/O only.
 */
function upsertTask(app, notice, u) {
  u = u || loadUtil()
  var evalLib = loadEval()
  var cutover = loadCutover()
  var sanitized = cutover.sanitizeCashOrderNotice(
    notice,
    notice.trip_primary_scope_id
  )

  var existingRec = evalLib.firstRecordOrNull(
    loadTasksByConcern(app, sanitized.concern_key)
  )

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

  // Caller ordering, not a second enforcement site: the kernel
  // (scope_lib.assertCreateAuthor, on the model create hook) refuses an empty
  // or non-member author at app.save() - but on a cutover that rejection would
  // arrive AFTER app.delete(existingRec) below, deleting the old task and
  // failing the re-create: silent task loss. Decide admission BEFORE any I/O,
  // and skip visibly. scopes.owners is not proven a subset of members, so the
  // owners[0] fallback in resolveCreatedBy can land here; that skip is the
  // correct fail-closed outcome.
  if (!existingRec || plan.action === "delete_then_create") {
    var slib = require("./shared/scope_lib.js")
    if (!createdBy || !slib.userInMembers(app, workNotice.scope_id, createdBy)) {
      console.log(
        "reminders: skip " +
          workNotice.concern_key +
          " (created_by empty or not a member of scope " +
          workNotice.scope_id +
          ")"
      )
      return existingRec || null
    }
  }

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

  evalLib.applyNoticeToRecord(rec, workNotice)
  try {
    app.save(rec)
    return rec
  } catch (err) {
    if (existingRec) throw err
    var racedRows
    try {
      racedRows = loadTasksByConcern(app, workNotice.concern_key)
    } catch (e2) {
      console.log(
        "reminders: race lookup failed for " +
          workNotice.concern_key +
          ": " +
          e2
      )
      throw e2
    }
    var raced = evalLib.firstRecordOrNull(racedRows)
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
      } catch (e3) {
        console.log(
          "reminders: race delete failed " +
            workNotice.concern_key +
            ": " +
            e3
        )
        throw e3
      }
      throw err
    }
    evalLib.applyNoticeToRecord(raced, workNotice)
    app.save(raced)
    return raced
  }
}

function runEvaluation(app, today) {
  var u = loadUtil()
  var evalLib = loadEval()
  var cash = require("./cash/cash_planner_lib.js")
  var cashPack = cash.loadCashPack()

  var docs = loadAll(app, "documents")
  var travelers = loadAll(app, "travelers")
  var trips = loadAll(app, "trips")
  var days = loadAll(app, "days")
  var scopes = loadAll(app, "scopes")
  var cashPlanRecs = loadAll(app, "cash_plans")

  var plainDocs = []
  for (var i = 0; i < docs.length; i++) {
    plainDocs.push(evalLib.recordToPlainDoc(docs[i], u))
  }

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

  var plainDays = []
  for (var d = 0; d < days.length; d++) {
    var dayRec = days[d]
    plainDays.push({
      trip: u.asId(dayRec.get("trip")),
      date: dayRec.get("date") ? String(dayRec.get("date")).slice(0, 10) : "",
      country: dayRec.get("country") || "",
      kind: dayRec.get("kind"),
    })
  }

  var plainTripRows = []
  for (var k = 0; k < trips.length; k++) {
    var tr = trips[k]
    plainTripRows.push({
      id: tr.id,
      scope: u.asId(tr.get("scope")),
      scope_id: u.asId(tr.get("scope")),
      start: tr.get("start") ? String(tr.get("start")).slice(0, 10) : "",
      end: tr.get("end") ? String(tr.get("end")).slice(0, 10) : "",
      reservation: tr.get("reservation") || "",
    })
  }

  var notices = evalLib.assembleNotices({
    today: u.todayUTC(today),
    documents: plainDocs,
    travelers: plainTrav,
    trips: plainTripRows,
    days: plainDays,
    scopes: plainScopes,
    cashPlans: plainCashPlans,
    cash: cash,
    cashPack: cashPack,
    onTripError: function (badTrip, err) {
      var tid = (badTrip && badTrip.id) || "unknown"
      console.log("reminders: trip evaluation failed for " + tid + ": " + err)
    },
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
}
