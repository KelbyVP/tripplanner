/// <reference path="../pb_data/types.d.ts" />
/**
 * Travel bookings (`trip_items`) — TP-18.
 *
 * Flight and hotel rows the phone already writes locally and POSTs to a
 * collection name that had no TEMPLATE_OF home. T1 trip Scope A: members read,
 * editors write — the same party itinerary graph as occasions and segments.
 * `traveler_id` remains a field ("all" or one named traveler); it is not a
 * second access template. No share-some subset picker.
 *
 * Not in PARENT_OF: the client supplies `scope` on create (same shape as
 * packing_plans / checkins that name their own scope). define() stamps
 * created/updated.
 */
migrate((app) => {
  const { define, rel } = require(`${__hooks}/collection_rules.js`)
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")
  const trips = app.findCollectionByNameOrId("trips")

  define(app, users, scopes, "trip_items", "T1", [
    rel("trip", trips.id, { required: true }),
    {
      type: "select",
      name: "item_type",
      required: true,
      maxSelect: 1,
      values: ["flight", "hotel"],
    },
    { type: "text", name: "date", required: true, max: 32 },
    { type: "text", name: "endDate", required: false, max: 32 },
    { type: "text", name: "traveler_id", required: true, max: 64 },
    { type: "text", name: "author_id", required: false, max: 64 },
    { type: "text", name: "title", required: false, max: 200 },
    { type: "text", name: "details", required: false, max: 2000 },
    { type: "text", name: "data_json", required: false, max: 20000 },
  ], {
    indexes: [
      "CREATE INDEX idx_trip_items_trip_date ON trip_items (trip, date)",
    ],
    migration: "023_trip_items.js",
  })

  // 020's outcome sweep cannot reach collections this migration creates.
  const outcomes = require(`${__hooks}/delete_outcomes.js`)
  const collection = app.findCollectionByNameOrId("trip_items")
  const changed = outcomes.applyToCollection(collection)
  if (changed.length) app.save(collection)
}, (app) => {
  try { app.delete(app.findCollectionByNameOrId("trip_items")) } catch (e) {}
})
