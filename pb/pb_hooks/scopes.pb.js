/// <reference path="../pb_data/types.d.ts" />
/**
 * Scope membership invariants and visible_peers maintenance.
 * Contract §3, §7.1.
 *
 * Strict policy: reject invariant breaks. On non-superuser create, only
 * auto-add the creator to all three sets (not a general membership repair).
 *
 * Peer recompute runs in the after-success hooks, NOT after e.next() in a
 * request hook. Measured on PocketBase 0.39.5: a throw after e.next() is
 * swallowed and the client still receives a success response, so a partial
 * recompute would leave some users with stale visible_peers and report 200.
 * A throw inside an after-success hook reaches the client as a 400.
 *
 * Both placements commit the row first, so the only difference is whether the
 * caller learns of the failure. After-success hooks also fire for
 * programmatic writes (app.save / app.delete), which request hooks do not.
 */

onRecordCreateRequest((e) => {
  var lib = require(`${__hooks}/access_membership_lib.js`)
  var owners = lib.asIdList(e.record.get("owners"))
  var editors = lib.asIdList(e.record.get("editors"))
  var members = lib.asIdList(e.record.get("members"))

  if (!lib.isSuperuser(e)) {
    if (!e.auth || !e.auth.id) {
      throw new ForbiddenError("authentication required to create a scope")
    }
    var id = e.auth.id
    owners = lib.unique(owners.concat([id]))
    editors = lib.unique(editors.concat([id]))
    members = lib.unique(members.concat([id]))
  }
  // Superuser must name owners explicitly (e.auth is _superusers, not users).

  var sets = lib.assertMembershipInvariant(owners, editors, members, "create")
  e.record.set("owners", sets.owners)
  e.record.set("editors", sets.editors)
  e.record.set("members", sets.members)

  e.next()
}, "scopes")

onRecordAfterCreateSuccess((e) => {
  var lib = require(`${__hooks}/access_membership_lib.js`)
  lib.recomputeVisiblePeers(e.app, lib.asIdList(e.record.get("members")))
  e.next()
}, "scopes")

onRecordUpdateRequest((e) => {
  var lib = require(`${__hooks}/access_membership_lib.js`)

  var existing
  try {
    existing = e.app.findRecordById("scopes", e.record.id)
  } catch (err) {
    throw new BadRequestError("scope not found")
  }

  var owners = lib.resolvedIdList(e, existing, "owners")
  var editors = lib.resolvedIdList(e, existing, "editors")
  var members = lib.resolvedIdList(e, existing, "members")

  var sets = lib.assertMembershipInvariant(owners, editors, members, "update")
  e.record.set("owners", sets.owners)
  e.record.set("editors", sets.editors)
  e.record.set("members", sets.members)

  e.next()
}, "scopes")

onRecordAfterUpdateSuccess((e) => {
  var lib = require(`${__hooks}/access_membership_lib.js`)
  // Old members too: a removed member must lose their peers, and they are no
  // longer in the current list.
  var members = lib.asIdList(e.record.get("members"))
  var prev = lib.previousMembers(e.record)
  lib.recomputeVisiblePeers(e.app, members.concat(prev))
  e.next()
}, "scopes")

onRecordAfterDeleteSuccess((e) => {
  var lib = require(`${__hooks}/access_membership_lib.js`)
  lib.recomputeVisiblePeers(e.app, lib.asIdList(e.record.get("members")))
  e.next()
}, "scopes")
