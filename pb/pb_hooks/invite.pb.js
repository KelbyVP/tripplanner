/// <reference path="../pb_data/types.d.ts" />

routerAdd(
  "POST",
  "/api/tp/invite",
  function (e) {
    var lib = require(`${__hooks}/invite_lib.js`)
    return lib.handleMint(e)
  },
  $apis.requireAuth("users")
)
