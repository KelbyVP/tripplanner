/// <reference path="../pb_data/types.d.ts" />
/**
 * Walk minutes as pipeline output: the `walks` collection. T1 via shared
 * define().
 *
 * The third asset type on the derivation engine. Per-port walk and taxi minutes
 * were hand-authored into a placeholder pack with eight of nine ports left as
 * estimates; they are trip facts, and this repo already has one machine for
 * producing trip facts. This collection is the queue that machine writes to,
 * and its output is client/assets/leaveby/walk_manifest.json - the placeholder
 * is deleted.
 *
 * Scoped, not unscoped: T5 carries five null rules, which would strip the
 * `scope` and `created_by` the engine's thin create body always writes and put
 * a derived artifact outside its scope (invariant I6).
 *
 * define() prepends scope + created_by and APPENDS timestampFields(), so
 * created/updated are never hand-written here. A hand-written autodate field on
 * one collection is exactly what produced the caption republish defect, and
 * pipeline/contract.js refuses to boot without the pair.
 *
 * The unique index keeps `approved` INSIDE it, which is artwork's shape rather
 * than caption's: the walk descriptor is skip-if-live, so there is no
 * last-good-beside-a-refresh case to make room for. `trip` is in the key
 * because a port name repeats across trips.
 */
migrate((app) => {
  const { define, rel } = require(`${__hooks}/collection_rules.js`)
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")
  const trips = app.findCollectionByNameOrId("trips")

  define(app, users, scopes, "walks", "T1", [
    { type: "text", name: "subject_collection", required: true, max: 64 },
    { type: "text", name: "subject_id", required: true, max: 32 },
    { type: "text", name: "subject_key", required: true, max: 160 },
    { type: "text", name: "role", required: true, max: 32 },
    rel("trip", trips.id, { required: true }),
    { type: "text", name: "port_name", required: false, max: 120 },
    { type: "text", name: "country", required: false, max: 120 },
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
    { type: "number", name: "walk_min", required: false },
    { type: "number", name: "taxi_min", required: false },
    { type: "text", name: "port_agent", required: false, max: 120 },
    { type: "text", name: "basis", required: false, max: 500 },
    { type: "text", name: "prompt", required: false, max: 2000 },
    { type: "text", name: "prompt_source", required: false, max: 16 },
    { type: "text", name: "prompt_hash", required: false, max: 64 },
    { type: "number", name: "prompt_version", required: false },
    { type: "text", name: "method_version", required: false, max: 32 },
    { type: "text", name: "provider_id", required: false, max: 64 },
    { type: "text", name: "model_id", required: false, max: 160 },
    { type: "number", name: "seed", required: false },
    { type: "text", name: "params_json", required: false, max: 2000 },
    { type: "number", name: "attempt", required: false },
    { type: "text", name: "supersedes", required: false, max: 32 },
    { type: "text", name: "error", required: false, max: 500 },
    { type: "text", name: "review_note", required: false, max: 500 },
    { type: "date", name: "lease_expires", required: false },
    { type: "text", name: "lease_token", required: false, max: 64 },
    { type: "text", name: "bundle_key", required: false, max: 80 },
  ], {
    indexes: [
      // PocketBase 0.39 rejects WHERE IN on collection indexes.
      "CREATE UNIQUE INDEX idx_walks_pending ON walks (trip, subject_key, role) WHERE status != 'rejected' AND status != 'failed' AND status != 'superseded' AND status != 'published'",
    ],
  })
}, (app) => {
  try { app.delete(app.findCollectionByNameOrId("walks")) } catch (e) {}
})
