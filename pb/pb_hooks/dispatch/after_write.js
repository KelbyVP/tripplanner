/// <reference path="../../pb_data/types.d.ts" />
/**
 * Plane 2 - the AFTER_WRITE dispatch engine (tdd-01-architecture 6.2, gap S3).
 *
 * Job: route a write to its checks, from a table. Nothing here decides who may
 * write; that is Plane 1, in scope_lib.js. Nothing here implements a check;
 * that is after_write_lib.js. This file is only the routing table plus the two
 * functions that read it.
 *
 * It used to be buried in scope_lib.js, so scope_lib carried the access kernel
 * AND the dispatch engine AND five check bodies in one 435-line file - the
 * churn hotspot Brief 12 K17 refuses to add a sixth entry to. A new AFTER_WRITE
 * check registers HERE, and its body goes in after_write_lib.js.
 *
 * Requires are relative, not `${__hooks}/...`, so this module loads from a
 * plain unit test as well as from the PocketBase JSVM.
 */

var catalog = require("../catalog.js")
var checks = require("../after_write_lib.js")

/**
 * Implementations of the catalog AFTER_WRITE checks, by name.
 * A name in catalog.js that is missing here is a bug, not a no-op.
 */
var AFTER_WRITE_IMPL = {
  assertAlbumMediaScope: checks.assertAlbumMediaScope,
  assertOccasionDayScope: checks.assertOccasionDayScope,
  assertActivityOccasionScope: checks.assertActivityOccasionScope,
  assertOutfitOccasionExists: checks.assertOutfitOccasionExists,
  // Brief 12 K17: the ashore check registers HERE, never in scope_lib.js.
  assertDayAshore: checks.assertDayAshore,
  assertPackingPlanRefsExist: checks.assertPackingPlanRefsExist,
  assertArtworkSubjectScope: checks.assertArtworkSubjectScope,
  assertCaptionSubjectScope: checks.assertCaptionSubjectScope,
  assertWalkSubjectScope: checks.assertWalkSubjectScope,
  assertTaskSourceScope: checks.assertTaskSourceScope,
  // Brief 14 K3: the security half of the check-in check. The body-key half is
  // a REQUEST_BODY entry, routed by dispatch/request_body.js - a model hook has
  // no request body to read.
  assertCheckinRefs: checks.assertCheckinRefs,
}

function resolveAfterWriteCheck(fnName) {
  var fn = AFTER_WRITE_IMPL[fnName]
  if (typeof fn !== "function") {
    // Fail loudly. Skipping silently disables an integrity guard - a typo in
    // catalog.js would let cross-scope media into an album with no error.
    throw new Error(
      "catalog AFTER_WRITE names unknown check '" +
        fnName +
        "'; known checks: " +
        Object.keys(AFTER_WRITE_IMPL).join(", ")
    )
  }
  return fn
}

/**
 * Run the catalog AFTER_WRITE check for this collection, if any.
 *
 * One call site per write, on the MODEL hook (denorm.pb.js), never on the
 * request hook as well - a check that ran on both would fire twice for an HTTP
 * write and once for an app.save(), which is two behaviours, not one.
 */
function runAfterWriteChecks(app, collectionName, record) {
  checks.ensureCatalog(app)
  var map = catalog.AFTER_WRITE || {}
  var fnName = map[collectionName]
  if (!fnName) return
  resolveAfterWriteCheck(fnName)(app, record)
}

/**
 * Verify every catalog AFTER_WRITE entry resolves. Called at boot so a typo
 * fails on startup rather than on the first write that needed the guard.
 * When app is passed, also checks PARENT_OF fields and ARTWORK_OF against
 * the live schema and style pack.
 */
function validateAfterWriteCatalog(app) {
  var map = catalog.AFTER_WRITE || {}
  for (var collectionName in map) {
    if (!Object.prototype.hasOwnProperty.call(map, collectionName)) continue
    resolveAfterWriteCheck(map[collectionName])
  }
  if (app) {
    checks.validateCatalog(app)
  }
}

module.exports = {
  AFTER_WRITE_IMPL: AFTER_WRITE_IMPL,
  resolveAfterWriteCheck: resolveAfterWriteCheck,
  runAfterWriteChecks: runAfterWriteChecks,
  validateAfterWriteCatalog: validateAfterWriteCatalog,
}
