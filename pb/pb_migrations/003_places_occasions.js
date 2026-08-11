/// <reference path="../pb_data/types.d.ts" />
/**
 * places (T5), occasions (T1), activities (T1).
 */
migrate((app) => {
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")
  const days = app.findCollectionByNameOrId("days")

  const T1 = {
    listRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    viewRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    createRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
    updateRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
    deleteRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
  }

  // T5 — server only
  const places = new Collection({
    type: "base",
    name: "places",
    listRule: null,
    viewRule: null,
    createRule: null,
    updateRule: null,
    deleteRule: null,
    fields: [
      {
        type: "relation",
        name: "scope",
        collectionId: scopes.id,
        maxSelect: 1,
        required: false,
      },
      {
        type: "relation",
        name: "created_by",
        collectionId: users.id,
        maxSelect: 1,
        required: false,
      },
      { type: "text", name: "name", required: true, max: 200 },
      { type: "text", name: "country", required: false, max: 80 },
      { type: "json", name: "coords", required: false },
      {
        type: "select",
        name: "type",
        required: true,
        maxSelect: 1,
        values: ["port", "city", "stop", "attraction"],
      },
    ],
  })
  app.save(places)

  const occasions = new Collection({
    type: "base",
    name: "occasions",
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
        name: "day",
        collectionId: days.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "select",
        name: "kind",
        required: true,
        maxSelect: 1,
        values: ["excursion", "dinner", "show", "pool", "transit", "lunch", "other"],
      },
      { type: "text", name: "start", required: false, max: 32 },
      { type: "text", name: "end", required: false, max: 32 },
      { type: "text", name: "dress_code", required: false, max: 80 },
      {
        type: "select",
        name: "exposure",
        required: false,
        maxSelect: 1,
        values: ["indoor", "outdoor", "mixed"],
      },
      {
        type: "select",
        name: "activity_level",
        required: false,
        maxSelect: 1,
        values: ["low", "moderate", "high"],
      },
    ],
  })
  app.save(occasions)

  const activities = new Collection({
    type: "base",
    name: "activities",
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
        name: "occasion",
        collectionId: occasions.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "place",
        collectionId: places.id,
        maxSelect: 1,
        required: false,
      },
      { type: "number", name: "cost", required: false },
      { type: "text", name: "booking_ref", required: false, max: 80 },
      { type: "bool", name: "cash_required", required: false },
      {
        type: "select",
        name: "status",
        required: false,
        maxSelect: 1,
        values: ["planned", "booked", "done", "cancelled"],
      },
    ],
  })
  app.save(activities)
}, (app) => {
  for (const name of ["activities", "occasions", "places"]) {
    try { app.delete(app.findCollectionByNameOrId(name)) } catch {}
  }
})
