/// <reference path="../pb_data/types.d.ts" />
/**
 * expenses (T2), cash_plans (T1).
 */
migrate((app) => {
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")
  const trips = app.findCollectionByNameOrId("trips")
  const days = app.findCollectionByNameOrId("days")

  const T1 = {
    listRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    viewRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    createRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
    updateRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
    deleteRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
  }
  const T2 = {
    listRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    viewRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    createRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    updateRule:
      '@request.auth.id != "" && scope.members.id ?= @request.auth.id && created_by = @request.auth.id',
    deleteRule:
      '@request.auth.id != "" && scope.members.id ?= @request.auth.id && created_by = @request.auth.id',
  }

  const expenses = new Collection({
    type: "base",
    name: "expenses",
    ...T2,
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
        required: false,
      },
      {
        type: "relation",
        name: "day",
        collectionId: days.id,
        maxSelect: 1,
        required: false,
      },
      { type: "number", name: "amount", required: true },
      { type: "text", name: "currency", required: true, max: 8 },
      {
        type: "relation",
        name: "payer",
        collectionId: users.id,
        maxSelect: 1,
        required: false,
      },
      { type: "text", name: "split_rule", required: false, max: 120 },
      { type: "text", name: "note", required: false, max: 400 },
    ],
  })
  app.save(expenses)

  const cashPlans = new Collection({
    type: "base",
    name: "cash_plans",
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
      { type: "text", name: "country", required: true, max: 80 },
      { type: "text", name: "currency", required: true, max: 8 },
      { type: "number", name: "amount", required: true },
      { type: "json", name: "denominations", required: false },
      { type: "json", name: "reasons", required: false },
    ],
  })
  app.save(cashPlans)
}, (app) => {
  for (const name of ["cash_plans", "expenses"]) {
    try { app.delete(app.findCollectionByNameOrId(name)) } catch {}
  }
})
