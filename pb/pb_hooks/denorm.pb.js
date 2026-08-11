/// <reference path="../pb_data/types.d.ts" />
/**
 * Denormalization contract (access-control-contract.md §6).
 * Helpers via require inside each callback.
 */

onRecordCreateRequest((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)

  if (lib.isSuperuser(e)) {
    if (e.auth && e.auth.id && !lib.asId(e.record.get("created_by"))) {
      e.record.set("created_by", e.auth.id)
    }
    e.next()
    return
  }

  if (!e.auth || !e.auth.id) {
    throw new ForbiddenError("authentication required")
  }

  e.record.set("created_by", e.auth.id)

  var name = e.collection.name
  var parent = lib.parentScope(e.app, name, e.record)
  if (parent) {
    e.record.set("scope", parent)
  } else {
    var scopeId = lib.asId(e.record.get("scope"))
    if (!scopeId) {
      throw new BadRequestError("scope is required")
    }
    if (!lib.userInMembers(e.app, scopeId, e.auth.id)) {
      throw new ForbiddenError("not a member of the requested scope")
    }
  }

  e.next()
}, "devices", "trips", "segments", "days", "occasions", "activities",
   "travelers", "documents", "med_plans", "tasks", "expenses", "cash_plans",
   "items", "outfits", "attribute_packs", "quota_targets", "memories", "albums",
   "album_media", "share_proposals", "conflicts", "device_clocks", "sync_log")

onRecordUpdateRequest((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)

  if (lib.isSuperuser(e)) {
    e.next()
    return
  }

  var existing
  try {
    existing = e.app.findRecordById(e.collection.name, e.record.id)
  } catch (err) {
    e.next()
    return
  }

  var oldScope = lib.asId(existing.get("scope"))
  var newScope = lib.asId(e.record.get("scope"))
  if (oldScope && newScope && oldScope !== newScope) {
    throw new BadRequestError("scope cannot be changed after create")
  }
  if (oldScope) {
    e.record.set("scope", oldScope)
  }

  var oldAuthor = lib.asId(existing.get("created_by"))
  if (oldAuthor) {
    e.record.set("created_by", oldAuthor)
  }

  e.next()
}, "devices", "trips", "segments", "days", "occasions", "activities",
   "travelers", "documents", "med_plans", "tasks", "expenses", "cash_plans",
   "items", "outfits", "attribute_packs", "quota_targets", "memories", "albums",
   "album_media", "share_proposals", "conflicts", "device_clocks", "sync_log")
