/// <reference path="../../pb_data/types.d.ts" />
var syncLib = require("../shared/sync_lib.js")
var scopeLib = require("../shared/scope_lib.js")
var packLib = require("../shared/pack_lib.js")
var common = require("./route_common.js")
var push = require("./sync_push_route_lib.js")

var callerId = common.callerId
var mayPull = push.mayPull
var callerFacts = push.callerFacts

function getSyncPull(e) {
  var userId = callerId(e)
  if (!userId) throw new ForbiddenError("authentication required")
  var names = syncLib.syncedCollections()
  var out = []
  for (var i = 0; i < names.length; i++) {
    out.push(pullCollection(e.app, userId, names[i]))
  }
  return e.json(200, { collections: out })
}

/** One collection's readable rows, in the route's answer shape. */
function pullCollection(app, userId, collection) {
  var rows = app.findRecordsByFilter(collection, "", "", 500, 0, {})
  var out = []
  for (var i = 0; i < rows.length; i++) {
    var record = rows[i]
    var scopeId = scopeLib.asId(record.get("scope"))
    if (!mayPull(collection, callerFacts(app, userId, record, scopeId))) continue
    out.push(pullRow(app, collection, record))
  }
  return { collection: collection, rows: out }
}

/**
 * One wire row: the merge keys at the top, the server's current values under
 * them. `pack_lib.recordValue` is the ONE reader of a live field, so a json
 * column arrives as the value a client sent rather than as the bytes a json
 * column is stored as - the defect that made every contest on
 * `packing_plans.item_states` unsettleable.
 */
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

/**
 * GET /api/tp/reference - the T5 read route (step 1.17, gap C11).
 *
 * The subject comes from the caller's scope, never from the query alone: the
 * route reads the named row, checks the caller is a member of ITS scope, and
 * only then answers with the facts whose `subject_ref` matches. That ordering
 * is the whole point of 7.2 - an open list on `facts` leaks scoped subjects
 * through `subject_ref`.
 */

module.exports = {
  getSyncPull: getSyncPull,
  pullCollection: pullCollection,
  pullRow: pullRow,
}
