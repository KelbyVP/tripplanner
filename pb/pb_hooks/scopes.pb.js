/// <reference path="../pb_data/types.d.ts" />
/**
 * Scope membership invariants and visible_peers maintenance.
 * Contract §3, §7.1.
 *
 * Strict policy: reject invariant breaks. On non-superuser create, only
 * auto-add the creator to all three sets (not a general membership repair).
 */

onRecordCreateRequest((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)
  var owners = lib.asIdList(e.record.get("owners"))
  var editors = lib.asIdList(e.record.get("editors"))
  var members = lib.asIdList(e.record.get("members"))

  if (!lib.isSuperuser(e)) {
    if (!e.auth || !e.auth.id) {
      throw new ForbiddenError("authentication required to create a scope")
    }
    // Only auto-add creator — do not expand arbitrary subsets.
    var id = e.auth.id
    owners = lib.unique(owners.concat([id]))
    editors = lib.unique(editors.concat([id]))
    members = lib.unique(members.concat([id]))
  }

  var sets = lib.assertMembershipInvariant(owners, editors, members)
  e.record.set("owners", sets.owners)
  e.record.set("editors", sets.editors)
  e.record.set("members", sets.members)
  e.next()
}, "scopes")

onRecordUpdateRequest((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)

  var existing
  try {
    existing = e.app.findRecordById("scopes", e.record.id)
  } catch (err) {
    throw new BadRequestError("scope not found")
  }

  // Body-aware: explicit [] clears; omitted key keeps stored list.
  var owners = lib.resolvedIdList(e, existing, "owners")
  var editors = lib.resolvedIdList(e, existing, "editors")
  var members = lib.resolvedIdList(e, existing, "members")

  var sets = lib.assertMembershipInvariant(owners, editors, members)
  e.record.set("owners", sets.owners)
  e.record.set("editors", sets.editors)
  e.record.set("members", sets.members)

  // Old members for peer recompute (old ∪ new). Not stored on the record.
  lib.rememberPrevMembers(e.record.id, existing.get("members"))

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
  var prev = lib.takePrevMembers(e.record.id)
  lib.recomputeVisiblePeers(e.app, members.concat(prev))
  e.next()
}, "scopes")

onRecordAfterDeleteSuccess((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)
  lib.recomputeVisiblePeers(e.app, lib.asIdList(e.record.get("members")))
  e.next()
}, "scopes")
