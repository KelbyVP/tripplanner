/// <reference path="../pb_data/types.d.ts" />
/**
 * Three-way merge for POST /api/tp/sync/push. The wired hook stays thin.
 * Merge stays on the route so it can see base_rev and changed.
 */

var MSG_SKIP_ROUTE = "this collection updates through POST /api/tp/sync/push"
var MSG_DELETES = "deletes are not enabled"
var MSG_SUPERUSER = "sync push requires a user session"

var MERGE_SUBJECTS = {
  trips: true,
  segments: true,
  days: true,
  occasions: true,
  activities: true,
  travelers: true,
  documents: true,
  med_plans: true,
  tasks: true,
  expenses: true,
  cash_plans: true,
  items: true,
  outfits: true,
  attribute_packs: true,
  quota_targets: true,
  memories: true,
  albums: true,
  album_media: true,
  packing_plans: true,
  album_exclusions: true,
  share_proposals: true,
}

var COLLECTION_TEMPLATE = {
  trips: "T1",
  segments: "T1",
  days: "T1",
  occasions: "T1",
  activities: "T1",
  travelers: "T1",
  documents: "T2",
  med_plans: "T2",
  tasks: "T1",
  expenses: "T2",
  cash_plans: "T1",
  items: "T1",
  outfits: "T1",
  attribute_packs: "T3",
  quota_targets: "T3",
  memories: "T4",
  albums: "T1",
  album_media: "T1",
  packing_plans: "T1",
  album_exclusions: "T1",
  share_proposals: "T4",
}

var SERVER_OWNED = {
  id: true,
  scope: true,
  created_by: true,
  rev: true,
  contested_fields: true,
  created: true,
  updated: true,
  collectionId: true,
  collectionName: true,
  expand: true,
}

function asId(val) {
  if (!val) return ""
  if (typeof val === "string") return val
  if (val.id) return String(val.id)
  return ""
}

function asIdList(val) {
  if (!val) return []
  if (!Array.isArray(val)) {
    if (typeof val === "string") val = [val]
    else if (val.id) val = [val]
    else return []
  }
  var out = []
  for (var i = 0; i < val.length; i++) {
    var v = val[i]
    if (!v) continue
    if (typeof v === "string") out.push(v)
    else if (v.id) out.push(String(v.id))
  }
  return out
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

function inList(val, id) {
  var ids = asIdList(val)
  for (var i = 0; i < ids.length; i++) {
    if (ids[i] === id) return true
  }
  return false
}

function asStringList(val) {
  val = coerceJsonRaw(val)
  if (val == null || val === "") return []
  if (typeof val === "string") {
    try {
      val = JSON.parse(val)
    } catch (err) {
      return []
    }
  }
  if (!val || typeof val !== "object" || typeof val.length !== "number") {
    return []
  }
  var out = []
  for (var i = 0; i < val.length; i++) {
    if (val[i] == null || val[i] === "") continue
    out.push(String(val[i]))
  }
  return out
}

function isRelationShape(val) {
  if (!val || typeof val !== "object" || !val.id) return false
  var keys = Object.keys(val)
  for (var i = 0; i < keys.length; i++) {
    var k = keys[i]
    if (
      k !== "id" &&
      k !== "collectionId" &&
      k !== "collectionName" &&
      k !== "expand"
    ) {
      return false
    }
  }
  return true
}

function normalizeValue(val) {
  if (val === undefined || val === null) return val
  if (typeof val === "object") {
    if (Array.isArray(val)) {
      var arr = []
      for (var i = 0; i < val.length; i++) arr.push(normalizeValue(val[i]))
      return arr
    }
    if (val instanceof Date) return val.toISOString()
    if (typeof val.isZero === "function" || typeof val.string === "function") {
      try {
        if (typeof val.isZero === "function" && val.isZero()) return val
      } catch (err2) {}
      try {
        if (typeof val.string === "function") return normalizeValue(val.string())
      } catch (err3) {}
    }
    if (val.id && isRelationShape(val)) return String(val.id)
    var keys = Object.keys(val)
    keys.sort()
    var out = {}
    for (var j = 0; j < keys.length; j++) {
      out[keys[j]] = normalizeValue(val[keys[j]])
    }
    return out
  }
  if (typeof val === "string" && /^\d{4}-\d{2}-\d{2}/.test(val)) {
    var parsed = Date.parse(String(val).replace(" ", "T"))
    if (!isNaN(parsed)) return new Date(parsed).toISOString()
  }
  return val
}

function valuesEqual(a, b) {
  if (a === b) return true
  var na = normalizeValue(a)
  var nb = normalizeValue(b)
  if (na === nb) return true
  if (na == null || nb == null) return na === nb
  if (typeof na !== "object" || typeof nb !== "object") return false
  return JSON.stringify(na) === JSON.stringify(nb)
}

function mergeField(args) {
  args = args || {}
  if (args.alreadyContested) return "conflict"
  var baseRev = Number(args.baseRev) || 0
  var serverRev = Number(args.serverRev) || 0
  if (args.deleted) {
    if (baseRev === serverRev) return "delete_applied"
    return "delete_conflict"
  }
  if (baseRev < serverRev && args.serverDeleted) return "delete_conflict"
  if (baseRev === serverRev) return "applied"
  if (baseRev < serverRev) {
    if (valuesEqual(args.serverValue, args.baseValue)) return "applied"
    if (valuesEqual(args.incomingValue, args.serverValue)) return "convergent"
    return "conflict"
  }
  return "conflict"
}

function fileFieldNames(col) {
  var names = []
  if (!col || !col.fields) return names
  var fields = col.fields
  var n = fields.length || 0
  for (var i = 0; i < n; i++) {
    var f = fields[i]
    if (!f) continue
    if (String(f.type || "").toLowerCase() === "file" && f.name) {
      names.push(String(f.name))
    }
  }
  return names
}

function parsePushRequest(body, col) {
  body = body || {}
  var collection = String(body.collection || "").trim()
  if (!collection) return { ok: false, error: "collection is required" }
  if (!MERGE_SUBJECTS[collection]) {
    return { ok: false, error: "collection is not a merge subject" }
  }
  var uuid = String(body.uuid || "").trim()
  if (!uuid) return { ok: false, error: "uuid is required" }
  var user_id = String(body.user_id || "").trim()
  if (!user_id) return { ok: false, error: "user_id is required" }
  var device_id = String(body.device_id || "").trim()
  if (!device_id) return { ok: false, error: "device_id is required" }
  var base_rev = body.base_rev
  if (
    typeof base_rev !== "number" ||
    !isFinite(base_rev) ||
    Math.floor(base_rev) !== base_rev ||
    base_rev < 0
  ) {
    return { ok: false, error: "base_rev is required" }
  }
  var deleted = body.deleted === true
  var changed = body.changed
  if (!changed || typeof changed !== "object" || Array.isArray(changed)) {
    if (deleted) changed = {}
    else return { ok: false, error: "changed is required" }
  }
  if (!deleted && Object.keys(changed).length === 0) {
    return { ok: false, error: "changed is empty" }
  }
  var keys = Object.keys(changed)
  var i
  for (i = 0; i < keys.length; i++) {
    if (SERVER_OWNED[keys[i]]) {
      // Create may name scope. Update must not.
      if (keys[i] === "scope" && base_rev === 0) continue
      return {
        ok: false,
        error: "changed contains server-owned field " + keys[i],
      }
    }
  }
  var files = fileFieldNames(col)
  for (i = 0; i < keys.length; i++) {
    if (files.indexOf(keys[i]) >= 0) {
      return { ok: false, error: "file fields cannot be pushed" }
    }
  }
  var base_json = body.base_json
  if (base_json == null) base_json = {}
  else if (typeof base_json !== "object" || Array.isArray(base_json)) {
    return { ok: false, error: "base_json must be an object" }
  }
  var updated_at = body.updated_at == null ? "" : String(body.updated_at)
  return {
    ok: true,
    collection: collection,
    uuid: uuid,
    user_id: user_id,
    device_id: device_id,
    updated_at: updated_at,
    deleted: deleted,
    base_rev: base_rev,
    changed: changed,
    base_json: base_json,
  }
}

function readBody(e) {
  try {
    if (e && e.requestInfo) {
      var info = e.requestInfo()
      if (info && info.body) return info.body
    }
  } catch (err) {}
  return {}
}

function loadById(app, col, id) {
  try {
    return app.findRecordById(col, id)
  } catch (err) {
    return null
  }
}

function findConflict(app, entityRef, field) {
  try {
    return app.findFirstRecordByFilter(
      "conflicts",
      "entity_ref = {:ref} && field = {:f}",
      { ref: entityRef, f: field }
    )
  } catch (err) {
    return null
  }
}

function newRecord(app, name) {
  var col = app.findCollectionByNameOrId(name)
  var RecType = globalThis.Record
  if (typeof RecType !== "function") {
    throw new Error("Record constructor unavailable")
  }
  return new RecType(col)
}

function shouldSkipDuplicateVersion(versions, deviceId, value) {
  if (!versions || !versions.length) return false
  var last = versions[versions.length - 1]
  if (!last) return false
  if (String(last.device_id || "") !== String(deviceId || "")) return false
  return valuesEqual(last.value, value)
}

function assertMayPush(app, collection, record, userId) {
  var letter = COLLECTION_TEMPLATE[collection]
  if (!letter) throw new ForbiddenError("collection is not a merge subject")
  var scopeId = asId(record.get("scope"))
  var scopeLib = require(`${__hooks}/access_membership_lib.js`)
  if (!scopeLib.userInMembers(app, scopeId, userId)) {
    throw new ForbiddenError("not a member of the scope")
  }
  var scope = app.findRecordById("scopes", scopeId)
  if (letter === "T1") {
    if (!inList(scope.get("editors"), userId)) {
      throw new ForbiddenError("not an editor")
    }
    return
  }
  if (letter === "T3") {
    if (!inList(scope.get("owners"), userId)) {
      throw new ForbiddenError("not an owner")
    }
    return
  }
  if (asId(record.get("created_by")) !== userId) {
    throw new ForbiddenError("not the author")
  }
}

function refuseRawUpdate(e) {
  if (!e) return
  var superuser = false
  try {
    superuser = !!(e.hasSuperuserAuth && e.hasSuperuserAuth())
  } catch (err) {}
  if (superuser) return e.next()
  var name = e.collection && e.collection.name
  if (!name || !MERGE_SUBJECTS[name]) return e.next()
  var recId = e.record && e.record.id
  var authId = e.auth && e.auth.id
  console.log(
    "sync_push refuse: collection=" + name + " record=" + recId + " auth=" + authId
  )
  throw new ForbiddenError(MSG_SKIP_ROUTE)
}

function assertBaseJson(parsed, serverRev) {
  if (parsed.base_rev >= serverRev) return
  var keys = Object.keys(parsed.changed)
  var base = parsed.base_json || {}
  for (var i = 0; i < keys.length; i++) {
    if (!Object.prototype.hasOwnProperty.call(base, keys[i])) {
      throw new BadRequestError("base_json must name every changed field")
    }
  }
}

function nowIso(fallback) {
  if (fallback) return fallback
  return new Date().toISOString()
}

function parseJsonIfText(val) {
  if (typeof val !== "string") return val
  var s = val.trim()
  var ch = s.charAt(0)
  if (ch !== "{" && ch !== "[") return val
  try {
    return JSON.parse(s)
  } catch (err) {
    return val
  }
}

function fieldValue(rec, name) {
  return parseJsonIfText(coerceJsonRaw(rec.get(name)))
}

function asVersions(val) {
  val = coerceJsonRaw(val)
  if (!val) return []
  if (typeof val === "string") {
    try {
      val = JSON.parse(val)
    } catch (err) {
      return []
    }
  }
  if (!val || typeof val !== "object" || typeof val.length !== "number") {
    return []
  }
  var out = []
  for (var i = 0; i < val.length; i++) out.push(val[i])
  return out
}

function copyFields(rec, names) {
  var out = {}
  for (var i = 0; i < names.length; i++) {
    var v = rec.get(names[i])
    if (Array.isArray(v)) out[names[i]] = v.slice()
    else out[names[i]] = v
  }
  return out
}

function restoreFields(rec, snap, names) {
  for (var i = 0; i < names.length; i++) {
    rec.set(names[i], snap[names[i]])
  }
}

function stampCreateScope(app, collection, rec) {
  var scopeLib = require(`${__hooks}/dispatch_lib.js`)
  var parent = null
  try {
    parent = scopeLib.parentScope(app, collection, rec)
  } catch (err) {}
  if (parent) rec.set("scope", parent)
}

function writeConflictRow(txApp, spec, createdConflicts) {
  var existing = findConflict(txApp, spec.entityRef, spec.field)
  var versions
  var row
  if (existing) {
    row = existing
    versions = asVersions(row.get("versions"))
    if (shouldSkipDuplicateVersion(versions, spec.deviceId, spec.incoming)) {
      return row
    }
    versions.push({
      rev: spec.nextRev,
      value: spec.incoming,
      by: spec.userId,
      at: spec.at,
      device_id: spec.deviceId,
    })
    row.set("versions", versions)
    row.set("rev", (Number(row.get("rev")) || 0) + 1)
    txApp.save(row)
    return row
  }
  row = newRecord(txApp, "conflicts")
  versions = [
    {
      rev: spec.serverRev,
      value: spec.serverValue,
      by: spec.createdBy,
      at: spec.incumbentAt,
      device_id: "",
    },
    {
      rev: spec.nextRev,
      value: spec.incoming,
      by: spec.userId,
      at: spec.at,
      device_id: spec.deviceId,
    },
  ]
  row.set("entity_ref", spec.entityRef)
  row.set("field", spec.field)
  row.set("versions", versions)
  row.set("scope", spec.scopeId)
  row.set("created_by", spec.createdBy)
  row.set("rev", 1)
  createdConflicts.push(row)
  txApp.save(row)
  return row
}

function applyMerge(txApp, e, parsed, subject, createdConflicts) {
  var live = loadById(txApp, parsed.collection, parsed.uuid) || subject
  var serverRev = Number(live.get("rev")) || 0
  if (parsed.base_rev > serverRev) {
    throw new BadRequestError("base_rev is ahead of the server")
  }
  assertBaseJson(parsed, serverRev)
  var contested = asStringList(live.get("contested_fields"))
  var nextContested = contested.slice()
  var fields = {}
  var conflicted = []
  var outcomes = []
  var nextRev = serverRev + 1
  var entityRef = parsed.collection + "/" + parsed.uuid
  var createdBy = asId(live.get("created_by"))
  var scopeId = asId(live.get("scope"))
  var at = nowIso(parsed.updated_at)
  var incumbentAt = live.get("updated") || at

  if (parsed.deleted) {
    var delAlready = nextContested.indexOf("__deleted") >= 0
    var delOutcome = mergeField({
      baseRev: parsed.base_rev,
      serverRev: serverRev,
      deleted: true,
      serverDeleted: false,
      alreadyContested: delAlready,
    })
    if (delOutcome === "delete_applied") {
      throw new BadRequestError(MSG_DELETES)
    }
    fields.__deleted = { outcome: "conflict" }
    outcomes.push("__deleted=conflict")
    if (nextContested.indexOf("__deleted") < 0) nextContested.push("__deleted")
    conflicted.push({
      field: "__deleted",
      serverValue: false,
      incoming: true,
    })
  } else {
    if (parsed.collection === "days") {
      var offsetLib = require(`${__hooks}/days_offset_lib.js`)
      var offsetCheck = offsetLib.assertOffsetPresent(parsed.changed, {
        create: false,
      })
      if (!offsetCheck.ok) throw new BadRequestError(offsetCheck.error)
    }
    var keys = Object.keys(parsed.changed)
    for (var i = 0; i < keys.length; i++) {
      var f = keys[i]
      var already = nextContested.indexOf(f) >= 0
      var outcome = mergeField({
        baseRev: parsed.base_rev,
        serverRev: serverRev,
        baseValue: parsed.base_json[f],
        serverValue: fieldValue(live, f),
        incomingValue: parsed.changed[f],
        deleted: false,
        serverDeleted: false,
        alreadyContested: already,
      })
      fields[f] = { outcome: outcome }
      outcomes.push(f + "=" + outcome)
      if (outcome === "applied" || outcome === "convergent") {
        live.set(f, parsed.changed[f])
      } else if (outcome === "conflict") {
        if (nextContested.indexOf(f) < 0) nextContested.push(f)
        conflicted.push({
          field: f,
          serverValue: fieldValue(live, f),
          incoming: parsed.changed[f],
        })
      }
    }
  }

  live.set("contested_fields", nextContested)
  live.set("rev", nextRev)
  txApp.save(live)

  var conflictRefs = []
  for (var c = 0; c < conflicted.length; c++) {
    var item = conflicted[c]
    var row = writeConflictRow(
      txApp,
      {
        entityRef: entityRef,
        field: item.field,
        serverRev: serverRev,
        nextRev: nextRev,
        serverValue: item.serverValue,
        incoming: item.incoming,
        userId: parsed.user_id,
        deviceId: parsed.device_id,
        createdBy: createdBy,
        scopeId: scopeId,
        at: at,
        incumbentAt: incumbentAt,
      },
      createdConflicts
    )
    if (row && row.id) {
      conflictRefs.push({ id: row.id, field: item.field })
    }
  }

  console.log(
    "sync_push: collection=" +
      parsed.collection +
      " uuid=" +
      parsed.uuid +
      " device=" +
      parsed.device_id +
      " base_rev=" +
      parsed.base_rev +
      " rev=" +
      serverRev +
      " outcomes=" +
      outcomes.join(",")
  )

  return e.json(200, {
    collection: parsed.collection,
    uuid: parsed.uuid,
    rev: nextRev,
    fields: fields,
    contested_fields: nextContested,
    conflicts: conflictRefs,
  })
}

function createThroughPush(app, e, parsed) {
  var rec = newRecord(app, parsed.collection)
  rec.id = parsed.uuid
  if (typeof rec.set === "function") rec.set("id", parsed.uuid)
  var keys = Object.keys(parsed.changed)
  for (var i = 0; i < keys.length; i++) {
    rec.set(keys[i], parsed.changed[keys[i]])
  }
  rec.set("created_by", e.auth.id)
  rec.set("rev", 1)
  rec.set("contested_fields", [])
  stampCreateScope(app, parsed.collection, rec)
  assertMayPush(app, parsed.collection, rec, String(e.auth.id))
  if (parsed.collection === "days") {
    var offset = require(`${__hooks}/days_offset_lib.js`)
    var present = offset.assertOffsetPresent(parsed.changed, { create: true })
    if (!present.ok) throw new BadRequestError(present.error)
  }
  app.save(rec)
  var fields = {}
  for (var j = 0; j < keys.length; j++) {
    fields[keys[j]] = { outcome: "applied" }
  }
  console.log(
    "sync_push: collection=" +
      parsed.collection +
      " uuid=" +
      parsed.uuid +
      " device=" +
      parsed.device_id +
      " base_rev=" +
      parsed.base_rev +
      " rev=0 outcomes=create"
  )
  return e.json(200, {
    collection: parsed.collection,
    uuid: rec.id,
    rev: 1,
    fields: fields,
    contested_fields: [],
    conflicts: [],
  })
}

function handlePush(e) {
  if (!e || !e.app) throw new BadRequestError("request is required")
  if (!e.auth || !e.auth.id) throw new UnauthorizedError("authentication required")
  var superuser = false
  try {
    superuser = !!(e.hasSuperuserAuth && e.hasSuperuserAuth())
  } catch (err) {}
  if (superuser) throw new ForbiddenError(MSG_SUPERUSER)

  var body = readBody(e)
  var col = null
  try {
    if (body && body.collection) {
      col = e.app.findCollectionByNameOrId(body.collection)
    }
  } catch (err2) {}
  var parsed = parsePushRequest(body, col)
  if (!parsed.ok) throw new BadRequestError(parsed.error)
  if (parsed.user_id !== String(e.auth.id)) {
    throw new ForbiddenError("user_id must match the session")
  }
  var device = loadById(e.app, "devices", parsed.device_id)
  if (!device) throw new ForbiddenError("unknown device")
  if (asId(device.get("user")) !== String(e.auth.id)) {
    throw new ForbiddenError("device is not owned by the session")
  }

  var subject = loadById(e.app, parsed.collection, parsed.uuid)
  if (!subject) {
    if (parsed.deleted) throw new BadRequestError(MSG_DELETES)
    if (parsed.base_rev > 0) throw new NotFoundError("record not found")
    return createThroughPush(e.app, e, parsed)
  }

  if (Object.prototype.hasOwnProperty.call(parsed.changed, "scope")) {
    throw new BadRequestError("changed contains server-owned field scope")
  }

  assertMayPush(e.app, parsed.collection, subject, String(e.auth.id))

  var snapNames = Object.keys(parsed.changed).concat(["rev", "contested_fields"])
  if (parsed.deleted) snapNames.push("rev", "contested_fields")
  var prior = copyFields(subject, snapNames)
  var createdConflicts = []
  var result
  function work(txApp) {
    result = applyMerge(txApp, e, parsed, subject, createdConflicts)
  }
  if (typeof e.app.runInTransaction === "function") {
    e.app.runInTransaction(function (txApp) {
      work(txApp)
    })
  } else {
    try {
      work(e.app)
    } catch (err3) {
      restoreFields(subject, prior, snapNames)
      for (var i = 0; i < createdConflicts.length; i++) {
        try {
          e.app.delete(createdConflicts[i])
        } catch (err4) {}
      }
      throw err3
    }
  }
  return result
}

module.exports = {
  MSG_SKIP_ROUTE: MSG_SKIP_ROUTE,
  MSG_DELETES: MSG_DELETES,
  MERGE_SUBJECTS: MERGE_SUBJECTS,
  COLLECTION_TEMPLATE: COLLECTION_TEMPLATE,
  mergeField: mergeField,
  valuesEqual: valuesEqual,
  normalizeValue: normalizeValue,
  parsePushRequest: parsePushRequest,
  refuseRawUpdate: refuseRawUpdate,
  assertMayPush: assertMayPush,
  shouldSkipDuplicateVersion: shouldSkipDuplicateVersion,
  handlePush: handlePush,
  asId: asId,
  asIdList: asIdList,
  asStringList: asStringList,
  asVersions: asVersions,
  coerceJsonRaw: coerceJsonRaw,
  fileFieldNames: fileFieldNames,
}
