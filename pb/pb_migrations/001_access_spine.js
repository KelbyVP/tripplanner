/// <reference path="../pb_data/types.d.ts" />
/**
 * Access spine only: users (visible_peers) + scopes.
 * All other collections (including devices) live in 002 with the RULES factory.
 *
 * Rule syntax note (PB 0.39): multi-relation must use `.id ?=` —
 *   members.id ?= @request.auth.id
 * not the bare form in contract prose (`members ?= ...`), which matches zero rows.
 */
migrate((app) => {
  // `scopes` is the one collection built by hand rather than through define(),
  // so it must ask for the same autodate pair define() appends. Same source,
  // never a second literal.
  const { timestampFields } = require(`${__hooks}/collection_rules.js`)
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

  users.listRule =
    '@request.auth.id != "" && (id = @request.auth.id || @request.auth.visible_peers.id ?= id)'
  users.viewRule =
    '@request.auth.id != "" && (id = @request.auth.id || @request.auth.visible_peers.id ?= id)'
  users.createRule = null
  users.updateRule = "id = @request.auth.id"
  users.deleteRule = null

  app.save(users)

  // trip relation added in 002 after trips exists.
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
    ].concat(timestampFields()),
    indexes: ["CREATE INDEX idx_scopes_label ON scopes (label)"],
  })
  app.save(scopes)
}, (app) => {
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
