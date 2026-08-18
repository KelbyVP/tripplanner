/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 08: artworks collection. T1 via shared define().
 */
migrate((app) => {
  const { define } = require(`${__hooks}/collection_rules.js`)
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")

  define(app, users, scopes, "artworks", "T1", [
    { type: "text", name: "subject_collection", required: true, max: 64 },
    { type: "text", name: "subject_id", required: true, max: 32 },
    { type: "text", name: "subject_key", required: true, max: 160 },
    { type: "text", name: "bundle_key", required: false, max: 80 },
    { type: "text", name: "role", required: true, max: 32 },
    {
      type: "select",
      name: "status",
      required: true,
      maxSelect: 1,
      values: [
        "requested",
        "generating",
        "review",
        "approved",
        "published",
        "rejected",
        "failed",
        "superseded",
      ],
    },
    { type: "text", name: "prompt", required: false, max: 2000 },
    { type: "text", name: "negative", required: false, max: 1000 },
    { type: "text", name: "prompt_override", required: false, max: 2000 },
    { type: "text", name: "prompt_source", required: false, max: 16 },
    { type: "text", name: "prompt_hash", required: false, max: 64 },
    { type: "number", name: "prompt_version", required: false },
    { type: "text", name: "style_version", required: false, max: 32 },
    { type: "text", name: "provider_id", required: false, max: 64 },
    { type: "text", name: "model_id", required: false, max: 160 },
    { type: "number", name: "seed", required: false },
    { type: "text", name: "params_json", required: false, max: 2000 },
    {
      type: "file",
      name: "image",
      required: false,
      maxSelect: 1,
      maxSize: 20971520,
      protected: true,
      mimeTypes: ["image/png", "image/webp", "image/jpeg"],
    },
    { type: "text", name: "image_sha256", required: false, max: 64 },
    { type: "json", name: "source_media", required: false },
    { type: "text", name: "input_sha256", required: false, max: 64 },
    { type: "number", name: "width", required: false },
    { type: "number", name: "height", required: false },
    { type: "number", name: "attempt", required: false },
    { type: "text", name: "supersedes", required: false, max: 32 },
    { type: "text", name: "error", required: false, max: 500 },
    { type: "text", name: "review_note", required: false, max: 500 },
    { type: "date", name: "lease_expires", required: false },
    { type: "text", name: "lease_token", required: false, max: 64 },
  ], {
    indexes: [
      // PocketBase 0.39 rejects WHERE IN on collection indexes.
      // published stays out so a retry row can sit beside the live file.
      "CREATE UNIQUE INDEX idx_artworks_live ON artworks (subject_key, role) WHERE status != 'rejected' AND status != 'failed' AND status != 'superseded' AND status != 'published'",
    ],
  })
}, (app) => {
  try { app.delete(app.findCollectionByNameOrId("artworks")) } catch (e) {}
})
