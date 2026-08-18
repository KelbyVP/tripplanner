/// <reference path="../pb_data/types.d.ts" />

routerAdd(
  "POST",
  "/api/tp/sync/push",
  function (e) {
    var lib = require(`${__hooks}/sync_push_lib.js`)
    return lib.handlePush(e)
  },
  $apis.requireAuth("users")
)

onRecordUpdateRequest(function (e) {
  var lib = require(`${__hooks}/sync_push_lib.js`)
  return lib.refuseRawUpdate(e)
})
