/// <reference path="../pb_data/types.d.ts" />
/**
 * backup_targets is T3 write (owner) and owner-only read.
 * Stock T3 list/view is member-read; a couple partner must not
 * see token_ref. Re-apply must not recreate.
 */
migrate((app) => {
  const { define, AUTH, SO } = require(`${__hooks}/collection_rules.js`)
  try {
    app.findCollectionByNameOrId("backup_targets")
  } catch (err) {
    const users = app.findCollectionByNameOrId("users")
    const scopes = app.findCollectionByNameOrId("scopes")
    define(app, users, scopes, "backup_targets", "T3", [
      {
        type: "select",
        name: "provider",
        required: true,
        maxSelect: 1,
        values: ["google_drive"],
      },
      { type: "text", name: "account_id", required: true, max: 320 },
      { type: "text", name: "folder_id", required: true, max: 256 },
      { type: "text", name: "token_ref", required: true, max: 120 },
      { type: "text", name: "key_ref", required: false, max: 120 },
    ], {
      migration: "021",
    })
  }

  const col = app.findCollectionByNameOrId("backup_targets")
  const ownerRead = AUTH + " && " + SO
  if (col.listRule !== ownerRead || col.viewRule !== ownerRead) {
    col.listRule = ownerRead
    col.viewRule = ownerRead
    app.save(col)
  }
}, (app) => {
  try { app.delete(app.findCollectionByNameOrId("backup_targets")) } catch (e) {}
})
