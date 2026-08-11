/// <reference path="../pb_data/types.d.ts" />
/**
 * travelers (T1), documents (T2), med_plans (T2), tasks (T1).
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
  const T2 = {
    listRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    viewRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    createRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    updateRule:
      '@request.auth.id != "" && scope.members.id ?= @request.auth.id && created_by = @request.auth.id',
    deleteRule:
      '@request.auth.id != "" && scope.members.id ?= @request.auth.id && created_by = @request.auth.id',
  }

  const travelers = new Collection({
    type: "base",
    name: "travelers",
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
        name: "user",
        collectionId: users.id,
        maxSelect: 1,
        required: true,
      },
      { type: "json", name: "sizes", required: false },
      { type: "json", name: "preferences", required: false },
      { type: "json", name: "dietary", required: false },
      { type: "json", name: "loyalty", required: false },
    ],
  })
  app.save(travelers)

  const documents = new Collection({
    type: "base",
    name: "documents",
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
        name: "traveler",
        collectionId: travelers.id,
        maxSelect: 1,
        required: false,
      },
      {
        type: "select",
        name: "kind",
        required: true,
        maxSelect: 1,
        values: ["passport", "visa", "boarding_pass", "insurance", "other"],
      },
      {
        type: "file",
        name: "file",
        required: false,
        maxSelect: 1,
        maxSize: 20971520,
        protected: true,
        mimeTypes: ["image/jpeg", "image/png", "image/webp", "application/pdf"],
      },
      { type: "date", name: "expires_on", required: false },
      { type: "number", name: "remediation_days", required: false },
      { type: "text", name: "label", required: false, max: 120 },
    ],
  })
  app.save(documents)

  const medPlans = new Collection({
    type: "base",
    name: "med_plans",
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
        name: "traveler",
        collectionId: travelers.id,
        maxSelect: 1,
        required: true,
      },
      { type: "text", name: "drug", required: true, max: 200 },
      { type: "text", name: "form", required: false, max: 80 },
      { type: "json", name: "schedule", required: false },
      { type: "text", name: "storage", required: false, max: 120 },
      { type: "json", name: "customs_flags", required: false },
    ],
  })
  app.save(medPlans)

  const tasks = new Collection({
    type: "base",
    name: "tasks",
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
      { type: "text", name: "title", required: true, max: 200 },
      { type: "text", name: "due_rule", required: false, max: 200 },
      { type: "number", name: "lead_days", required: false },
      {
        type: "select",
        name: "status",
        required: false,
        maxSelect: 1,
        values: ["open", "done", "skipped"],
      },
      { type: "text", name: "module", required: false, max: 80 },
    ],
  })
  app.save(tasks)
}, (app) => {
  for (const name of ["tasks", "med_plans", "documents", "travelers"]) {
    try { app.delete(app.findCollectionByNameOrId(name)) } catch {}
  }
})
