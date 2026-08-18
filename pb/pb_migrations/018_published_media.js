/// <reference path="../pb_data/types.d.ts" />
/**
 * published_media is the T1 published surface. memories stays T4.
 * Re-apply must not recreate; field ids stay on the existing collection.
 */
migrate((app) => {
  try {
    app.findCollectionByNameOrId("published_media")
    return
  } catch (err) {}

  const { define, rel } = require(`${__hooks}/collection_rules.js`)
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")
  const memories = app.findCollectionByNameOrId("memories")

  define(app, users, scopes, "published_media", "T1", [
    // Purge must not delete a published copy. Readers accept a null parent.
    rel("source_memory", memories.id, {
      required: false,
      onDelete: "null-and-tolerate",
    }),
    {
      type: "select",
      name: "kind",
      required: true,
      maxSelect: 1,
      values: ["photo", "voice", "note", "video"],
    },
    // Shared copy carries its own file. Never publish a T4 file URL.
    {
      type: "file",
      name: "media",
      required: false,
      maxSelect: 1,
      maxSize: 52428800,
      protected: true,
      mimeTypes: [
        "image/jpeg",
        "image/png",
        "image/webp",
        "audio/mpeg",
        "audio/mp4",
        "audio/wav",
        "video/mp4",
      ],
    },
    { type: "text", name: "caption", required: false, max: 500 },
  ])
}, (app) => {
  try { app.delete(app.findCollectionByNameOrId("published_media")) } catch (e) {}
})
