/// <reference path="../pb_data/types.d.ts" />
/**
 * The four Phase 1 routes. Each body lives in routes/ so this file is the
 * one require the wired half and the tests already use.
 */

var common = require("./routes/route_common.js")
var invite = require("./routes/invite_route_lib.js")
var push = require("./routes/sync_push_route_lib.js")
var pull = require("./routes/sync_pull_route_lib.js")
var reference = require("./routes/reference_route_lib.js")

module.exports = {
  randomInt: common.randomInt,
  callerId: common.callerId,
  bodyOf: common.bodyOf,
  queryOf: common.queryOf,
  ownedScopeIds: invite.ownedScopeIds,
  mintUniqueCode: invite.mintUniqueCode,
  findInviteByCode: invite.findInviteByCode,
  findUserByEmail: invite.findUserByEmail,
  createUser: invite.createUser,
  addMember: invite.addMember,
  postInvite: invite.postInvite,
  postRegister: invite.postRegister,
  postSyncPush: push.postSyncPush,
  callerFacts: push.callerFacts,
  mayPush: push.mayPush,
  mayPull: push.mayPull,
  claimedBy: push.claimedBy,
  pushOne: push.pushOne,
  writeConflicts: push.writeConflicts,
  getSyncPull: pull.getSyncPull,
  pullCollection: pull.pullCollection,
  pullRow: pull.pullRow,
  getReference: reference.getReference,
  loadSource: reference.loadSource,
}
