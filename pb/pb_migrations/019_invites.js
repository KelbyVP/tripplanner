/// <reference path="../pb_data/types.d.ts" />
/**
 * invites is T5, unscoped, server-only. No expires field.
 * Re-apply must not recreate; field ids stay on the existing collection.
 */
migrate((app) => {
  try {
    app.findCollectionByNameOrId("invites")
    return
  } catch (err) {}

  const { define, rel } = require(`${__hooks}/collection_rules.js`)
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")

  define(app, users, scopes, "invites", "T5", [
    { type: "text", name: "code", required: true },
    rel("user", users.id, { required: true, onDelete: "block" }),
    rel("home_scope", scopes.id, { required: true, onDelete: "block" }),
    rel("granted_scopes", scopes.id, {
      maxSelect: 99,
      required: false,
      onDelete: "null-and-tolerate",
    }),
    { type: "date", name: "redeemed", required: false },
    rel("created_by", users.id, { required: true, onDelete: "block" }),
  ], {
    scoped: false,
    migration: "019",
    indexes: ["CREATE UNIQUE INDEX idx_invites_code ON invites (code)"],
  })
}, (app) => {
  try { app.delete(app.findCollectionByNameOrId("invites")) } catch (e) {}
})
