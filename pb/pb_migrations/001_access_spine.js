/// <reference path="../pb_data/types.d.ts" />
/**
 * Access spine: users (visible_peers), scopes, devices.
 *
 * Rule syntax note (PB 0.39): multi-relation must use `.id ?=` —
 *   members.id ?= @request.auth.id
 * not the bare form in contract prose (`members ?= ...`), which matches zero rows.
 */
migrate((app) => {
  const users = app.findCollectionByNameOrId("users")

  users.fields.add(new TextField({
    name: "display_name",
    required: false,
    max: 120,
  }))

  users.fields.add(new RelationField({
    name: "visible_peers",
    collectionId: users.id,
    maxSelect: 999,
    required: false,
  }))

  // Peer visibility — contract §7.1 safe form (visible_peers, not two-row scopes match).
  users.listRule =
    '@request.auth.id != "" && (id = @request.auth.id || @request.auth.visible_peers.id ?= id)'
  users.viewRule =
    '@request.auth.id != "" && (id = @request.auth.id || @request.auth.visible_peers.id ?= id)'
  users.createRule = null
  users.updateRule = "id = @request.auth.id"
  users.deleteRule = null

  app.save(users)

  // trip relation added in 002 after trips exists (no temporary trip_id field).
  const scopes = new Collection({
    type: "base",
    name: "scopes",
    listRule: '@request.auth.id != "" && members.id ?= @request.auth.id',
    viewRule: '@request.auth.id != "" && members.id ?= @request.auth.id',
    createRule: '@request.auth.id != ""',
    updateRule: '@request.auth.id != "" && owners.id ?= @request.auth.id',
    deleteRule: '@request.auth.id != "" && owners.id ?= @request.auth.id',
    fields: [
      { type: "text", name: "label", required: true, max: 120 },
      { type: "json", name: "enabled_modules", required: false },
      {
        type: "relation",
        name: "members",
        collectionId: users.id,
        maxSelect: 999,
        required: false,
      },
      {
        type: "relation",
        name: "editors",
        collectionId: users.id,
        maxSelect: 999,
        required: false,
      },
      {
        type: "relation",
        name: "owners",
        collectionId: users.id,
        maxSelect: 999,
        required: false,
      },
    ],
    indexes: ["CREATE INDEX idx_scopes_label ON scopes (label)"],
  })
  app.save(scopes)

  // T4 devices — author only
  const devices = new Collection({
    type: "base",
    name: "devices",
    listRule: '@request.auth.id != "" && created_by = @request.auth.id',
    viewRule: '@request.auth.id != "" && created_by = @request.auth.id',
    createRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    updateRule: '@request.auth.id != "" && created_by = @request.auth.id',
    deleteRule: '@request.auth.id != "" && created_by = @request.auth.id',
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
      { type: "text", name: "label", required: false, max: 120 },
      {
        type: "select",
        name: "platform",
        required: false,
        maxSelect: 1,
        values: ["android", "desktop", "camera", "other"],
      },
    ],
  })
  app.save(devices)
}, (app) => {
  try { app.delete(app.findCollectionByNameOrId("devices")) } catch (e) {}
  try { app.delete(app.findCollectionByNameOrId("scopes")) } catch (e) {}
  const users = app.findCollectionByNameOrId("users")
  try { users.fields.removeByName("visible_peers") } catch (e) {}
  try { users.fields.removeByName("display_name") } catch (e) {}
  users.listRule = "id = @request.auth.id"
  users.viewRule = "id = @request.auth.id"
  users.createRule = ""
  users.updateRule = "id = @request.auth.id"
  users.deleteRule = "id = @request.auth.id"
  app.save(users)
})
