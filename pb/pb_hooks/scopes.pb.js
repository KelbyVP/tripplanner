/// <reference path="../pb_data/types.d.ts" />
/**
 * Scope membership invariants and visible_peers maintenance.
 * Contract §3, §7.1.
 *
 * Strict policy: reject invariant breaks. On non-superuser create, only
 * auto-add the creator to all three sets (not a general membership repair).
 *
 * Peer recompute runs in the same update callback after e.next() so prior
 * members come from the loaded existing row (not a later after-success hook
 * that can fail after membership is already committed).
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
  // After create is persisted: peers for new members.
  lib.recomputeVisiblePeers(e.app, lib.asIdList(e.record.get("members")))
}, "scopes")

onRecordUpdateRequest((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)

  var existing
  try {
    existing = e.app.findRecordById("scopes", e.record.id)
  } catch (err) {
    throw new BadRequestError("scope not found")
  }

  // Capture prior members before the write (same hook runtime; no module map).
  var prevMembers = lib.asIdList(existing.get("members"))

  var owners = lib.resolvedIdList(e, existing, "owners")
  var editors = lib.resolvedIdList(e, existing, "editors")
  var members = lib.resolvedIdList(e, existing, "members")

  var sets = lib.assertMembershipInvariant(owners, editors, members, "update")
  e.record.set("owners", sets.owners)
  e.record.set("editors", sets.editors)
  e.record.set("members", sets.members)

  e.next()
  // After membership is persisted: recompute for old U new so removed users
  // lose peers in the same request path.
  lib.recomputeVisiblePeers(
    e.app,
    lib.asIdList(e.record.get("members")).concat(prevMembers)
  )
}, "scopes")

onRecordDeleteRequest((e) => {
  var lib = require(`${__hooks}/scope_lib.js`)
  // Capture members before delete removes the row.
  var members = lib.asIdList(e.record.get("members"))
  e.next()
  lib.recomputeVisiblePeers(e.app, members)
}, "scopes")
