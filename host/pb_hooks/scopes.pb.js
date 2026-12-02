/// <reference path="../pb_data/types.d.ts" />
/**
 * The wired half of scope membership and visible_peers (contract 3, 7.1).
 *
 * Registration only; the bodies are in scope_lib.js (TDD step 2.3, gap C9).
 *
 * Peer recompute runs in the after-success hooks, NOT after e.next() in a
 * request hook. Measured on PocketBase 0.39.5: a throw after e.next() is
 * swallowed and the client still receives a success response, so a partial
 * recompute would leave some users with stale visible_peers and report 200.
 * A throw inside an after-success hook reaches the client as a 400.
 *
 * Both placements commit the row first, so the only difference is whether the
 * caller learns of the failure. After-success hooks also fire for programmatic
 * writes (app.save / app.delete), which request hooks do not.
 */

onRecordCreateRequest((e) => {
  require(`${__hooks}/shared/scope_lib.js`).applyScopeCreateRequest(e)
  e.next()
}, "scopes")

onRecordUpdateRequest((e) => {
  require(`${__hooks}/shared/scope_lib.js`).applyScopeUpdateRequest(e)
  e.next()
}, "scopes")

onRecordAfterCreateSuccess((e) => {
  var lib = require(`${__hooks}/shared/scope_lib.js`)
  lib.recomputeVisiblePeers(e.app, lib.asIdList(e.record.get("members")))
  e.next()
}, "scopes")

onRecordAfterUpdateSuccess((e) => {
  var lib = require(`${__hooks}/shared/scope_lib.js`)
  lib.recomputeVisiblePeers(e.app, lib.membersToRecompute(e.record))
  e.next()
}, "scopes")

onRecordAfterDeleteSuccess((e) => {
  var lib = require(`${__hooks}/shared/scope_lib.js`)
  lib.recomputeVisiblePeers(e.app, lib.asIdList(e.record.get("members")))
  e.next()
}, "scopes")
