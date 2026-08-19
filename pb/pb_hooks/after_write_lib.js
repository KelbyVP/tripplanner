/// <reference path="../pb_data/types.d.ts" />
/**
 * ON_WRITE integrity checks named by catalog.AFTER_WRITE.
 * denorm.pb.js calls these on the create/update request, before e.next().
 * Checks must not need the new row id.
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

var PACKING_ITEM_STATES = { owned: true, to_buy: true, packed: true, worn: true }

function assertPackingItemStateRefsExist(app, record) {
  var planId = asId(record.get("packing_plan"))
  if (!planId) {
    throw new BadRequestError("packing_item_states.packing_plan not found")
  }
  var plan
  try {
    plan = app.findRecordById("packing_plans", planId)
  } catch (err) {
    throw new BadRequestError("packing_item_states.packing_plan not found")
  }
  var itemId = asId(record.get("item"))
  if (!itemId) {
    throw new BadRequestError("packing_item_states.item not found")
  }
  var item
  try {
    item = app.findRecordById("items", itemId)
  } catch (err) {
    throw new BadRequestError("packing_item_states.item not found")
  }
  var itemScope = asId(item.get("scope"))
  var planScope = asId(plan.get("scope"))
  if (itemScope !== planScope) {
    throw new BadRequestError("packing_item_states.item scope mismatch")
  }
  var itemTrav = asId(item.get("traveler"))
  var planTrav = asId(plan.get("traveler"))
  if (itemTrav && itemTrav !== planTrav) {
    throw new BadRequestError("packing_item_states.traveler mismatch")
  }
  var state = String(record.get("state") || "")
  if (!PACKING_ITEM_STATES[state]) {
    throw new BadRequestError(
      "packing_item_states.state must be owned, to_buy, packed, or worn"
    )
  }
}

/**
 * Brief 08 K4: artworks is not in PARENT_OF. The client supplies scope.
 * The subject collection must be a known artwork subject. Role must be
 * in that spec's roles. The subject row must exist, and artwork.scope
 * must equal subject.scope.
 */
function assertArtworkSubjectScope(app, record) {
  var catalog = require(`${__hooks}/catalog.js`)
  var collection = String(record.get("subject_collection") || "")
  var spec =
    ((catalog.ARTWORK_OF || {})[collection]) ||
    ((catalog.TRYON_OF || {})[collection])
  if (!collection || !spec) {
    throw new BadRequestError(
      "subject_collection is not a known artwork subject"
    )
  }
  var role = String(record.get("role") || "")
  var allowed = spec.roles
  if (!role || allowed.indexOf(role) < 0) {
    throw new BadRequestError("role is not in the subject spec")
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
  var artScope = asId(record.get("scope"))
  var subScope = asId(subject.get("scope"))
  if (!artScope || !subScope) {
    throw new BadRequestError(
      "artwork and subject must both have a non-empty scope"
    )
  }
  if (artScope !== subScope) {
    throw new BadRequestError("artwork scope must match subject scope")
  }
}

function assertQuotaTargetExpression(app, record) {
  var lib = require(`${__hooks}/quota_target_lib.js`)
  var raw = record.get("target")
  try {
    lib.parseTarget(raw)
  } catch (err) {
    var msg = err && err.message ? String(err.message) : String(err)
    throw new BadRequestError(msg)
  }
}

// PocketBase JSON fields arrive as JSONRaw bytes, not a parsed array.
function coerceJsonRaw(value) {
  if (value == null) return value
  if (value && typeof value.string === "function") {
    try {
      return String(value.string())
    } catch (err) {
      return value
    }
  }
  if (Array.isArray(value) && value.length > 0) {
    var allBytes = true
    for (var i = 0; i < value.length; i++) {
      if (typeof value[i] !== "number") {
        allBytes = false
        break
      }
    }
    if (allBytes) {
      var text = ""
      for (var j = 0; j < value.length; j++) {
        text += String.fromCharCode(value[j])
      }
      var ch = text.charAt(0)
      if (ch === "{" || ch === "[") return text
    }
  }
  return value
}

function parseConflictVersions(raw) {
  raw = coerceJsonRaw(raw)
  if (raw == null || raw === "") return []
  if (typeof raw === "string") {
    try {
      raw = JSON.parse(raw)
    } catch (err) {
      throw new BadRequestError("conflicts.versions must be an array")
    }
  }
  if (!Array.isArray(raw)) {
    throw new BadRequestError("conflicts.versions must be an array")
  }
  return raw
}

// participants is the union of versions[].by, not scope membership.
function maintainConflictParticipants(app, record) {
  var versions = parseConflictVersions(record.get("versions"))
  var ids = []
  var seen = {}
  for (var i = 0; i < versions.length; i++) {
    var ver = versions[i]
    if (!ver || typeof ver !== "object" || Array.isArray(ver)) {
      throw new BadRequestError("conflicts.versions entries must be objects")
    }
    var rawBy = ver.by
    if (rawBy == null || rawBy === "") continue
    var by = asId(rawBy)
    if (!by) {
      throw new BadRequestError("conflicts.versions[].by is not a user id")
    }
    if (seen[by]) continue
    seen[by] = true
    ids.push(by)
  }
  if (ids.length > 50) {
    throw new BadRequestError("conflicts.participants exceeds 50")
  }
  record.set("participants", ids)
}

function assertDaySegmentTimeOffset(app, record, e) {
  var scope = require(`${__hooks}/access_membership_lib.js`)
  var offset = require(`${__hooks}/days_offset_lib.js`)
  var body = scope.requestBody(e)
  var create = false
  if (e && typeof e.requestInfo === "function") {
    try {
      var info = e.requestInfo()
      if (info && String(info.method || "").toUpperCase() === "POST") {
        create = true
      }
    } catch (err) {}
  }
  var result = offset.assertOffsetPresent(body, { create: create })
  if (!result.ok) {
    throw new BadRequestError(result.error)
  }
}

function isCreateRequest(e) {
  if (e && typeof e.requestInfo === "function") {
    try {
      var info = e.requestInfo()
      if (info && String(info.method || "").toUpperCase() === "POST") {
        return true
      }
    } catch (err) {}
  }
  return false
}

function readSourceField(record, name) {
  if (!record || typeof record.get !== "function") return ""
  try {
    return record.get(name)
  } catch (err) {
    return ""
  }
}

function assertBoolKey(body, name, required) {
  if (!body || !Object.prototype.hasOwnProperty.call(body, name)) {
    if (required) throw new BadRequestError("sources." + name + " is required")
    return
  }
  if (typeof body[name] !== "boolean") {
    throw new BadRequestError("sources." + name + " is required")
  }
}

function assertSourceLicenseFields(app, record, e) {
  var licenseLib = require(`${__hooks}/license_lib.js`)
  var scope = require(`${__hooks}/access_membership_lib.js`)
  var body = scope.requestBody(e)
  var create = isCreateRequest(e)
  assertBoolKey(body, "may_store_raw", create)
  assertBoolKey(body, "may_redistribute", create)
  if (create) return
  var src = {
    license: readSourceField(record, "license"),
    attribution: readSourceField(record, "attribution"),
  }
  if (!(licenseLib.requiresAttribution(src) && !licenseLib.attributionFor(src))) {
    return
  }
  if (!app || typeof app.findRecordsByFilter !== "function") {
    throw new Error("sources: findRecordsByFilter unavailable")
  }
  var cited
  try {
    cited = app.findRecordsByFilter(
      "facts",
      "source.id ?= {:id}",
      "",
      1,
      0,
      { id: record.id }
    )
  } catch (err) {
    throw err
  }
  if (cited && cited.length > 0) {
    throw new BadRequestError("source attribution is required")
  }
}

function assertFactSourceAttribution(app, record) {
  var licenseLib = require(`${__hooks}/license_lib.js`)
  var ids = asIdList(record.get("source"))
  if (!ids.length) return
  for (var i = 0; i < ids.length; i++) {
    var id = ids[i]
    var sourceRow
    try {
      sourceRow = app.findRecordById("sources", id)
    } catch (err) {
      throw new BadRequestError("facts.source not found")
    }
    if (!sourceRow) {
      throw new BadRequestError("facts.source not found")
    }
    var src = {
      license: readSourceField(sourceRow, "license"),
      attribution: readSourceField(sourceRow, "attribution"),
    }
    if (licenseLib.requiresAttribution(src) && !licenseLib.attributionFor(src)) {
      throw new BadRequestError("source attribution is required")
    }
  }
}

function assertCaptionSubjectScope(app, record) {
  var catalog = require(`${__hooks}/catalog.js`)
  var collection = String(record.get("subject_collection") || "")
  var table = catalog.CAPTION_OF
  if (!collection || !Object.prototype.hasOwnProperty.call(table, collection)) {
    throw new BadRequestError(
      "subject_collection is not a key of CAPTION_OF"
    )
  }
  var spec = table[collection]
  var role = String(record.get("role") || "")
  var allowed = spec.roles
  if (!role || allowed.indexOf(role) < 0) {
    throw new BadRequestError("role is not in CAPTION_OF[" + collection + "].roles")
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
  var capScope = asId(record.get("scope"))
  var subScope = asId(subject.get("scope"))
  if (!capScope || !subScope) {
    throw new BadRequestError(
      "caption and subject must both have a non-empty scope"
    )
  }
  if (capScope !== subScope) {
    throw new BadRequestError("caption scope must match subject scope")
  }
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

function validateExportOf() {
  var catalog = require(`${__hooks}/catalog.js`)
  var table = catalog.EXPORT_OF
  if (!table || typeof table !== "object") {
    throw new Error("EXPORT_OF is missing")
  }
  var names = Object.keys(table)
  for (var i = 0; i < names.length; i++) {
    var cls = table[names[i]]
    if (cls !== "shareable" && cls !== "scoped-only" && cls !== "never") {
      throw new Error("EXPORT_OF." + names[i] + " has unknown class " + cls)
    }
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
  validateExportOf()
  catalogChecked = true
}

function ensureCatalog(app) {
  if (catalogChecked) return
  validateCatalog(app)
}

module.exports = {
  assertPackingPlanRefsExist: assertPackingPlanRefsExist,
  assertPackingItemStateRefsExist: assertPackingItemStateRefsExist,
  assertArtworkSubjectScope: assertArtworkSubjectScope,
  assertCaptionSubjectScope: assertCaptionSubjectScope,
  assertDaySegmentTimeOffset: assertDaySegmentTimeOffset,
  assertSourceLicenseFields: assertSourceLicenseFields,
  assertFactSourceAttribution: assertFactSourceAttribution,
  assertQuotaTargetExpression: assertQuotaTargetExpression,
  maintainConflictParticipants: maintainConflictParticipants,
  validateParentOf: validateParentOf,
  validateArtworkOfCatalog: validateArtworkOfCatalog,
  validateExportOf: validateExportOf,
  validateCatalog: validateCatalog,
  ensureCatalog: ensureCatalog,
}
