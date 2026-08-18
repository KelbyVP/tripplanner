/// <reference path="../pb_data/types.d.ts" />

// A joining device has no token, so this route cannot require auth.
routerAdd("POST", "/api/tp/register", function (e) {
  var lib = require(`${__hooks}/register_lib.js`)
  return lib.handleRegister(e)
})
