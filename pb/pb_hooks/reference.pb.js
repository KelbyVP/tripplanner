/// <reference path="../pb_data/types.d.ts" />

routerAdd(
  "GET",
  "/api/tp/reference",
  function (e) {
    var lib = require(`${__hooks}/reference_lib.js`)
    return lib.handleReference(e)
  },
  $apis.requireAuth("users")
)
