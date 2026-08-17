/// <reference path="../pb_data/types.d.ts" />
/**
 * Wired reminder evaluation. Loads rows fail-closed and writes tasks.
 * reminders.pb.js registers the cron and requires this file inside the callback.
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

function loadCutover() {
  return hookRequire("task_cutover_lib.js")
}

function loadEvalLib() {
  return hookRequire("reminders_eval_lib.js")
}

function loadAll(app, name) {
  if (!app || typeof app.findAllRecords !== "function") {
    throw new Error("reminders: findAllRecords unavailable for " + name)
  }
  return app.findAllRecords(name)
}

/**
 * Miss is an empty list. A raise is a failed load, not "no row".
 * findFirstRecordByFilter raises on a miss, so the two used to look the same.
 */
function findExistingTask(app, concernKey) {
  if (!app || typeof app.findRecordsByFilter !== "function") {
    throw new Error("reminders: findRecordsByFilter unavailable")
  }
  var found = app.findRecordsByFilter(
    "tasks",
    "concern_key = {:k}",
    "",
    1,
    0,
    { k: concernKey }
  )
  if (!found || !found.length) return null
  return found[0]
}

function findRecordOrNull(app, collection, id) {
  if (!id) return null
  if (!app || typeof app.findRecordsByFilter !== "function") {
    throw new Error("reminders: findRecordsByFilter unavailable")
  }
  var found = app.findRecordsByFilter(
    collection,
    "id = {:id}",
    "",
    1,
    0,
    { id: id }
  )
  if (!found || !found.length) return null
  return found[0]
}

function loadCreatedByLookups(app, notice) {
  return {
    document: notice.document_id
      ? findRecordOrNull(app, "documents", notice.document_id)
      : null,
    traveler: notice.traveler_id
      ? findRecordOrNull(app, "travelers", notice.traveler_id)
      : null,
    scope: notice.scope_id
      ? findRecordOrNull(app, "scopes", notice.scope_id)
      : null,
  }
}

function resolveCreatedBy(app, notice, u) {
  u = u || loadUtil()
  if (notice.created_by && u.asId(notice.created_by)) {
    return u.asId(notice.created_by)
  }
  return loadEvalLib().resolveCreatedBy(notice, loadCreatedByLookups(app, notice), u)
}

/**
 * Upsert task by concern_key.
 * Policy (K21, amount_bearing) lives in task_cutover_lib — pure; this is I/O only.
 */
function upsertTask(app, notice, u) {
  u = u || loadUtil()
  var cutover = loadCutover()
  var lib = loadEvalLib()
  var sanitized = cutover.sanitizeCashOrderNotice(
    notice,
    notice.trip_primary_scope_id
  )

  var existingRec = findExistingTask(app, sanitized.concern_key)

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

  lib.applyNoticeToRecord(rec, workNotice)
  try {
    app.save(rec)
    return rec
  } catch (err) {
    if (existingRec) throw err
    var raced = findExistingTask(app, workNotice.concern_key)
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
      app.delete(raced)
      throw err
    }
    lib.applyNoticeToRecord(raced, workNotice)
    app.save(raced)
    return raced
  }
}

function runEvaluation(app, today) {
  var u = loadUtil()
  var lib = loadEvalLib()
  var day = u.todayUTC(today)
  var snapshot = {
    documents: loadAll(app, "documents"),
    travelers: loadAll(app, "travelers"),
    trips: loadAll(app, "trips"),
    days: loadAll(app, "days"),
    scopes: loadAll(app, "scopes"),
    cash_plans: loadAll(app, "cash_plans"),
  }
  var result = lib.runEvaluation(snapshot, day)
  var notices = result.notices
  var primaryByTrip = result.primaryByTrip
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

if (typeof module !== "undefined" && module.exports) {
  module.exports = {
    runEvaluation: runEvaluation,
    upsertTask: upsertTask,
    resolveCreatedBy: resolveCreatedBy,
  }
}
