/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 07: packing_plans (T1). Shared define() from collection_rules.js.
 */
migrate((app) => {
  const { define, rel } = require(`${__hooks}/collection_rules.js`)
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")
  const trips = app.findCollectionByNameOrId("trips")
  const travelers = app.findCollectionByNameOrId("travelers")

  define(app, users, scopes, "packing_plans", "T1", [
    rel("trip", trips.id, { required: true, onDelete: "cascade" }),
    rel("traveler", travelers.id, { required: true, onDelete: "cascade" }),
    {
      type: "select",
      name: "status",
      required: false,
      maxSelect: 1,
      values: ["draft", "active", "packed", "archived"],
    },
    { type: "bool", name: "user_edited", required: false },
    { type: "text", name: "engine_version", required: false, max: 32 },
    { type: "text", name: "climate_pack_version", required: false, max: 32 },
    { type: "json", name: "prefs", required: false },
    { type: "json", name: "lines", required: false },
    { type: "json", name: "leave_out", required: false },
    { type: "json", name: "gaps", required: false },
    { type: "json", name: "stats", required: false },
    { type: "text", name: "notes", required: false, max: 400 },
  ])
}, (app) => {
  try { app.delete(app.findCollectionByNameOrId("packing_plans")) } catch (e) {}
})
