/// <reference path="../pb_data/types.d.ts" />
/**
 * Scope membership invariants and visible_peers maintenance.
 * Contract §3, §7.1.
 *
 * Always reject invariant violations (including superuser). Fixtures must
 * send valid membership sets.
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
    // Force creator into all three sets.
    var id = e.auth.id
    owners = lib.unique(owners.concat([id]))
    editors = lib.unique(editors.concat(owners))
    members = lib.unique(members.concat(editors))
  } else {
    // Superuser: still require a non-empty owner set and the invariant.
    if (!owners.length && e.auth && e.auth.id) {
      owners = [e.auth.id]
    }
    if (!owners.length) {
      throw new BadRequestError("scope requires at least one owner")
    }
    editors = lib.unique(editors.concat(owners))
    members = lib.unique(members.concat(editors))
  }

  if (!lib.isSubset(owners, editors) || !lib.isSubset(editors, members)) {
    throw new BadRequestError(
      "scope membership invariant violated: owners ⊆ editors ⊆ members required"
    )
  }

  e.record.set("owners", owners)
  e.record.set("editors", editors)
  e.record.set("members", members)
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

  // Merge partial updates with stored membership (omitted fields keep existing).
  var owners = lib.mergeIdList(e.record, existing, "owners")
  var editors = lib.mergeIdList(e.record, existing, "editors")
  var members = lib.mergeIdList(e.record, existing, "members")

  // Detect explicit empty owners in the request body (last-owner removal).
  var rawOwners = e.record.get("owners")
  if (Array.isArray(rawOwners) && rawOwners.length === 0) {
    throw new BadRequestError("cannot remove the last owner from a scope")
  }
  if (!owners.length) {
    throw new BadRequestError("cannot remove the last owner from a scope")
  }

  if (!lib.isSubset(owners, editors) || !lib.isSubset(editors, members)) {
    throw new BadRequestError(
      "scope membership invariant violated: owners ⊆ editors ⊆ members required"
    )
  }

  e.record.set("owners", owners)
  e.record.set("editors", editors)
  e.record.set("members", members)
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
