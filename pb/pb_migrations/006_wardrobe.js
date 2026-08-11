/// <reference path="../pb_data/types.d.ts" />
/**
 * items (T1), outfits (T1), attribute_packs (T3), quota_targets (T3).
 */
migrate((app) => {
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")
  const travelers = app.findCollectionByNameOrId("travelers")
  const occasions = app.findCollectionByNameOrId("occasions")

  const T1 = {
    listRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    viewRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    createRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
    updateRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
    deleteRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
  }
  const T3 = {
    listRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    viewRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    createRule: '@request.auth.id != "" && scope.owners.id ?= @request.auth.id',
    updateRule: '@request.auth.id != "" && scope.owners.id ?= @request.auth.id',
    deleteRule: '@request.auth.id != "" && scope.owners.id ?= @request.auth.id',
  }

  const items = new Collection({
    type: "base",
    name: "items",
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
        name: "traveler",
        collectionId: travelers.id,
        maxSelect: 1,
        required: false,
      },
      { type: "text", name: "category", required: true, max: 80 },
      { type: "text", name: "name", required: false, max: 120 },
      { type: "json", name: "attributes", required: false },
      {
        type: "select",
        name: "state",
        required: false,
        maxSelect: 1,
        values: ["owned", "to_buy", "packed", "worn"],
      },
    ],
  })
  app.save(items)

  const outfits = new Collection({
    type: "base",
    name: "outfits",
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
        name: "traveler",
        collectionId: travelers.id,
        maxSelect: 1,
        required: false,
      },
      {
        type: "relation",
        name: "items",
        collectionId: items.id,
        maxSelect: 50,
        required: false,
      },
      { type: "number", name: "score", required: false },
    ],
  })
  app.save(outfits)

  const attributePacks = new Collection({
    type: "base",
    name: "attribute_packs",
    ...T3,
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
      { type: "text", name: "name", required: true, max: 120 },
      { type: "json", name: "rules", required: false },
    ],
  })
  app.save(attributePacks)

  const quotaTargets = new Collection({
    type: "base",
    name: "quota_targets",
    ...T3,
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
        name: "pack",
        collectionId: attributePacks.id,
        maxSelect: 1,
        required: true,
      },
      { type: "text", name: "key", required: true, max: 80 },
      { type: "number", name: "target", required: true },
    ],
  })
  app.save(quotaTargets)
}, (app) => {
  for (const name of ["quota_targets", "attribute_packs", "outfits", "items"]) {
    try { app.delete(app.findCollectionByNameOrId(name)) } catch {}
  }
})
