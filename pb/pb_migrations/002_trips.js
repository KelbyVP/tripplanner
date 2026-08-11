/// <reference path="../pb_data/types.d.ts" />
/**
 * Trip structure: trips, segments, days.
 * Templates T1. Contract §5 trip structure + §5.2.
 */
migrate((app) => {
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")

  const T1 = {
    listRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    viewRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    createRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
    updateRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
    deleteRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
  }

  const trips = new Collection({
    type: "base",
    name: "trips",
    ...T1,
    fields: [
      {
        type: "relation",
        name: "scope",
        collectionId: scopes.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "created_by",
        collectionId: users.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "select",
        name: "type",
        required: true,
        maxSelect: 1,
        values: ["cruise", "road", "general"],
      },
      { type: "text", name: "name", required: true, max: 200 },
      { type: "date", name: "start", required: true },
      { type: "date", name: "end", required: true },
      { type: "text", name: "reservation", required: false, max: 64 },
      { type: "text", name: "ship", required: false, max: 120 },
    ],
  })
  app.save(trips)

  // Wire scopes.trip as a real relation now that trips exists.
  // Drop trip_id text field; add trip relation.
  try {
    scopes.fields.removeByName("trip_id")
  } catch {}
  scopes.fields.add(new RelationField({
    name: "trip",
    collectionId: trips.id,
    maxSelect: 1,
    required: false,
  }))
  app.save(scopes)

  const segments = new Collection({
    type: "base",
    name: "segments",
    ...T1,
    fields: [
      {
        type: "relation",
        name: "scope",
        collectionId: scopes.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "created_by",
        collectionId: users.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "trip",
        collectionId: trips.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "select",
        name: "kind",
        required: true,
        maxSelect: 1,
        values: ["sail", "flight", "drive", "stay"],
      },
      { type: "date", name: "start", required: false },
      { type: "date", name: "end", required: false },
      { type: "text", name: "operator", required: false, max: 120 },
    ],
  })
  app.save(segments)

  const days = new Collection({
    type: "base",
    name: "days",
    ...T1,
    fields: [
      {
        type: "relation",
        name: "scope",
        collectionId: scopes.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "created_by",
        collectionId: users.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "trip",
        collectionId: trips.id,
        maxSelect: 1,
        required: true,
      },
      { type: "date", name: "date", required: true },
      {
        type: "select",
        name: "kind",
        required: true,
        maxSelect: 1,
        values: ["port", "sea", "drive", "rest", "embark", "disembark"],
      },
      { type: "text", name: "port_name", required: false, max: 120 },
      { type: "text", name: "country", required: false, max: 80 },
      { type: "text", name: "currency", required: false, max: 8 },
      { type: "number", name: "ship_time_offset_min", required: false },
    ],
  })
  app.save(days)
}, (app) => {
  for (const name of ["days", "segments"]) {
    try { app.delete(app.findCollectionByNameOrId(name)) } catch {}
  }
  const scopes = app.findCollectionByNameOrId("scopes")
  try { scopes.fields.removeByName("trip") } catch {}
  scopes.fields.add(new TextField({ name: "trip_id", required: false, max: 32 }))
  app.save(scopes)
  try { app.delete(app.findCollectionByNameOrId("trips")) } catch {}
})
