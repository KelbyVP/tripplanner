/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure access decisions. The wired hook applies them; this file does no I/O.
 */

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

function unique(ids) {
  var seen = {}
  var out = []
  for (var i = 0; i < ids.length; i++) {
    var id = ids[i]
    if (!id || seen[id]) continue
    seen[id] = true
    out.push(id)
  }
  return out
}

function isSubset(sub, sup) {
  var set = {}
  for (var i = 0; i < sup.length; i++) set[sup[i]] = true
  for (var j = 0; j < sub.length; j++) {
    if (!set[sub[j]]) return false
  }
  return true
}

function asId(val) {
  if (!val) return ""
  if (typeof val === "string") return val
  if (val.id) return String(val.id)
  return ""
}

function visibilitySet(memberIds) {
  return unique(asIdList(memberIds))
}

function membershipHolds(owners, editors, members) {
  var o = unique(asIdList(owners))
  var e = unique(asIdList(editors))
  var m = unique(asIdList(members))
  return o.length > 0 && isSubset(o, e) && isSubset(e, m)
}

function shouldSkipCollection(name) {
  if (!name || typeof name !== "string") return true
  if (name === "scopes" || name === "users") return true
  if (name.indexOf("_") === 0) return true
  return false
}

/** T1–T4 collections from define(). T5, users, and scopes are omitted. */
function scopedCollectionNames() {
  return [
    "devices",
    "trips",
    "segments",
    "days",
    "occasions",
    "activities",
    "travelers",
    "documents",
    "med_plans",
    "tasks",
    "expenses",
    "cash_plans",
    "items",
    "outfits",
    "attribute_packs",
    "quota_targets",
    "memories",
    "albums",
    "album_media",
    "share_proposals",
    "conflicts",
    "device_clocks",
    "sync_log",
    "push_tokens",
    "notice_log",
    "packing_plans",
    "artworks",
    "captions",
    "published_media",
    "backup_targets",
    "album_exclusions",
    "packing_item_states",
  ]
}

function collectionNameOf(col) {
  if (!col) return ""
  if (typeof col.name === "string") return col.name
  if (typeof col.get === "function") {
    try {
      return asId(col.get("name"))
    } catch (err) {
      return ""
    }
  }
  return ""
}

function eventCollection(e) {
  if (!e) return null
  var rec = e.record
  if (rec) {
    if (typeof rec.collection === "function") {
      try {
        var fromRec = rec.collection()
        if (fromRec) return fromRec
      } catch (err) {}
    } else if (rec.collection) {
      return rec.collection
    }
  }
  if (e.collection) return e.collection
  return null
}

function knownCollectionName(name) {
  if (!name || typeof name !== "string") return ""
  if (shouldSkipCollection(name)) return name
  var names = scopedCollectionNames()
  for (var i = 0; i < names.length; i++) {
    if (names[i] === name) return name
  }
  if (name === "places" || name === "facts" || name === "sources") return name
  return ""
}

function nameFromHookTags(rec) {
  if (!rec || typeof rec.hookTags !== "function") return ""
  try {
    var tags = rec.hookTags()
    if (!tags || !tags.length) return ""
    var i
    for (i = 0; i < tags.length; i++) {
      var known = knownCollectionName(tags[i])
      if (known) return known
    }
    return ""
  } catch (err) {
    return ""
  }
}

function collectionName(e) {
  var named = collectionNameOf(eventCollection(e))
  if (named) return named
  var rec = e && e.record
  var fromTags = nameFromHookTags(rec)
  if (fromTags) return fromTags
  if (rec && typeof rec.tableName === "function") {
    try {
      return rec.tableName() || ""
    } catch (err) {
      return ""
    }
  }
  return ""
}

function skipEvent(col, hasScopeField) {
  if (!col || !col.name) return false
  if (shouldSkipCollection(col.name)) return true
  if (typeof hasScopeField === "function") return !hasScopeField(col)
  return false
}

function isUnreadRelation(val) {
  return !!val && typeof val === "object" && !Array.isArray(val) && !val.id
}

function createShouldThrow(created, rawScope, rawBy) {
  if (created && created.ok) return false
  // Get() on a live relation is not a JS string; asId cannot read it.
  if (isUnreadRelation(rawScope) || isUnreadRelation(rawBy)) return false
  return true
}

function decideCreate(input) {
  input = input || {}
  var createdBy = asId(input.createdBy)
  if (!createdBy) {
    return {
      ok: false,
      error: "created_by is required and must be a users id (not a superuser id)",
    }
  }
  var parentScope = asId(input.parentScope)
  if (parentScope) {
    return { ok: true, scope: parentScope, createdBy: createdBy }
  }
  var explicitScope = asId(input.explicitScope)
  if (!explicitScope) {
    return { ok: false, error: "scope is required" }
  }
  return { ok: true, scope: explicitScope, createdBy: createdBy }
}

function decideUpdate(input) {
  input = input || {}
  var oldScope = asId(input.oldScope)
  var newScope = asId(input.newScope)
  var oldCreatedBy = asId(input.oldCreatedBy)
  if (!oldScope) {
    var where = input.collectionName || "record"
    if (input.recordId) where = where + "/" + input.recordId
    return {
      ok: false,
      error: "stored scope is empty on " + where + "; refusing to update",
    }
  }
  if (newScope && newScope !== oldScope) {
    return { ok: false, error: "scope cannot be changed after create" }
  }
  return { ok: true, scope: oldScope, createdBy: oldCreatedBy }
}

function decideDelete(input) {
  input = input || {}
  if (input.skip) return { admit: true, skip: true }
  return { admit: true, skip: false }
}

module.exports = {
  asId: asId,
  asIdList: asIdList,
  unique: unique,
  isSubset: isSubset,
  visibilitySet: visibilitySet,
  membershipHolds: membershipHolds,
  shouldSkipCollection: shouldSkipCollection,
  scopedCollectionNames: scopedCollectionNames,
  collectionName: collectionName,
  eventCollection: eventCollection,
  skipEvent: skipEvent,
  isUnreadRelation: isUnreadRelation,
  createShouldThrow: createShouldThrow,
  decideCreate: decideCreate,
  decideUpdate: decideUpdate,
  decideDelete: decideDelete,
}
