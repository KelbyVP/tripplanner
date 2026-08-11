/// <reference path="../pb_data/types.d.ts" />
/**
 * conflicts (T1), device_clocks (T4), facts (T5), sources (T5), sync_log (T4).
 */
migrate((app) => {
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")
  const devices = app.findCollectionByNameOrId("devices")
  const segments = app.findCollectionByNameOrId("segments")

  const T1 = {
    listRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    viewRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    createRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
    updateRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
    deleteRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
  }
  const T4 = {
    listRule: '@request.auth.id != "" && created_by = @request.auth.id',
    viewRule: '@request.auth.id != "" && created_by = @request.auth.id',
    createRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    updateRule: '@request.auth.id != "" && created_by = @request.auth.id',
    deleteRule: '@request.auth.id != "" && created_by = @request.auth.id',
  }

  const conflicts = new Collection({
    type: "base",
    name: "conflicts",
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
      { type: "text", name: "entity_ref", required: true, max: 200 },
      { type: "text", name: "field", required: true, max: 80 },
      { type: "json", name: "versions", required: false },
      {
        type: "relation",
        name: "participants",
        collectionId: users.id,
        maxSelect: 50,
        required: false,
      },
      { type: "json", name: "thread", required: false },
      { type: "text", name: "resolution", required: false, max: 200 },
    ],
  })
  app.save(conflicts)

  const deviceClocks = new Collection({
    type: "base",
    name: "device_clocks",
    ...T4,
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
        name: "device",
        collectionId: devices.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "segment",
        collectionId: segments.id,
        maxSelect: 1,
        required: false,
      },
      { type: "number", name: "detected_offset", required: false },
      { type: "number", name: "confidence", required: false },
    ],
  })
  app.save(deviceClocks)

  const sources = new Collection({
    type: "base",
    name: "sources",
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
      { type: "url", name: "url", required: false },
      {
        type: "select",
        name: "class",
        required: false,
        maxSelect: 1,
        values: ["official", "vendor", "derived", "manual"],
      },
    ],
  })
  app.save(sources)

  const facts = new Collection({
    type: "base",
    name: "facts",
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
      { type: "text", name: "subject_ref", required: true, max: 200 },
      { type: "text", name: "key", required: true, max: 120 },
      { type: "json", name: "value", required: false },
      {
        type: "relation",
        name: "source",
        collectionId: sources.id,
        maxSelect: 1,
        required: false,
      },
      { type: "date", name: "observed_on", required: false },
      { type: "number", name: "confidence", required: false },
    ],
  })
  app.save(facts)

  const syncLog = new Collection({
    type: "base",
    name: "sync_log",
    ...T4,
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
        name: "device",
        collectionId: devices.id,
        maxSelect: 1,
        required: false,
      },
      {
        type: "select",
        name: "status",
        required: true,
        maxSelect: 1,
        values: ["ok", "error", "partial"],
      },
      { type: "text", name: "detail", required: false, max: 1000 },
    ],
  })
  app.save(syncLog)
}, (app) => {
  for (const name of ["sync_log", "facts", "sources", "device_clocks", "conflicts"]) {
    try { app.delete(app.findCollectionByNameOrId(name)) } catch {}
  }
})
