/// <reference path="../pb_data/types.d.ts" />
/**
 * Phase 3 schema and access-rule wave:
 *   1. Add `rev` and `contested_fields` to post-020 scoped collections
 *      (022 intown collections and 023 `trip_items`) so every scoped base
 *      collection participates uniformly in the 6.9 revision & conflict kernel.
 *   2. Add `revoked_on` on `devices` so revoked device ids are rejected on
 *      `/api/tp/sync/push` and `/api/tp/sync/pull`.
 *   3. Move `backup_targets` from `T3` to `T3O` so non-owner scope members
 *      cannot read a partner's connected Google Drive `account_id`,
 *      `folder_id`, `token_ref`, or `key_ref`.
 */
migrate((app) => {
  const rules = require(`${__hooks}/collection_rules.js`)
  const { applyTemplate } = rules

  const POST_020_SCOPED = [
    "taste_profiles",
    "intown_interests",
    "intown_windows",
    "intown_options",
    "intown_votes",
    "intown_itineraries",
    "trip_items",
  ]

  function hasField(collection, name) {
    try {
      return !!collection.fields.getByName(name)
    } catch (err) {
      return false
    }
  }

  for (const name of POST_020_SCOPED) {
    let collection
    try {
      collection = app.findCollectionByNameOrId(name)
    } catch (err) {
      continue
    }
    if (!collection || collection.type !== "base") continue
    if (!hasField(collection, "scope")) continue
    let dirty = false
    if (!hasField(collection, "rev")) {
      collection.fields.add(new NumberField({ name: "rev", required: false }))
      dirty = true
    }
    if (!hasField(collection, "contested_fields")) {
      collection.fields.add(new JSONField({ name: "contested_fields", required: false }))
      dirty = true
    }
    if (dirty) app.save(collection)
  }

  const devices = app.findCollectionByNameOrId("devices")
  if (!hasField(devices, "revoked_on")) {
    devices.fields.add(new DateField({ name: "revoked_on", required: false }))
    app.save(devices)
  }

  applyTemplate(app, "backup_targets")
}, (app) => {
  const rules = require(`${__hooks}/collection_rules.js`)
  const POST_020_SCOPED = [
    "taste_profiles",
    "intown_interests",
    "intown_windows",
    "intown_options",
    "intown_votes",
    "intown_itineraries",
    "trip_items",
  ]

  for (const name of POST_020_SCOPED) {
    try {
      const col = app.findCollectionByNameOrId(name)
      try { col.fields.removeByName("rev") } catch (e) {}
      try { col.fields.removeByName("contested_fields") } catch (e) {}
      app.save(col)
    } catch (e) {}
  }

  try {
    const devices = app.findCollectionByNameOrId("devices")
    devices.fields.removeByName("revoked_on")
    app.save(devices)
  } catch (e) {}

  try {
    const bt = app.findCollectionByNameOrId("backup_targets")
    const t3 = rules.RULES.T3
    bt.listRule = t3.listRule
    bt.viewRule = t3.viewRule
    bt.createRule = t3.createRule
    bt.updateRule = t3.updateRule
    bt.deleteRule = t3.deleteRule
    app.save(bt)
  } catch (e) {}
})
