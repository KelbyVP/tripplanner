/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 09: captions collection. T1 via shared define().
 * Pending-only unique index: last-good approved may sit beside a refresh.
 */
migrate((app) => {
  const { define, rel } = require(`${__hooks}/collection_rules.js`)
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")
  const trips = app.findCollectionByNameOrId("trips")

  define(app, users, scopes, "captions", "T1", [
    { type: "text", name: "subject_collection", required: true, max: 64 },
    { type: "text", name: "subject_id", required: true, max: 32 },
    { type: "text", name: "subject_key", required: true, max: 160 },
    { type: "text", name: "role", required: true, max: 32 },
    rel("trip", trips.id, { required: true, onDelete: "cascade" }),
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
    { type: "text", name: "facts_json", required: false, max: 4000 },
    { type: "text", name: "facts_hash", required: false, max: 64 },
    { type: "text", name: "prompt", required: false, max: 2000 },
    { type: "text", name: "prompt_override", required: false, max: 200 },
    { type: "text", name: "prompt_source", required: false, max: 16 },
    { type: "text", name: "prompt_hash", required: false, max: 64 },
    { type: "number", name: "prompt_version", required: false },
    { type: "text", name: "voice_version", required: false, max: 32 },
    { type: "text", name: "provider_id", required: false, max: 64 },
    { type: "text", name: "model_id", required: false, max: 160 },
    { type: "number", name: "seed", required: false },
    { type: "text", name: "params_json", required: false, max: 2000 },
    { type: "text", name: "text_raw", required: false, max: 200 },
    { type: "text", name: "text", required: false, max: 80 },
    { type: "text", name: "text_hash", required: false, max: 64 },
    { type: "text", name: "ngrams_json", required: false, max: 1000 },
    { type: "number", name: "uniqueness_score", required: false },
    { type: "number", name: "attempt", required: false },
    { type: "number", name: "provider_fails", required: false },
    { type: "text", name: "supersedes", required: false, max: 32 },
    { type: "text", name: "error", required: false, max: 500 },
    { type: "text", name: "review_note", required: false, max: 500 },
    { type: "date", name: "lease_expires", required: false },
    { type: "text", name: "lease_token", required: false, max: 64 },
  ], {
    indexes: [
      "CREATE UNIQUE INDEX idx_captions_pending ON captions (trip, subject_key, role) WHERE status != 'rejected' AND status != 'failed' AND status != 'superseded' AND status != 'published' AND status != 'approved'",
    ],
  })
}, (app) => {
  try { app.delete(app.findCollectionByNameOrId("captions")) } catch (e) {}
})
