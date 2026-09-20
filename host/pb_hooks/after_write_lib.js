/// <reference path="../pb_data/types.d.ts" />
/**
 * ON_WRITE integrity check BODIES named by catalog.AFTER_WRITE.
 *
 * This is the one home for a check body (Brief 01-05 as much as 07-09). The
 * 01-05 bodies used to sit in scope_lib.js, which made scope_lib both the
 * Plane 1 access kernel and half the Plane 2 check table - gap S3. The engine
 * that routes a collection to its check now lives in dispatch/after_write.js;
 * this file only implements.
 *
 * dispatch/after_write.js calls these from denorm.pb.js's MODEL hooks, so a
 * hook-side app.save() runs them too (C1). Checks must not need the new row id.
 */

function asId(val) {
  if (!val) return ""
  if (typeof val === "string") return val
  if (val.id) return String(val.id)
  return ""
}

function asIdList(val) {
  if (!val) return []
  var list = Array.isArray(val) ? val : [val]
  var out = []
  for (var i = 0; i < list.length; i++) {
    var id = asId(list[i])
    if (id) out.push(id)
  }
  return out
}

function userInMembers(app, scopeId, userId) {
  if (!scopeId || !userId) return false
  try {
    var members = asIdList(app.findRecordById("scopes", scopeId).get("members"))
    return members.indexOf(userId) >= 0
  } catch (err) {
    return false
  }
}

/**
 * Brief 07 A3: trip and traveler must exist.
 * Traveler.user must be a member of the plan scope.
 * Travelers stay on personal scopes; plans stay on the couple scope.
 * Trip may stay on Scope A.
 */
function assertPackingPlanRefsExist(app, record) {
  var tripId = asId(record.get("trip"))
  if (!tripId) {
    throw new BadRequestError("packing_plans.trip is required")
  }
  try {
    app.findRecordById("trips", tripId)
  } catch (err) {
    throw new BadRequestError("packing_plans.trip not found")
  }
  var travId = asId(record.get("traveler"))
  if (!travId) {
    throw new BadRequestError("packing_plans.traveler is required")
  }
  var traveler
  try {
    traveler = app.findRecordById("travelers", travId)
  } catch (err) {
    throw new BadRequestError("packing_plans.traveler not found")
  }
  var planScope = asId(record.get("scope"))
  if (!planScope) return
  var travUser = asId(traveler.get("user"))
  if (!userInMembers(app, planScope, travUser)) {
    throw new BadRequestError(
      "packing_plans.traveler is not a member of the plan scope"
    )
  }
}

/**
 * Brief 08 K4: artworks is not in PARENT_OF. The client supplies scope.
 * The subject collection must be an ARTWORK_OF key, role must be in
 * that spec's roles, the subject row must exist, and artwork.scope
 * must equal subject.scope.
 */
/**
 * One derived asset must not sit in a different scope from its subject.
 *
 * The same six failures for every asset type: the subject collection has to be
 * a key of that asset's catalog table, the role has to be one that table allows,
 * the subject id has to be given and has to resolve, and the two scopes have to
 * be present and equal. Only the table name and the noun in the message differ,
 * so `tableName` and `label` are arguments rather than a second and third copy
 * of this body - CLAUDE.md's "do not add a third copy", applied where the third
 * copy was about to be written.
 */
function assertSubjectScopeMatch(app, record, tableName, label) {
  var catalog = require(`${__hooks}/catalog.js`)
  var collection = String(record.get("subject_collection") || "")
  var table = catalog[tableName]
  if (!collection || !Object.prototype.hasOwnProperty.call(table, collection)) {
    throw new BadRequestError("subject_collection is not a key of " + tableName)
  }
  var spec = table[collection]
  var role = String(record.get("role") || "")
  var allowed = spec.roles
  if (!role || allowed.indexOf(role) < 0) {
    throw new BadRequestError("role is not in " + tableName + "[" + collection + "].roles")
  }
  var subjectId = String(record.get("subject_id") || "")
  if (!subjectId) {
    throw new BadRequestError("subject_id is required")
  }
  var subject
  try {
    subject = app.findRecordById(collection, subjectId)
  } catch (err) {
    throw new BadRequestError("subject_id not found")
  }
  var assetScope = asId(record.get("scope"))
  var subScope = asId(subject.get("scope"))
  if (!assetScope || !subScope) {
    throw new BadRequestError(label + " and subject must both have a non-empty scope")
  }
  if (assetScope !== subScope) {
    throw new BadRequestError(label + " scope must match subject scope")
  }
}

function assertArtworkSubjectScope(app, record) {
  assertSubjectScopeMatch(app, record, "ARTWORK_OF", "artwork")
}

function assertCaptionSubjectScope(app, record) {
  assertSubjectScopeMatch(app, record, "CAPTION_OF", "caption")
}

function assertWalkSubjectScope(app, record) {
  assertSubjectScopeMatch(app, record, "WALK_OF", "walk")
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
 * tasks: tie the task to the document it reminds about.
 *
 * Document is scope-equality - a task must not surface a private document's
 * existence in another scope. Traveler is existence-only, because
 * reminders_lib legitimately emits trip-scoped notices naming a
 * personal-scope traveler; trips are excluded for the same reason. Both
 * relations are optional on tasks, so an unlinked task passes.
 */
function assertTaskSourceScope(app, record) {
  var docId = asId(record.get("document"))
  if (docId) {
    var doc
    try {
      doc = app.findRecordById("documents", docId)
    } catch (err) {
      throw new BadRequestError("tasks.document not found")
    }
    if (asId(doc.get("scope")) !== asId(record.get("scope"))) {
      throw new BadRequestError(
        "task scope must equal its source document's scope"
      )
    }
  }
  var travId = asId(record.get("traveler"))
  if (travId) {
    try {
      app.findRecordById("travelers", travId)
    } catch (err) {
      throw new BadRequestError("tasks.traveler not found")
    }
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

/**
 * Brief 12 K19: the seven `days` call-time columns must hold shapes the client
 * can parse. A malformed clock is not a display bug - `parseShipHhmm` drops it
 * and the window silently disappears (K5), so the write is where it has to
 * fail. Never requires a pair on `kind=port`: an editor may save one bound.
 *
 * Field shape only. The rule lives once, in ashore_lib.validateDayAshore; this
 * body reads the record and turns the message list into the 400. Migration 013
 * deliberately declares no `min` and no format on the columns so this is the
 * single enforcer, with a single message.
 *
 * It also NORMALIZES the three clocks before validating, because a value the
 * server accepted after trimming must be the value the server stores. Without
 * that, " 16:30" is a legal stored all_aboard and the client's two readers of
 * it disagree - the diary trims and paints the row red, the strict leave-by
 * parse drops it and hides the chip. The rule stays in ashore_lib
 * (normalizeDayAshore); this body does the record.set, and it runs BEFORE
 * validation so the 400 is judged on exactly what will be stored.
 *
 * Runs on the MODEL hook, so an app.save() from a tool or another hook is
 * checked too (C1/C24), and the write happens before e.next() persists the
 * row. It reads no other row: the new row has no id yet.
 */
/**
 * TDD step 2.9, gap C29. Consent and input provenance for a likeness.
 *
 * The body is `likeness_lib.js`, the same shape `assertDayAshore` has over
 * `ashore_lib.js`: the check REGISTERS here, because CLAUDE.md keeps every
 * AFTER_WRITE name routed through one file, and the rule itself lives with the
 * vocabulary it belongs to and is the single author of its 400.
 */
function assertLikenessConsent(app, record) {
  require(`${__hooks}/likeness_lib.js`).assertLikenessConsent(app, record)
}

function assertDayAshore(app, record) {
  var ashore = require(`${__hooks}/ashore_lib.js`)
  var names = ashore.ASHORE_TIME_FIELDS.concat(["tender"]).concat(
    ashore.ASHORE_MINUTE_FIELDS
  )
  var values = {}
  var i
  for (i = 0; i < names.length; i++) {
    values[names[i]] = record.get(names[i])
  }
  var fixes = ashore.normalizeDayAshore(values)
  var fixed = Object.keys(fixes)
  for (i = 0; i < fixed.length; i++) {
    record.set(fixed[i], fixes[fixed[i]])
    values[fixed[i]] = fixes[fixed[i]]
  }
  var errors = ashore.validateDayAshore(values)
  if (errors.length) {
    throw new BadRequestError(errors.join("; "))
  }
}

/**
 * TDD step 2b.7 (gap C36): a quota target must be an expression quota_lib can
 * read, and quota_lib is the ONE author of what that means.
 *
 * Migration 019 leaves `target_expr` optional at the column deliberately, the
 * same way the Brief 12 ashore columns are left loose: the column allows a
 * shape the rule refuses, so there is one refusal with one message rather than
 * a column error and a hook error that can word the same thing two ways. An
 * empty expression is refused here, because a quota row with no target is a
 * row the engine would silently read as zero.
 */
function assertQuotaTarget(app, record) {
  var quota = require(`${__hooks}/quota_lib.js`)
  var parsed = quota.parse(record.get("target_expr"))
  if (!parsed.ok) {
    throw new BadRequestError(
      "quota_targets.target_expr: " + parsed.errors.join("; ")
    )
  }
}

/**
 * Brief 14 K3, security half: a check-in has to be about this voyage, and its
 * author has to be a person on it.
 *
 * The rule table lives once, in checkin_lib.decideCheckinRefs, which touches
 * nothing. This body does the reads and turns the message list into the 400.
 *
 * Runs on the MODEL hook, so an app.save() from a tool or another hook is
 * checked too (C1/C24) - a request-only guard would leave the whole hook-side
 * path open, and this is the check that decides whose slack number crosses a
 * scope boundary.
 *
 * Every lookup fails CLOSED. A relation that does not resolve raises here; it
 * never degrades into an empty fact that the pure table would then read as
 * "no opinion" and pass.
 */
function assertCheckinRefs(app, record) {
  var lib = require(`${__hooks}/checkin_lib.js`)
  var tripId = asId(record.get("trip"))
  var scopeId = asId(record.get("scope"))
  var dayId = asId(record.get("day"))
  var authorId = asId(record.get("created_by"))

  var facts = {
    status: record.get("status"),
    tripId: tripId,
    scopeTripId: "",
    hasDay: !!dayId,
    dayTripId: "",
    authorEmail: "",
    authorHasTravelerRow: false,
    authorIsScopeMember: false,
  }

  if (tripId) {
    try {
      app.findRecordById("trips", tripId)
    } catch (err) {
      throw new BadRequestError("checkins.trip not found")
    }
  }
  if (scopeId) {
    var scope
    try {
      scope = app.findRecordById("scopes", scopeId)
    } catch (err) {
      throw new BadRequestError("checkins.scope not found")
    }
    facts.scopeTripId = asId(scope.get("trip"))
    facts.authorIsScopeMember = userInMembers(app, scopeId, authorId)
  }
  if (dayId) {
    var day
    try {
      day = app.findRecordById("days", dayId)
    } catch (err) {
      throw new BadRequestError("checkins.day not found")
    }
    facts.dayTripId = asId(day.get("trip"))
  }
  if (authorId) {
    var author
    try {
      author = app.findRecordById("users", authorId)
    } catch (err) {
      throw new BadRequestError("checkins.created_by not found")
    }
    facts.authorEmail = author.get("email")
    facts.authorHasTravelerRow = hasTravelerRow(app, authorId)
  }

  var errors = lib.decideCheckinRefs(facts)
  if (errors.length) {
    throw new BadRequestError(errors.join("; "))
  }
}

/**
 * Is this user a traveler on the voyage at all (K16, server half)?
 *
 * Existence-only, and deliberately not scope-matched: travelers rows sit on the
 * PERSONAL scopes (D, E, C in the reference trip) while a check-in sits on the
 * couple or party scope, so a scope-equal test would refuse every real
 * traveler. What it excludes is a login with no traveler row at all - a service
 * account, or a scope member added for one document.
 *
 * Fails CLOSED: an app that cannot answer is not an app that answered "yes".
 */
function hasTravelerRow(app, userId) {
  if (!userId) return false
  if (!app || typeof app.findRecordsByFilter !== "function") {
    throw new BadRequestError("checkins: travelers lookup unavailable")
  }
  var rows = app.findRecordsByFilter("travelers", "user = {:user}", "", 1, 0, {
    user: userId,
  })
  return !!(rows && rows.length)
}

function collectionFieldNames(col) {
  if (Array.isArray(col.fieldNames)) return col.fieldNames.slice()
  var names = []
  var fields = col.fields
  var n = fields && fields.length
  if (!n) return names
  for (var i = 0; i < n; i++) {
    var fname = fields[i] && fields[i].name
    if (fname) names.push(fname)
  }
  return names
}

function fieldExists(col, name) {
  try {
    if (col.fields && typeof col.fields.getByName === "function") {
      return !!col.fields.getByName(name)
    }
  } catch (err) {
    return false
  }
  return collectionFieldNames(col).indexOf(name) >= 0
}

function validateParentOf(app) {
  var catalog = require(`${__hooks}/catalog.js`)
  var table = catalog.PARENT_OF
  var childNames = Object.keys(table)
  for (var i = 0; i < childNames.length; i++) {
    var childName = childNames[i]
    var meta = table[childName]
    var child
    try {
      child = app.findCollectionByNameOrId(childName)
    } catch (err) {
      throw new Error(
        "PARENT_OF." + childName + " collection is missing: " + err
      )
    }
    try {
      app.findCollectionByNameOrId(meta.collection)
    } catch (err) {
      throw new Error(
        "PARENT_OF." +
          childName +
          " parent collection '" +
          meta.collection +
          "' is missing"
      )
    }
    if (!fieldExists(child, meta.field)) {
      throw new Error(
        "PARENT_OF." + childName + " field '" + meta.field + "' is missing"
      )
    }
  }
}

function schemaForArtworkOf(app, table) {
  var schema = {}
  var keys = Object.keys(table)
  for (var i = 0; i < keys.length; i++) {
    var name = keys[i]
    var spec = table[name]
    var col
    try {
      col = app.findCollectionByNameOrId(name)
    } catch (err) {
      continue
    }
    var fields = collectionFieldNames(col)
    var toCheck = [].concat(spec.facts, spec.subjectKey, ["scope"])
    for (var f = 0; f < toCheck.length; f++) {
      var fname = toCheck[f]
      if (fields.indexOf(fname) >= 0) continue
      if (fieldExists(col, fname)) fields.push(fname)
    }
    var hasScope = fields.indexOf("scope") >= 0
    if (!hasScope) hasScope = fieldExists(col, "scope")
    schema[name] = {
      fields: fields,
      hasScope: hasScope,
    }
  }
  return schema
}

function validateArtworkOfCatalog(app) {
  var catalog = require(`${__hooks}/catalog.js`)
  var promptLib = require(`${__hooks}/artwork_prompt_lib.js`)
  var pack = require(`${__hooks}/artwork_style_pack.js`)
  var result = promptLib.validateArtworkOf(
    catalog.ARTWORK_OF,
    schemaForArtworkOf(app, catalog.ARTWORK_OF),
    pack
  )
  if (!result.ok) {
    throw new Error("ARTWORK_OF: " + result.issues.join("; "))
  }
}

/**
 * The live schema, as a function the pipeline contract can question:
 * name -> string[] of field names, or null when the collection is absent.
 */
function schemaReader(app) {
  return function (name) {
    var col
    try {
      col = app.findCollectionByNameOrId(name)
    } catch (err) {
      return null
    }
    if (!col) return null
    return collectionFieldNames(col)
  }
}

/**
 * The boot guard for invariant I3.
 *
 * A descriptor is a PROMISE about a collection and a catalog table; this is
 * where the promise is checked against what the migrations actually built. It
 * is the check that was missing when `captions` shipped without the autodate
 * pair every caption comparator sorts on: the promise lived in one file, the
 * schema in another, and nothing compared them, so the pipeline went silently
 * wrong instead of loudly refusing to start.
 *
 * Every descriptor is checked against the schema; every WIRED descriptor also
 * has its catalog table checked, row by row, so a subject type added with a
 * slot missing cannot enqueue a half-built asset.
 */
function validateDescriptors(app) {
  var contract = require(`${__hooks}/pipeline/contract.js`)
  var descriptors = require(`${__hooks}/pipeline/descriptors.js`)
  var catalog = require(`${__hooks}/catalog.js`)
  var schemaOf = schemaReader(app)
  var all = descriptors.ALL
  for (var i = 0; i < all.length; i++) {
    contract.assertAgainstSchema(all[i], schemaOf)
  }
  var wired = descriptors.ENQUEUE
  for (var w = 0; w < wired.length; w++) {
    var d = wired[w]
    contract.assertCatalogTable(
      d,
      catalog[d.catalogTable],
      schemaOf,
      require(`${__hooks}/` + d.packModule)
    )
  }
}

var catalogChecked = false

function collectionsReady(app) {
  try {
    app.findCollectionByNameOrId("scopes")
    return true
  } catch (err) {
    return false
  }
}

function validateCatalog(app) {
  if (!app) return
  if (!collectionsReady(app)) return
  validateParentOf(app)
  validateArtworkOfCatalog(app)
  validateDescriptors(app)
  catalogChecked = true
}

function ensureCatalog(app) {
  if (catalogChecked) return
  validateCatalog(app)
}


/**
 * TDD step 1.9 (gap C42): `conflicts.participants` is denormalized from
 * `versions[].by`.
 *
 * A hook must own this field, because the T6 rule REFERENCES it: a conflict row
 * whose `participants` nobody fills evaluates the rule against an empty
 * relation and is invisible to the very people contesting it. Contract 6's rule
 * of thumb, applied.
 */
function assertConflictParticipants(app, record) {
  var sync = require(`${__hooks}/sync_lib.js`)
  var packLib = require(`${__hooks}/pack_lib.js`)
  var decided = sync.decideConflictRow({
    versions: packLib.recordValue(record, "versions"),
  })
  if (decided.errors.length) {
    throw new BadRequestError(decided.errors.join("; "))
  }
  record.set("participants", decided.participants)
  record.set(
    "contested_fields",
    sync.contestedAfter(packLib.recordValue(record, "contested_fields"), [])
  )
}

/**
 * TDD step 1.18 (gap C28): a `sources` row declares a licence it may be stored
 * under.
 *
 * The columns are optional in migration 020 so this is the single author of the
 * refusal, and license_lib.js is the single author of what a licence means -
 * the export chokepoint reads the same table.
 *
 * `sources` is UNSCOPED, so this check runs only because dispatch/kernel.js
 * asks Plane 2 about every non-system collection rather than only about the
 * scoped ones. It used to ask only about the scoped ones, which would have made
 * this entry a table row nothing ever called.
 */
function assertSourceLicense(app, record) {
  var license = require(`${__hooks}/license_lib.js`)
  var errors = license.decideSourceLicense({
    license: record.get("license"),
    license_url: record.get("license_url"),
    attribution: record.get("attribution"),
  })
  if (errors.length) throw new BadRequestError(errors.join("; "))
}

/**
 * TDD step 1.20 (gap S12): the per-trip packing states are legal values.
 *
 * `items.state` was a select column, so PocketBase refused an unknown value.
 * The states live in a json map on `packing_plans` now, and json refuses
 * nothing, so the vocabulary needs an author again - packing_helpers holds it.
 */
function assertPackingItemStates(app, record) {
  // pack_lib and NOT packing_helpers: the helpers file pulls the whole
  // recommender chain (climate, attributes, covers, validate, the NCL stub) in
  // behind it, and a boot-time hook has no business loading a packing engine to
  // check four strings.
  var packLib = require(`${__hooks}/pack_lib.js`)
  var errors = packLib.decideItemStates({
    item_states: packLib.recordValue(record, "item_states"),
  })
  if (errors.length) throw new BadRequestError(errors.join("; "))
}

/**
 * Brief 20 K23: Rebuild InTown windows on days write.
 */
function rebuildInTownWindows(app, record) {
  var intownLib = require("./intown_lib.js")
  return intownLib.rebuildInTownWindows(app, record)
}

module.exports = {
  rebuildInTownWindows: rebuildInTownWindows,
  assertPackingItemStates: assertPackingItemStates,
  assertConflictParticipants: assertConflictParticipants,
  assertSourceLicense: assertSourceLicense,
  assertPackingPlanRefsExist: assertPackingPlanRefsExist,
  assertSubjectScopeMatch: assertSubjectScopeMatch,
  assertArtworkSubjectScope: assertArtworkSubjectScope,
  assertCaptionSubjectScope: assertCaptionSubjectScope,
  assertWalkSubjectScope: assertWalkSubjectScope,
  assertAlbumMediaScope: assertAlbumMediaScope,
  assertTaskSourceScope: assertTaskSourceScope,
  assertChildParentScopeEqual: assertChildParentScopeEqual,
  assertOccasionDayScope: assertOccasionDayScope,
  assertActivityOccasionScope: assertActivityOccasionScope,
  assertOutfitOccasionExists: assertOutfitOccasionExists,
  assertDayAshore: assertDayAshore,
  assertQuotaTarget: assertQuotaTarget,
  assertLikenessConsent: assertLikenessConsent,
  assertCheckinRefs: assertCheckinRefs,
  hasTravelerRow: hasTravelerRow,
  validateParentOf: validateParentOf,
  validateArtworkOfCatalog: validateArtworkOfCatalog,
  validateDescriptors: validateDescriptors,
  validateCatalog: validateCatalog,
  ensureCatalog: ensureCatalog,
}
