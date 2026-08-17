/// <reference path="../pb_data/types.d.ts" />
/**
 * C40: occasion artwork keys move from record id to day/start/label.
 */
migrate((app) => {
  const lib = require(`${__hooks}/artwork_prompt_lib.js`)
  const catalog = require(`${__hooks}/catalog.js`)
  const result = lib.rekeyOccasionArtworksOnApp(app, catalog.ARTWORK_OF.occasions)
  if (!result.ok) {
    throw new Error("012_rekey_occasion_artwork_keys: " + result.error)
  }
}, (app) => {
  // Down cannot restore the old id key; production rollback is pb_data restore.
})
