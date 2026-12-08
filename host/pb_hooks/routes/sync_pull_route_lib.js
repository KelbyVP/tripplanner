/// <reference path="../../pb_data/types.d.ts" />
var syncLib = require("../shared/sync_lib.js")
var scopeLib = require("../shared/scope_lib.js")
var packLib = require("../shared/pack_lib.js")
var common = require("./route_common.js")
var push = require("./sync_push_route_lib.js")

var callerId = common.callerId
var deviceHeaderOf = common.deviceHeaderOf
var assertActiveDevice = common.assertActiveDevice
var mayPull = push.mayPull
var callerFacts = push.callerFacts

var PAGE_SIZE = 500
var SCOPE_CHUNK = 50

function paginateFilter(app, collection, filter, params) {
  var out = []
  var seen = {}
  var offset = 0
  while (true) {
    var batch = app.findRecordsByFilter(
      collection,
      filter,
      "id",
      PAGE_SIZE,
      offset,
      params || {}
    )
    if (!batch || !batch.length) break
    var added = 0
    for (var i = 0; i < batch.length; i++) {
      var id = String(batch[i].id || "")
      if (id && seen[id]) continue
      if (id) seen[id] = true
      out.push(batch[i])
      added++
    }
    if (batch.length < PAGE_SIZE || added === 0) break
    offset += PAGE_SIZE
  }
  return out
}

/** Every scope id the caller is a member of, paginated in batches of 500. */
function memberScopeIds(app, userId) {
  var rows = paginateFilter(app, "scopes", "members.id ?= {:u}", { u: userId })
  var out = []
  for (var i = 0; i < rows.length; i++) {
    var id = String(rows[i].id || "")
    if (id && out.indexOf(id) < 0) out.push(id)
  }
  return out
}

/** Scoped record query, chunked across the caller's member scopes and paginated. */
function findScopedRecords(app, collection, scopeIds) {
  if (!Array.isArray(scopeIds) || !scopeIds.length) return []
  var out = []
  var seen = {}
  for (var start = 0; start < scopeIds.length; start += SCOPE_CHUNK) {
    var slice = scopeIds.slice(start, start + SCOPE_CHUNK)
    var clauses = []
    var params = {}
    for (var i = 0; i < slice.length; i++) {
      var key = "s" + i
      clauses.push("scope = {:" + key + "}")
      params[key] = slice[i]
    }
    var rows = paginateFilter(app, collection, clauses.join(" || "), params)
    for (var j = 0; j < rows.length; j++) {
      var id = String(rows[j].id || "")
      if (id && seen[id]) continue
      if (id) seen[id] = true
      out.push(rows[j])
    }
  }
  return out
}

function tombstonesByCollection(app, userId, scopeIds) {
  var map = {}
  var logs = []
  try {
    logs = findScopedRecords(app, "sync_log", scopeIds)
  } catch (err) {
    logs = []
  }
  for (var i = 0; i < logs.length; i++) {
    var log = logs[i]
    var raw = String(log.get("detail") || "").trim()
    if (!raw || raw.charAt(0) !== "{") continue
    var parsed = null
    try {
      parsed = JSON.parse(raw)
    } catch (err) {
      parsed = null
    }
    if (!parsed || parsed.op !== "delete") continue
    var collection = String(parsed.collection || "").trim()
    var uuid = String(parsed.uuid || "").trim()
    if (!collection || !uuid) continue
    var scopeId = scopeLib.asId(log.get("scope"))
    var standIn = {
      get: function (field) {
        if (field === "created_by") return String(parsed.row_created_by || "")
        if (field === "scope") return scopeId
        return ""
      },
    }
    if (!mayPull(collection, callerFacts(app, userId, standIn, scopeId))) continue
    if (!map[collection]) map[collection] = []
    if (map[collection].indexOf(uuid) < 0) map[collection].push(uuid)
  }
  return map
}

function getSyncPull(e) {
  var userId = callerId(e)
  if (!userId) throw new ForbiddenError("authentication required")
  assertActiveDevice(e.app, userId, deviceHeaderOf(e))
  var scopeIds = memberScopeIds(e.app, userId)
  var tombstones = tombstonesByCollection(e.app, userId, scopeIds)
  var names = syncLib.syncedCollections()
  var out = []
  for (var i = 0; i < names.length; i++) {
    out.push(pullCollection(e.app, userId, names[i], scopeIds, tombstones[names[i]]))
  }
  out.push(pullOpenConflicts(e.app, userId, scopeIds))
  return e.json(200, { collections: out })
}

function pullOpenConflicts(app, userId, scopeIds) {
  var scopes = Array.isArray(scopeIds) ? scopeIds : memberScopeIds(app, userId)
  var rows = findScopedRecords(app, "conflicts", scopes)
  var out = []
  for (var i = 0; i < rows.length; i++) {
    var record = rows[i]
    if (String(record.get("resolution") || "").trim()) continue
    var scopeId = scopeLib.asId(record.get("scope"))
    if (!mayPull("conflicts", callerFacts(app, userId, record, scopeId))) continue
    out.push(pullRow(app, "conflicts", record))
  }
  return { collection: "conflicts", rows: out }
}

function pullCollection(app, userId, collection, scopeIds, deletedIds) {
  var scopes = Array.isArray(scopeIds) ? scopeIds : memberScopeIds(app, userId)
  var rows = findScopedRecords(app, collection, scopes)
  var liveIds = {}
  var out = []
  for (var i = 0; i < rows.length; i++) {
    var record = rows[i]
    var scopeId = scopeLib.asId(record.get("scope"))
    if (!mayPull(collection, callerFacts(app, userId, record, scopeId))) continue
    liveIds[String(record.id)] = true
    out.push(pullRow(app, collection, record))
  }
  var rawDeleted = Array.isArray(deletedIds)
    ? deletedIds
    : tombstonesByCollection(app, userId, scopes)[collection] || []
  var deleted = []
  for (var j = 0; j < rawDeleted.length; j++) {
    if (!liveIds[rawDeleted[j]]) deleted.push(rawDeleted[j])
  }
  var line = { collection: collection, rows: out }
  if (deleted.length) line.deleted = deleted
  return line
}

function pullRow(app, collection, record) {
  var names = packLib.collectionFieldNames(app.findCollectionByNameOrId(collection))
  var values = {}
  for (var i = 0; i < names.length; i++) {
    values[names[i]] = packLib.recordValue(record, names[i])
  }
  return {
    uuid: String(record.id),
    rev: record.get("rev"),
    values: values,
  }
}

module.exports = {
  memberScopeIds: memberScopeIds,
  findScopedRecords: findScopedRecords,
  getSyncPull: getSyncPull,
  pullCollection: pullCollection,
  pullRow: pullRow,
}
