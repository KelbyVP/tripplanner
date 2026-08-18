/// <reference path="../pb_data/types.d.ts" />
/**
 * album_exclusions is T1. One row is one memory out of one album.
 * Re-apply must not recreate; field ids stay on the existing collection.
 */
migrate((app) => {
  try {
    app.findCollectionByNameOrId("album_exclusions")
    return
  } catch (err) {}

  const { define, rel } = require(`${__hooks}/collection_rules.js`)
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")
  const albums = app.findCollectionByNameOrId("albums")
  const memories = app.findCollectionByNameOrId("memories")

  define(app, users, scopes, "album_exclusions", "T1", [
    rel("album", albums.id, { required: true, onDelete: "cascade" }),
    rel("memory", memories.id, { required: true, onDelete: "cascade" }),
    { type: "text", name: "reason", required: true, max: 200 },
  ], {
    migration: "022",
    indexes: [
      "CREATE UNIQUE INDEX idx_album_exclusions_album_memory ON album_exclusions (album, memory)",
    ],
  })
}, (app) => {
  try { app.delete(app.findCollectionByNameOrId("album_exclusions")) } catch (e) {}
})
