/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 02: document watches, task reminder fields, push_tokens, notice_log.
 * Extends existing documents/tasks; does not recreate them.
 */
migrate((app) => {
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")
  const documents = app.findCollectionByNameOrId("documents")
  const tasks = app.findCollectionByNameOrId("tasks")
  const travelers = app.findCollectionByNameOrId("travelers")
  const trips = app.findCollectionByNameOrId("trips")

  // ---- documents: standing watches ----
  documents.fields.add(new JSONField({
    name: "watch_rule",
    required: false,
  }))
  documents.fields.add(new DateField({
    name: "last_confirmed_on",
    required: false,
  }))
  app.save(documents)

  // ---- tasks: reminder engine ----
  tasks.fields.add(new NumberField({
    name: "buffer_days",
    required: false,
  }))
  tasks.fields.add(new NumberField({
    name: "remediation_days",
    required: false,
  }))
  tasks.fields.add(new DateField({
    name: "deadline",
    required: false,
  }))
  tasks.fields.add(new DateField({
    name: "fire_date",
    required: false,
  }))
  tasks.fields.add(new SelectField({
    name: "source",
    required: false,
    maxSelect: 1,
    values: ["trip", "watch"],
  }))
  tasks.fields.add(new TextField({
    name: "concern_key",
    required: false,
    max: 200,
  }))
  tasks.fields.add(new SelectField({
    name: "state",
    required: false,
    maxSelect: 1,
    values: ["open", "due", "sent", "confirmed", "dismissed"],
  }))
  tasks.fields.add(new TextField({
    name: "dismiss_reason",
    required: false,
    max: 400,
  }))
  tasks.fields.add(new RelationField({
    name: "traveler",
    collectionId: travelers.id,
    maxSelect: 1,
    required: false,
  }))
  tasks.fields.add(new RelationField({
    name: "document",
    collectionId: documents.id,
    maxSelect: 1,
    required: false,
  }))
  tasks.fields.add(new RelationField({
    name: "trip",
    collectionId: trips.id,
    maxSelect: 1,
    required: false,
  }))
  // Index for dedupe / daily eval lookup
  tasks.indexes.push("CREATE INDEX idx_tasks_concern ON tasks (concern_key)")
  tasks.indexes.push("CREATE INDEX idx_tasks_fire ON tasks (fire_date)")
  app.save(tasks)

  // ---- push_tokens (T4) ----
  const AUTH = '@request.auth.id != ""'
  const BY = "created_by = @request.auth.id"
  const SM = "scope.members.id ?= @request.auth.id"
  const T4 = {
    listRule: AUTH + " && " + BY,
    viewRule: AUTH + " && " + BY,
    createRule: AUTH + " && " + SM,
    updateRule: AUTH + " && " + BY,
    deleteRule: AUTH + " && " + BY,
  }

  const pushTokens = new Collection({
    type: "base",
    name: "push_tokens",
    listRule: T4.listRule,
    viewRule: T4.viewRule,
    createRule: T4.createRule,
    updateRule: T4.updateRule,
    deleteRule: T4.deleteRule,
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
      { type: "text", name: "token", required: true, max: 512 },
      {
        type: "select",
        name: "platform",
        required: false,
        maxSelect: 1,
        values: ["android", "other"],
      },
      { type: "text", name: "label", required: false, max: 120 },
      { type: "bool", name: "enabled", required: false },
    ],
    indexes: [
      "CREATE UNIQUE INDEX idx_push_tokens_token ON push_tokens (token)",
    ],
  })
  app.save(pushTokens)

  // ---- notice_log (T4) ----
  const noticeLog = new Collection({
    type: "base",
    name: "notice_log",
    listRule: T4.listRule,
    viewRule: T4.viewRule,
    createRule: T4.createRule,
    updateRule: T4.updateRule,
    deleteRule: T4.deleteRule,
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
        name: "task",
        collectionId: tasks.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "push_token",
        collectionId: pushTokens.id,
        maxSelect: 1,
        required: false,
      },
      {
        type: "select",
        name: "outcome",
        required: true,
        maxSelect: 1,
        values: ["sent", "failed", "skipped", "dry_run"],
      },
      { type: "text", name: "detail", required: false, max: 1000 },
      { type: "date", name: "attempted_on", required: false },
    ],
  })
  app.save(noticeLog)
}, (app) => {
  try { app.delete(app.findCollectionByNameOrId("notice_log")) } catch (e) {}
  try { app.delete(app.findCollectionByNameOrId("push_tokens")) } catch (e) {}

  const tasks = app.findCollectionByNameOrId("tasks")
  const taskDrop = [
    "buffer_days", "remediation_days", "deadline", "fire_date", "source",
    "concern_key", "state", "dismiss_reason", "traveler", "document", "trip",
  ]
  for (let i = 0; i < taskDrop.length; i++) {
    try { tasks.fields.removeByName(taskDrop[i]) } catch (e) {}
  }
  // Drop indexes added in up (best-effort by name in indexes array)
  tasks.indexes = (tasks.indexes || []).filter(function (ix) {
    return String(ix).indexOf("idx_tasks_concern") === -1 &&
      String(ix).indexOf("idx_tasks_fire") === -1
  })
  app.save(tasks)

  const documents = app.findCollectionByNameOrId("documents")
  try { documents.fields.removeByName("watch_rule") } catch (e) {}
  try { documents.fields.removeByName("last_confirmed_on") } catch (e) {}
  app.save(documents)
})
