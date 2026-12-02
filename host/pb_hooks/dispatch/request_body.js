/// <reference path="../../pb_data/types.d.ts" />
/**
 * Plane 2, request level - the REQUEST_BODY dispatch engine.
 *
 * Same shape and same reason as dispatch/after_write.js: route a write to its
 * check from a table, so denorm.pb.js never learns the name of a feature
 * collection. CLAUDE.md's rule is explicit - "add a feature check by naming it
 * in AFTER_WRITE, not by branching in denorm" - and a body check is a feature
 * check that happens to need a different event.
 *
 * Why it cannot be an AFTER_WRITE entry. A model hook has no request: the event
 * carries app, context, record and type and nothing else, and by the time a
 * record exists PocketBase has already dropped every body key that matches no
 * column. The one place the body a client actually sent is still readable is
 * the request hook. So the security half of a check lives in AFTER_WRITE, where
 * an app.save() cannot walk around it, and a body-shape guard lives here.
 *
 * Requires are relative, not `${__hooks}/...`, so this module loads from a
 * plain unit test as well as from the PocketBase JSVM.
 */

var catalog = require("../catalog.js")
var ashoreLib = require("../shared/ashore_lib.js")
var checkinLib = require("../shared/checkin_lib.js")
var scopeLib = require("../shared/scope_lib.js")

/**
 * Implementations of the catalog REQUEST_BODY checks, by name.
 * A name in catalog.js that is missing here is a bug, not a no-op.
 *
 * Each value is a pure function of the body that returns a message list.
 */
var REQUEST_BODY_IMPL = {
  decideCheckinBody: checkinLib.decideCheckinBody,
  decideDayBody: ashoreLib.decideDayBody,
}

function resolveRequestBodyCheck(fnName) {
  var fn = REQUEST_BODY_IMPL[fnName]
  if (typeof fn !== "function") {
    // Fail loudly. A typo that silently disabled this guard would let a client
    // believe its position key was accepted.
    throw new Error(
      "catalog REQUEST_BODY names unknown check '" +
        fnName +
        "'; known checks: " +
        Object.keys(REQUEST_BODY_IMPL).join(", ")
    )
  }
  return fn
}

/**
 * Run the catalog REQUEST_BODY check for this collection, if any.
 *
 * One call site per request event, on the REQUEST hooks only. Adding a copy to
 * a model hook would not merely double it - a model hook has no body to read.
 *
 * The event name is passed through because a body rule can be create-only:
 * `decideDayBody` demands the ship-time offset on a create and lets a PATCH of
 * one other field alone (C13, step 1.16). A check that does not care about the
 * distinction simply ignores the second argument.
 *
 * @param {string} collectionName
 * @param {object} body the parsed request body
 * @param {string} event "create" or "update"
 */
function runRequestBodyChecks(collectionName, body, event) {
  var map = catalog.REQUEST_BODY || {}
  var fnName = map[collectionName]
  if (!fnName) return
  var errors = resolveRequestBodyCheck(fnName)(body, event)
  if (errors && errors.length) {
    throw new BadRequestError(errors.join("; "))
  }
}

/**
 * Verify every catalog REQUEST_BODY entry resolves. Called at boot beside the
 * AFTER_WRITE validation so a typo fails on startup rather than on the first
 * write that needed the guard.
 */
function validateRequestBodyCatalog() {
  var map = catalog.REQUEST_BODY || {}
  for (var collectionName in map) {
    if (!Object.prototype.hasOwnProperty.call(map, collectionName)) continue
    resolveRequestBodyCheck(map[collectionName])
  }
}

/**
 * The preamble both request hooks share, in one place.
 *
 * Two jobs, in this order: run the body guards, then answer whether the Plane 1
 * request checks apply to this collection at all.
 *
 * It lives HERE rather than as a helper function in denorm.pb.js because
 * PocketBase executes each hook handler in its own runtime - a function
 * declared at a .pb.js module's top level is not defined when the handler runs,
 * and every write in the instance then fails with a generic 400. Both hooks
 * used to open with the same eight lines, and the duplication gate reads
 * bodies, so a second copy is not the answer either.
 *
 * @param {*} e a create or update REQUEST event
 * @param {string} event "create" or "update"
 * @returns {boolean} true when the caller should just call e.next()
 */
function requestGate(e, event) {
  var name = e.collection.name
  runRequestBodyChecks(name, scopeLib.requestBody(e), event)
  return scopeLib.kernelSkips(name) || !scopeLib.collectionHasScopeField(e.collection)
}

module.exports = {
  REQUEST_BODY_IMPL: REQUEST_BODY_IMPL,
  resolveRequestBodyCheck: resolveRequestBodyCheck,
  runRequestBodyChecks: runRequestBodyChecks,
  validateRequestBodyCatalog: validateRequestBodyCatalog,
  requestGate: requestGate,
}
