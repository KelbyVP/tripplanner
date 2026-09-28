/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 18 / TP-18: codify trip_items, the collection the shipped client
 * already uses against production.
 *
 * WHY
 * ---
 * `host/TravelItemStore.cpp` (master, commits 4f2eb057 and 5ad5ba84) reads and
 * writes `https://pb.rock-my-retirement.com/api/collections/trip_items/records`
 * with no migration in host/pb_migrations/ creating the collection. The
 * collection exists only on production, built by hand in the Admin UI, so a
 * server built from this tree cannot serve the client's travel items and the
 * schema gates fail: client_collection_targets.test.js holds every collection
 * the shipped sources name to the migrations, and TEMPLATE_OF must name every
 * collection a migration creates. This file closes both.
 *
 * SHAPE
 * -----
 * The fields mirror production as served on 2026-09-22, read through the same
 * public records endpoint the client calls: trip_id, item_type, date,
 * traveler_id, author_id, title, details, data_json. endDate is codified too -
 * TravelItemStore writes it for multi-day items even though no stored row
 * carries it yet, and a live schema without the column would silently drop the
 * value (the same masking shape the Brief 20 review measured on
 * intown_options.activity_level).
 *
 * There is no scope spine here on purpose: this collection predates the access
 * templates, the client authenticates nothing, and the rows key on trip_id and
 * traveler_id, not on a scope relation. The autodate pair still rides along,
 * because 012_autodate.js established that every collection carries it and
 * define() appends it on the create path.
 *
 * RULES
 * -----
 * T5 (all five rules null, superuser-only). Production currently serves the
 * collection to unauthenticated callers, which predates the access spine and
 * is exactly what the tree's law forbids. On a fresh dir this migration
 * creates the collection straight into T5. On a dir that already has the
 * collection - production - the UP step adopts it: applyTemplate is the one
 * writer of the five rule strings, and the autodate pair is added
 * idempotently the way 012 did for the collections built before define()
 * declared it. Applying this file to production therefore TIGHTENS the
 * collection in the same stroke, which is why it is tree-only until the apply
 * window Kelby schedules (the staging Brief 20 K40 records for 022): the
 * client must move to authenticated access in that same window (Brief 26).
 */
migrate((app) => {
  const { define, applyTemplate, timestampFields } = require(
    `${__hooks}/collection_rules.js`
  )

  let existing = null
  try {
    existing = app.findCollectionByNameOrId("trip_items")
  } catch (err) {
    existing = null
  }

  if (!existing) {
    const users = app.findCollectionByNameOrId("users")
    const scopes = app.findCollectionByNameOrId("scopes")
    define(app, users, scopes, "trip_items", "T5", [
      { type: "text", name: "trip_id", required: true, max: 64 },
      { type: "text", name: "item_type", required: true, max: 32 },
      { type: "text", name: "date", required: true, max: 32 },
      { type: "text", name: "endDate", required: false, max: 32 },
      { type: "text", name: "traveler_id", required: true, max: 64 },
      { type: "text", name: "author_id", required: false, max: 64 },
      { type: "text", name: "title", required: true, max: 255 },
      { type: "text", name: "details", required: false, max: 2000 },
      { type: "text", name: "data_json", required: false },
    ])
    return
  }

  // Adoption: the collection was built by hand on production before any
  // migration knew it. The rules go to TEMPLATE_OF[trip_items] through the one
  // writer, and the autodate pair rides along if the hand-built schema lacks
  // it. Fields are appended by name, never positionally, and an existing
  // created column is left alone so a second `migrate up` does nothing.
  applyTemplate(app, "trip_items")

  let hasDates = false
  try {
    hasDates = !!existing.fields.getByName("created")
  } catch (err) {
    hasDates = false
  }
  if (!hasDates) {
    for (const field of timestampFields()) {
      existing.fields.add(new Field(field))
    }
    app.save(existing)
  }
}, (app) => {
  // No-op on purpose, and this is the correct down step, not a missing one.
  // On production the collection predates this file and holds real rows, so a
  // down step that deleted it would drop data no migration owns; on a fresh
  // dir, production rollback is a pb_data restore, never `migrate down`
  // (tdd-01-architecture.md A.3).
})
