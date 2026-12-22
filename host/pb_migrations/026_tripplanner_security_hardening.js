/// <reference path="../pb_data/types.d.ts" />
/**
 * Security hardening migration (026):
 *   1. Harden `users.updateRule` to block client self-PATCH of `visible_peers`,
 *      `email`, and `verified`, and clear `manageRule` (using SPINE_RULES as
 *      the single source of truth).
 *   2. Add optional `scope` relation on `asset_workers` (unassigned rows fail
 *      closed) and index `(user, scope)` uniquely so a worker account can be
 *      scoped per trip without global cross-scope visibility.
 *   3. Re-apply `T8` (`artworks`, `captions`) and `T8R` (`trips`, `days`,
 *      `occasions`) via `applyTemplate` so asset worker access binds BOTH
 *      `user` and `scope` on the same `asset_workers:aw_s` row.
 *
 * Applied migrations 001..025 remain immutable. Port 8091 only.
 */
migrate((app) => {
  const rules = require(`${__hooks}/collection_rules.js`)
  const outcomes = require(`${__hooks}/delete_outcomes.js`)
  const { applyTemplate, SPINE_RULES } = rules

  const users = app.findCollectionByNameOrId("users")
  if (users) {
    users.listRule = SPINE_RULES.users.listRule
    users.viewRule = SPINE_RULES.users.viewRule
    users.createRule = SPINE_RULES.users.createRule
    users.updateRule = SPINE_RULES.users.updateRule
    users.deleteRule = SPINE_RULES.users.deleteRule
    users.manageRule = null
    app.save(users)
  }

  const scopes = app.findCollectionByNameOrId("scopes")
  const assetWorkers = app.findCollectionByNameOrId("asset_workers")
  if (assetWorkers && scopes) {
    let hasScope = false
    try {
      hasScope = !!assetWorkers.fields.getByName("scope")
    } catch (err) {
      hasScope = false
    }
    if (!hasScope) {
      assetWorkers.fields.add(
        new RelationField({
          name: "scope",
          collectionId: scopes.id,
          maxSelect: 1,
          required: false,
        })
      )
    }
    assetWorkers.indexes = (assetWorkers.indexes || [])
      .filter((sql) => !String(sql).includes("idx_asset_workers_user"))
      .concat([
        "CREATE UNIQUE INDEX idx_asset_workers_user_scope ON asset_workers (user, scope)",
      ])
    outcomes.applyToCollection(assetWorkers)
    app.save(assetWorkers)
  }

  for (const name of ["artworks", "captions", "trips", "days", "occasions"]) {
    applyTemplate(app, name)
  }
}, (app) => {
  // Forward-only fail-safe rollback: lock sensitive collections to null, never reopen "".
  for (const name of [
    "users",
    "asset_workers",
    "artworks",
    "captions",
    "trips",
    "days",
    "occasions",
  ]) {
    try {
      const col = app.findCollectionByNameOrId(name)
      col.listRule = null
      col.viewRule = null
      col.createRule = null
      col.updateRule = null
      col.deleteRule = null
      if (name === "users") col.manageRule = null
      app.save(col)
    } catch (e) {}
  }
})
