/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 20: In Town activity voting and group itineraries.
 * Six collections:
 *   - taste_profiles (T4)
 *   - intown_interests (T2)
 *   - intown_windows (T1)
 *   - intown_options (T1)
 *   - intown_votes (T2)
 *   - intown_itineraries (T1)
 *
 * Tree-only per K40 until Kelby schedules the apply window.
 */
migrate((app) => {
  const { define, rel } = require(`${__hooks}/collection_rules.js`)
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")

  // 1. taste_profiles (T4 personal scope)
  define(app, users, scopes, "taste_profiles", "T4", [
    { type: "text", name: "mobility", required: false, max: 32 },
    { type: "number", name: "max_walk_min", required: false },
    { type: "bool", name: "split_ok", required: false },
    { type: "json", name: "interest_tags", required: false },
    { type: "json", name: "hard_food", required: false },
    { type: "json", name: "soft_food", required: false },
    { type: "json", name: "hard_activity", required: false },
    { type: "json", name: "soft_activity", required: false },
    { type: "text", name: "pair_with", required: false, max: 64 },
    { type: "text", name: "notes", required: false, max: 1000 },
  ])

  // 2. intown_interests (T2 trip scope)
  define(app, users, scopes, "intown_interests", "T2", [
    { type: "json", name: "interest_tags", required: false },
    { type: "bool", name: "split_ok", required: false },
  ])

  // 3. intown_windows (T1 trip scope)
  const windowsId = define(app, users, scopes, "intown_windows", "T1", [
    { type: "text", name: "trip", required: false, max: 64 },
    { type: "text", name: "place_name", required: true, max: 128 },
    { type: "country", name: "country", required: true, max: 128 },
    { type: "text", name: "first_date", required: true, max: 32 },
    { type: "text", name: "last_date", required: true, max: 32 },
    { type: "json", name: "day_ids", required: false },
  ], {
    indexes: [
      "CREATE UNIQUE INDEX idx_intown_windows_natural ON intown_windows (scope, place_name, country, first_date, last_date)",
    ],
  })

  // 4. intown_options (T1 trip scope)
  define(app, users, scopes, "intown_options", "T1", [
    rel("window", windowsId, { required: true }),
    { type: "text", name: "option_id", required: true, max: 64 },
    { type: "text", name: "title", required: true, max: 128 },
    { type: "text", name: "kind", required: true, max: 32 },
    { type: "number", name: "lat", required: false },
    { type: "number", name: "lon", required: false },
    { type: "number", name: "duration_min", required: false },
    { type: "json", name: "tags", required: false },
    { type: "text", name: "hours_open", required: false, max: 32 },
    { type: "text", name: "hours_close", required: false, max: 32 },
    { type: "text", name: "activity_level", required: false, max: 32 },
    { type: "text", name: "reason", required: false, max: 500 },
  ])

  // 5. intown_votes (T2 trip scope)
  define(app, users, scopes, "intown_votes", "T2", [
    rel("window", windowsId, { required: true }),
    { type: "json", name: "marks", required: false },
  ], {
    indexes: [
      "CREATE UNIQUE INDEX idx_intown_votes_author ON intown_votes (window, created_by)",
    ],
  })

  // 6. intown_itineraries (T1 trip scope)
  define(app, users, scopes, "intown_itineraries", "T1", [
    rel("window", windowsId, { required: true }),
    { type: "text", name: "accepted_at", required: false, max: 64 },
    { type: "text", name: "committed_by", required: false, max: 64 },
    { type: "bool", name: "is_split", required: false },
    { type: "number", name: "total_score", required: false },
    { type: "json", name: "proposal", required: false },
    { type: "json", name: "receipt", required: false },
    { type: "text", name: "status", required: false, max: 32 },
  ])

  // 020's outcome sweep cannot reach collections this migration creates.
  const outcomes = require(`${__hooks}/delete_outcomes.js`)
  for (const name of [
    "taste_profiles",
    "intown_interests",
    "intown_windows",
    "intown_options",
    "intown_votes",
    "intown_itineraries",
  ]) {
    const collection = app.findCollectionByNameOrId(name)
    const changed = outcomes.applyToCollection(collection)
    if (changed.length) app.save(collection)
  }
}, (app) => {
  const names = [
    "intown_itineraries",
    "intown_votes",
    "intown_options",
    "intown_windows",
    "intown_interests",
    "taste_profiles",
  ]
  for (const name of names) {
    try {
      app.delete(app.findCollectionByNameOrId(name))
    } catch (e) {}
  }
})
