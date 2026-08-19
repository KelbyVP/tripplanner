/// <reference path="../pb_data/types.d.ts" />
/**
 * AFTER_WRITE dispatch engine and parent-scope copy.
 * Load via require(`${__hooks}/dispatch_lib.js`) inside each callback.
 */

function asId(val) {
  return require(`${__hooks}/access_lib.js`).asId(val)
}

function parentScope(app, collectionName, record) {
  var catalog = require(`${__hooks}/catalog.js`)
  var meta = catalog.PARENT_OF[collectionName]
  if (!meta) return null
  var parentId = asId(record.get(meta.field))
  if (!parentId) return null
  var parent = app.findRecordById(meta.collection, parentId)
  return asId(parent.get("scope"))
}

function collectionHasScopeField(collection) {
  try {
    return !!collection.fields.getByName("scope")
  } catch (err) {
    return false
  }
}

function assertAlbumMediaScope(app, record) {
  var albumId = asId(record.get("album"))
  var memoryId = asId(record.get("memory"))
  if (!albumId || !memoryId) return
  var album = app.findRecordById("albums", albumId)
  var memory = app.findRecordById("memories", memoryId)
  var albumScope = asId(album.get("scope"))
  var memoryScope = asId(memory.get("scope"))
  if (albumScope && memoryScope && albumScope !== memoryScope) {
    throw new BadRequestError(
      "album_media memory must share the album scope (promote/copy first)"
    )
  }
}

/**
 * Fail-closed: parent exists; child and parent scopes both required and equal.
 * Brief 05 K18 occasion/activity path.
 */
function assertChildParentScopeEqual(
  app,
  record,
  parentField,
  parentCollection,
  childLabel
) {
  var parentId = asId(record.get(parentField))
  if (!parentId) {
    throw new BadRequestError(childLabel + "." + parentField + " is required")
  }
  var parent
  try {
    parent = app.findRecordById(parentCollection, parentId)
  } catch (err) {
    throw new BadRequestError(childLabel + "." + parentField + " not found")
  }
  var parentScope = asId(parent.get("scope"))
  var childScope = asId(record.get("scope"))
  if (!parentScope || !childScope) {
    throw new BadRequestError(
      childLabel + " and parent must both have a non-empty scope"
    )
  }
  if (parentScope !== childScope) {
    throw new BadRequestError(
      childLabel + " scope must match parent scope (cannot re-parent across scopes)"
    )
  }
}

function assertOccasionDayScope(app, record) {
  assertChildParentScopeEqual(app, record, "day", "days", "occasion")
}

function assertActivityOccasionScope(app, record) {
  assertChildParentScopeEqual(app, record, "occasion", "occasions", "activity")
}

/**
 * Brief 05 K4/K18: outfit.occasion must exist; scopes may differ
 * (private wardrobe on shared trip occasion).
 */
function assertOutfitOccasionExists(app, record) {
  var occId = asId(record.get("occasion"))
  if (!occId) {
    throw new BadRequestError("outfit.occasion is required")
  }
  try {
    app.findRecordById("occasions", occId)
  } catch (err) {
    throw new BadRequestError("outfit.occasion not found")
  }
}

function assertPackingPlanRefsExist(app, record) {
  return require(`${__hooks}/after_write_lib.js`).assertPackingPlanRefsExist(
    app,
    record
  )
}

function assertPackingItemStateRefsExist(app, record) {
  return require(`${__hooks}/after_write_lib.js`).assertPackingItemStateRefsExist(
    app,
    record
  )
}

function assertArtworkSubjectScope(app, record) {
  return require(`${__hooks}/after_write_lib.js`).assertArtworkSubjectScope(
    app,
    record
  )
}

function assertCaptionSubjectScope(app, record) {
  return require(`${__hooks}/after_write_lib.js`).assertCaptionSubjectScope(
    app,
    record
  )
}

function assertQuotaTargetExpression(app, record) {
  return require(`${__hooks}/after_write_lib.js`).assertQuotaTargetExpression(
    app,
    record
  )
}

function maintainConflictParticipants(app, record) {
  return require(`${__hooks}/after_write_lib.js`).maintainConflictParticipants(
    app,
    record
  )
}

function assertDaySegmentTimeOffset(app, record, e) {
  return require(`${__hooks}/after_write_lib.js`).assertDaySegmentTimeOffset(
    app,
    record,
    e
  )
}

function assertSourceLicenseFields(app, record, e) {
  return require(`${__hooks}/after_write_lib.js`).assertSourceLicenseFields(
    app,
    record,
    e
  )
}

function assertFactSourceAttribution(app, record, e) {
  return require(`${__hooks}/after_write_lib.js`).assertFactSourceAttribution(
    app,
    record,
    e
  )
}

/**
 * Implementations of the catalog AFTER_WRITE checks, by name.
 * A name in catalog.js that is missing here is a bug, not a no-op.
 */
var AFTER_WRITE_IMPL = {
  assertAlbumMediaScope: assertAlbumMediaScope,
  assertOccasionDayScope: assertOccasionDayScope,
  assertActivityOccasionScope: assertActivityOccasionScope,
  assertOutfitOccasionExists: assertOutfitOccasionExists,
  assertPackingPlanRefsExist: assertPackingPlanRefsExist,
  assertPackingItemStateRefsExist: assertPackingItemStateRefsExist,
  assertArtworkSubjectScope: assertArtworkSubjectScope,
  assertCaptionSubjectScope: assertCaptionSubjectScope,
  assertQuotaTargetExpression: assertQuotaTargetExpression,
  maintainConflictParticipants: maintainConflictParticipants,
  assertDaySegmentTimeOffset: assertDaySegmentTimeOffset,
  assertSourceLicenseFields: assertSourceLicenseFields,
  assertFactSourceAttribution: assertFactSourceAttribution,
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

/** Run catalog AFTER_WRITE check for this collection, if any. */
function runAfterWriteChecks(app, collectionName, record, e) {
  require(`${__hooks}/after_write_lib.js`).ensureCatalog(app)
  var catalog = require(`${__hooks}/catalog.js`)
  var map = catalog.AFTER_WRITE || {}
  var fnName = map[collectionName]
  if (!fnName) return
  resolveAfterWriteCheck(fnName)(app, record, e)
}

/**
 * Verify every catalog AFTER_WRITE entry resolves. Called at boot so a typo
 * fails on startup rather than on the first write that needed the guard.
 * When app is passed, also checks PARENT_OF fields and ARTWORK_OF against
 * the live schema and style pack.
 */
function validateAfterWriteCatalog(app) {
  var catalog = require(`${__hooks}/catalog.js`)
  var map = catalog.AFTER_WRITE || {}
  for (var collectionName in map) {
    if (!Object.prototype.hasOwnProperty.call(map, collectionName)) continue
    resolveAfterWriteCheck(map[collectionName])
  }
  if (app) {
    require(`${__hooks}/after_write_lib.js`).validateCatalog(app)
  }
}

module.exports = {
  parentScope: parentScope,
  collectionHasScopeField: collectionHasScopeField,
  assertAlbumMediaScope: assertAlbumMediaScope,
  assertChildParentScopeEqual: assertChildParentScopeEqual,
  assertOccasionDayScope: assertOccasionDayScope,
  assertActivityOccasionScope: assertActivityOccasionScope,
  assertOutfitOccasionExists: assertOutfitOccasionExists,
  assertPackingPlanRefsExist: assertPackingPlanRefsExist,
  assertPackingItemStateRefsExist: assertPackingItemStateRefsExist,
  assertArtworkSubjectScope: assertArtworkSubjectScope,
  assertCaptionSubjectScope: assertCaptionSubjectScope,
  assertQuotaTargetExpression: assertQuotaTargetExpression,
  maintainConflictParticipants: maintainConflictParticipants,
  assertDaySegmentTimeOffset: assertDaySegmentTimeOffset,
  assertSourceLicenseFields: assertSourceLicenseFields,
  assertFactSourceAttribution: assertFactSourceAttribution,
  runAfterWriteChecks: runAfterWriteChecks,
  validateAfterWriteCatalog: validateAfterWriteCatalog,
  AFTER_WRITE_IMPL: AFTER_WRITE_IMPL,
}
