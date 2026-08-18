/// <reference path="../pb_data/types.d.ts" />
/**
 * Server list of one album after album_exclusions. Render calls the lib.
 */

routerAdd(
  "GET",
  "/api/tp/albums/{id}/media",
  function (e) {
    var lib = require(`${__hooks}/album_exclusions_lib.js`)
    return lib.handleAlbumMediaList(e)
  },
  $apis.requireAuth("users")
)
