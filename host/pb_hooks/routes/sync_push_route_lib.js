/// <reference path="../../pb_data/types.d.ts" />
var syncLib = require("../shared/sync_lib.js")
var scopeLib = require("../shared/scope_lib.js")
var packLib = require("../shared/pack_lib.js")
var common = require("./route_common.js")

var callerId = common.callerId
var bodyOf = common.bodyOf
var badRequest = common.badRequest
var deviceHeaderOf = common.deviceHeaderOf
var assertActiveDevice = common.assertActiveDevice

function postSyncPush(e) {
  var userId = callerId(e)
  if (!userId) throw new ForbiddenError("authentication required")
  var headerDevice = deviceHeaderOf(e)
  assertActiveDevice(e.app, userId, headerDevice)
  var body = bodyOf(e)
  var collection = String(body.collection || "").trim()
  if (!collection) badRequest(["push: collection is required"])
  // D-4. The prior question to the per-row template gate: does this collection
  // sync at all? A name the pack holds back has no declared row identity, so
  // there is nothing for a three-way merge to be a merge ON, and `devices` in
  // particular is written by POST /api/tp/register alone.
  if (!syncLib.isPushable(collection)) {
    badRequest([
      "push: " +
        collection +
        " does not sync (host/pb_hooks/synced_collections_pack.js)",
    ])
  }
  var rows = Array.isArray(body.rows) ? body.rows : []
  var results = []
  for (var i = 0; i < rows.length; i++) {
    results.push(pushOne(e.app, userId, collection, rows[i] || {}, headerDevice))
  }
  return e.json(200, { collection: collection, results: results })
}

/**
 * The caller's standing against one row, keyed by the atom names the push gate
 * asks about. A scope that cannot be read leaves every list empty, so the gate
 * refuses rather than opening on a lookup that failed.
 */
function callerFacts(app, userId, record, scopeId) {
  var scope = null
  if (scopeId) {
    try {
      scope = app.findRecordById("scopes", scopeId)
    } catch (err) {
      scope = null
    }
  }
  function inList(field) {
    if (!scope) return false
    return scopeLib.asIdList(scope.get(field)).indexOf(userId) >= 0
  }
  return {
    members: inList("members"),
    editors: inList("editors"),
    owners: inList("owners"),
    created_by: scopeLib.asId(record.get("created_by")) === userId,
    user: scopeLib.asId(record.get("user")) === userId,
    participants:
      scopeLib.asIdList(record.get("participants")).indexOf(userId) >= 0,
  }
}

/**
 * May this caller take this action on this row?
 *
 * The answer is the row's own template rule, parsed by `sync_lib.pushConjuncts`
 * out of RULES. A collection TEMPLATE_OF does not name, or a template that
 * publishes no rule for the action, refuses.
 */
function mayPush(collection, action, facts) {
  var rules = require("../collection_rules.js")
  var conjuncts = syncLib.pushConjuncts(rules.TEMPLATE_OF[collection], action)
  if (!conjuncts) return false
  return syncLib.satisfiedBy(conjuncts, facts)
}

/**
 * May this caller READ this row, on the pull route?
 *
 * The same shape as `mayPush`, against the template's list rule: a route that
 * lists with server privilege is the only read gate there is, and the read a
 * template publishes is its list rule - not membership, which would hand a
 * plain member every T4 author's rows. A collection TEMPLATE_OF does not name,
 * or a template that publishes no list rule (T5), refuses.
 */
function mayPull(collection, facts) {
  var rules = require("../collection_rules.js")
  var conjuncts = syncLib.pullConjuncts(rules.TEMPLATE_OF[collection])
  if (!conjuncts) return false
  return syncLib.satisfiedBy(conjuncts, facts)
}

/**
 * The envelope with its author set to the token's user.
 *
 * `user_id` arrives in the request body, so it is a claim and not evidence: a
 * client that names somebody else would put that name in `versions[].by`, and
 * `assertConflictParticipants` derives `participants` from exactly that field.
 */
function claimedBy(envelope, userId) {
  var out = {}
  for (var key in envelope) out[key] = envelope[key]
  out.user_id = userId
  return out
}

/**
 * The value of one field of a live record, as a VALUE (I-2).
 *
 * `sync_lib` compares by `stableStringify`, so it needs the plain value of a
 * field. PocketBase hands a json column back as `types.JSONRaw` - raw bytes -
 * and the JSVM sees an array of numbers, which equals no object a client ever
 * sent. So INDEPENDENT and CONVERGENT were unreachable for every json column,
 * and the two that matter are `packing_plans.item_states`, the one field a
 * client screen writes (Brief 17 K9), and `contested_fields`. A tick made one
 * rev behind came back as a conflict and left the row's state alone: the box
 * un-ticked itself and a `conflicts` row was written for a contest nobody had.
 *
 * `pack_lib.recordValue` is the tree's ONE reader of a live record's field, and
 * this is a name for it rather than a second copy - the first cut of this file
 * held the copy, `settleProposed` did not get it, and no contest on a json
 * column could be settled by agreement.
 */
function serverValueOf(record, field) {
  return packLib.recordValue(record, field)
}

function createFromPush(app, userId, collection, id, changed) {
  var scopeEntry = changed.scope && typeof changed.scope === "object" ? changed.scope : null
  var scopeId = scopeEntry ? scopeLib.asId(scopeEntry.value) : ""
  if (!scopeId) return null
  var candidate = new Record(app.findCollectionByNameOrId(collection))
  if (/^[a-z0-9]{15}$/.test(id)) candidate.set("id", id)
  candidate.set("scope", scopeId)
  candidate.set("created_by", userId)
  var facts = callerFacts(app, userId, candidate, scopeId)
  if (!mayPush(collection, "create", facts)) {
    return { uuid: id, outcome: "forbidden" }
  }
  var applied = []
  var names = Object.keys(changed)
  for (var i = 0; i < names.length; i++) {
    var field = names[i]
    if (field === "id" || field === "rev" || field === "contested_fields" || field === "created_by") {
      continue
    }
    var entry = changed[field] || {}
    candidate.set(field, entry.value)
    applied.push(field)
  }
  candidate.set("contested_fields", [])
  app.save(candidate)
  if (!Number(candidate.get("rev"))) candidate.set("rev", 1)
  return {
    uuid: String(candidate.id || id),
    outcome: syncLib.SEQUENTIAL,
    rev: candidate.get("rev"),
    applied: applied,
    contested: [],
    proposed: [],
    settled: [],
  }
}

function writeDeleteTombstone(app, userId, collection, id, scopeId, record, deviceId) {
  var col = null
  try {
    col = app.findCollectionByNameOrId("sync_log")
  } catch (err) {
    col = null
  }
  if (!col) return
  var logRow = new Record(col)
  logRow.set("scope", scopeId)
  logRow.set("created_by", userId)
  var dev = String(deviceId || "").trim()
  if (dev) {
    try {
      if (app.findRecordById("devices", dev)) logRow.set("device", dev)
    } catch (err) {}
  }
  logRow.set("status", "ok")
  logRow.set(
    "detail",
    JSON.stringify({
      op: "delete",
      collection: collection,
      uuid: id,
      row_created_by: scopeLib.asId(record.get("created_by")),
    })
  )
  app.save(logRow)
}

/** One envelope. Returns the line the caller gets back for it. */
function pushOne(app, userId, collection, envelope, headerDevice) {
  assertActiveDevice(app, userId, String(envelope.device_id || headerDevice || ""))
  var id = String(envelope.uuid || "")
  var changed = envelope.changed && typeof envelope.changed === "object"
    ? envelope.changed
    : {}
  var record = null
  try {
    record = app.findRecordById(collection, id)
  } catch (err) {
    record = null
  }
  if (!record) {
    if (!envelope.deleted && envelope.base_rev === 0) {
      var created = createFromPush(app, userId, collection, id, changed)
      if (created) return created
    }
    return { uuid: id, outcome: "missing" }
  }

  var scopeId = scopeLib.asId(record.get("scope"))
  // Read once. The gate asks about members, editors, authorship and the device
  // owner; 6.9's conflict override asks the same lookup about owners.
  var facts = callerFacts(app, userId, record, scopeId)
  if (!mayPush(collection, "update", facts)) {
    return { uuid: id, outcome: "forbidden" }
  }

  var serverValues = {}
  for (var field in changed) serverValues[field] = serverValueOf(record, field)

  var decided = syncLib.decideRow(claimedBy(envelope, userId), {
    rev: record.get("rev"),
    deleted: false,
    values: serverValues,
    author: scopeLib.asId(record.get("updated_by") || record.get("created_by")),
    updated_at: String(record.get("updated") || ""),
  })

  var who = {
    by: userId,
    at: String(envelope.updated_at || ""),
    // The rev the writer saw and decided against, read before the save that
    // bumps it. `base_rev` equals it on every push that can settle anything.
    rev: record.get("rev"),
    owner: !!facts.owners,
  }

  if (decided.outcome === syncLib.DELETE) {
    // A delete is its own rule. T6 publishes none, because product-spec 13.2
    // makes a conflict the record that preserves every version.
    if (!mayPush(collection, "delete", facts)) {
      return { uuid: id, outcome: "forbidden" }
    }
    // Close first: after the delete the row is gone, and a conflict row left
    // open would point at nothing and could never be answered by any later
    // write, since every proposal is a write to the row that no longer exists.
    // That is the D-3 defect in its permanent form.
    closeAllConflicts(app, entityRef(collection, record), who)
    writeDeleteTombstone(app, userId, collection, id, scopeId, record, envelope.device_id)
    app.delete(record)
    return { uuid: id, outcome: syncLib.DELETE }
  }

  var applied = Object.keys(decided.apply)
  for (var j = 0; j < applied.length; j++) {
    record.set(applied[j], decided.apply[applied[j]])
  }
  // Settle before the save, not after: the conflict rows are separate records,
  // and a second save of this one would be a second server-incremented rev for
  // one push.
  var settled = settleProposed(app, entityRef(collection, record), decided, who, record)
  // Union in what this push contests, subtract what it settled. The union
  // shipped without the subtraction (D-3), so one conflict flagged a row for
  // the life of the trip and the warning could not be dismissed.
  record.set(
    "contested_fields",
    syncLib.contestedWithout(
      syncLib.contestedAfter(
        packLib.recordValue(record, "contested_fields"),
        decided.conflicts
      ),
      settled
    )
  )
  app.save(record)

  if (decided.conflicts.length) {
    writeConflicts(app, collection, record, decided, userId)
  }
  return {
    uuid: id,
    outcome: decided.outcome,
    applied: applied,
    contested: decided.conflicts,
    proposed: decided.proposed,
    settled: settled,
  }
}

/** The `conflicts.entity_ref` of one row, written in exactly one place. */
function entityRef(collection, record) {
  return collection + "/" + String(record.id)
}

/**
 * The conflict rows on one entity that nobody has settled yet.
 *
 * The filter asks by `entity_ref` alone and narrows in JS, because a
 * hand-built multi-clause filter string would be a second place for the shape
 * of a conflict row to live.
 */
function openConflicts(app, ref) {
  var rows = app.findRecordsByFilter(
    "conflicts",
    "entity_ref = {:r}",
    "field",
    500,
    0,
    { r: ref }
  )
  var out = []
  for (var i = 0; i < rows.length; i++) {
    if (String(rows[i].get("resolution") || "").trim()) continue
    out.push(rows[i])
  }
  return out
}

/**
 * Record this push's proposals, and answer which fields are no longer
 * contested.
 *
 * 6.9 pass 1: a write with knowledge is a PROPOSAL, and the contest ends on
 * agreement of all participants or on a scope owner's override.
 * `sync_lib.decideConflictClose` is the only author of that rule; this function
 * finds the rows it applies to and writes its answer.
 *
 * A proposed field with no open conflict row left is settled by definition -
 * there is nothing contesting it - which is also what clears a flag whose rows
 * somebody else already resolved.
 */
function settleProposed(app, ref, decided, who, record) {
  if (!decided.proposed.length) return []
  var note = syncLib.resolutionNote({ by: who.by, rev: who.rev })
  var wanted = {}
  for (var i = 0; i < decided.proposed.length; i++) wanted[decided.proposed[i]] = true
  var rows = openConflicts(app, ref)
  var stillOpen = {}
  for (var j = 0; j < rows.length; j++) {
    var row = rows[j]
    var field = String(row.get("field") || "")
    if (!wanted[field]) continue
    var close = syncLib.decideConflictClose({
      versions: packLib.recordValue(row, "versions"),
      field: field,
      by: who.by,
      at: who.at,
      // The row is not deleted on this path, so the standing answer to the
      // delete question is "no", and every other field's is the value the
      // record now carries - read through `serverValueOf`, the one reader,
      // because a json column comes back as bytes on both paths and a bare
      // `record.get` here compared bytes against the maps `versions` holds.
      // No contest on a json column could then end, and the proposal this
      // writes stored a byte array where a map belongs.
      serverValue:
        field === syncLib.DELETED_FIELD ? false : serverValueOf(record, field),
      ownerOverride: who.owner,
    })
    row.set("versions", close.versions)
    if (close.settled && note) row.set("resolution", note)
    else stillOpen[field] = true
    app.save(row)
  }
  var settled = []
  for (var k = 0; k < decided.proposed.length; k++) {
    if (!stillOpen[decided.proposed[k]]) settled.push(decided.proposed[k])
  }
  return settled
}

/**
 * Close every open conflict on an entity that is about to stop existing.
 *
 * No proposal is recorded, because there is nothing left to propose about.
 */
function closeAllConflicts(app, ref, who) {
  var note = syncLib.resolutionNote({ by: who.by, rev: who.rev })
  if (!note) return
  var rows = openConflicts(app, ref)
  for (var i = 0; i < rows.length; i++) {
    rows[i].set("resolution", note)
    app.save(rows[i])
  }
}

/**
 * One `conflicts` row per contested field.
 *
 * `participants` is not set here on purpose: `assertConflictParticipants` owns
 * that field, and setting it in two places is exactly the drift the AFTER_WRITE
 * table exists to prevent.
 */
function writeConflicts(app, collection, record, decided, writerId) {
  var conflictsCollection = app.findCollectionByNameOrId("conflicts")
  for (var i = 0; i < decided.conflicts.length; i++) {
    var field = decided.conflicts[i]
    var fieldVersions = decided.versions.filter(byField(field))
    var lastAuthor = fieldVersions.length ? fieldVersions[fieldVersions.length - 1].by : ""
    var row = new Record(conflictsCollection)
    row.set("scope", scopeLib.asId(record.get("scope")))
    row.set("created_by", String(writerId || lastAuthor || ""))
    row.set("entity_ref", entityRef(collection, record))
    row.set("field", field)
    row.set("versions", fieldVersions)
    app.save(row)
  }
}

function byField(field) {
  return function (version) {
    return version.field === field
  }
}

/**
 * GET /api/tp/sync/pull - the synced set, read back (step 3.6 remainder).
 *
 * The read the push route answers to, for the same twinned set the client's
 * registry reads: one GET carries every collection the pack declares, each row
 * gated on its own template's list rule, not on membership alone and not on
 * the packing collection alone. There is no query to narrow it: a pull is
 * everything the caller may read, and the client keeps only the rows it knows.
 * The list is bounded the way the other route lists are (500), and a row whose
 * scope cannot be read is omitted - `callerFacts` answers an empty standing,
 * which no list rule satisfies.
 */

module.exports = {
  postSyncPush: postSyncPush,
  callerFacts: callerFacts,
  mayPush: mayPush,
  mayPull: mayPull,
  claimedBy: claimedBy,
  serverValueOf: serverValueOf,
  pushOne: pushOne,
  entityRef: entityRef,
  openConflicts: openConflicts,
  settleProposed: settleProposed,
  closeAllConflicts: closeAllConflicts,
  writeConflicts: writeConflicts,
  byField: byField,
}
