/// <reference path="../pb_data/types.d.ts" />
/**
 * Scope membership invariants and visible_peers maintenance.
 * Contract §3, §7.1.
 *
 * Helpers load via require inside each callback (JSVM does not close over
 * outer file scope the way Node does).
 */

onRecordCreateRequest((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)
  var isSu = lib.isSuperuser(e)
  var owners = lib.asIdList(e.record.get("owners"))
  var editors = lib.asIdList(e.record.get("editors"))
  var members = lib.asIdList(e.record.get("members"))

  if (isSu) {
    if (!owners.length && e.auth) {
      var sid = e.auth.id
      owners = [sid]
      editors = lib.unique(editors.concat([sid]))
      members = lib.unique(members.concat([sid]))
    } else {
      editors = lib.unique(editors.concat(owners))
      members = lib.unique(members.concat(editors))
    }
    e.record.set("owners", owners)
    e.record.set("editors", editors)
    e.record.set("members", members)
    e.next()
    return
  }

  if (!e.auth || !e.auth.id) {
    throw new ForbiddenError("authentication required to create a scope")
  }

  var id = e.auth.id
  owners = lib.unique(owners.concat([id]))
  editors = lib.unique(editors.concat(owners))
  members = lib.unique(members.concat(editors))
  e.record.set("owners", owners)
  e.record.set("editors", editors)
  e.record.set("members", members)

  e.next()
}, "scopes")

onRecordUpdateRequest((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)
  var isSu = lib.isSuperuser(e)
  var owners = lib.asIdList(e.record.get("owners"))
  var editors = lib.asIdList(e.record.get("editors"))
  var members = lib.asIdList(e.record.get("members"))

  if (!owners.length) {
    throw new BadRequestError("cannot remove the last owner from a scope")
  }

  if (!lib.isSubset(owners, editors) || !lib.isSubset(editors, members)) {
    if (isSu) {
      editors = lib.unique(editors.concat(owners))
      members = lib.unique(members.concat(editors))
      e.record.set("editors", editors)
      e.record.set("members", members)
    } else {
      throw new BadRequestError(
        "scope membership invariant violated: owners ⊆ editors ⊆ members required"
      )
    }
  }

  e.next()
}, "scopes")

onRecordAfterCreateSuccess((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)
  lib.recomputeVisiblePeers(e.app, lib.asIdList(e.record.get("members")))
  e.next()
}, "scopes")

onRecordAfterUpdateSuccess((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)
  var members = lib.asIdList(e.record.get("members"))
  var extra = []
  try {
    if (e.record.originalCopy) {
      extra = lib.asIdList(e.record.originalCopy().get("members"))
    }
  } catch (err) {}
  lib.recomputeVisiblePeers(e.app, members.concat(extra))
  e.next()
}, "scopes")

onRecordAfterDeleteSuccess((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)
  lib.recomputeVisiblePeers(e.app, lib.asIdList(e.record.get("members")))
  e.next()
}, "scopes")
