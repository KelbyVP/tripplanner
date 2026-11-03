/// <reference path="../pb_data/types.d.ts" />
/**
 * Asset worker least privilege (migration 024).
 *
 * The render host's worker is an ordinary users row named in the server-only
 * asset_workers collection. It is not a scope editor. T8 lets it read and
 * update artworks and captions, and not create or delete them. T8R lets it
 * read trips, days, and occasions only in a scope that already holds an
 * artwork or a caption, and not write them. applyTemplate is the only writer
 * of the five rule strings.
 */
migrate((app) => {
  const rules = require(`${__hooks}/collection_rules.js`)
  const { define, rel, applyTemplate } = rules
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")

  define(app, users, scopes, "asset_workers", "T5", [
    rel("user", users.id, { required: true }),
  ], {
    indexes: [
      "CREATE UNIQUE INDEX idx_asset_workers_user ON asset_workers (user)",
    ],
    migration: "024_asset_workers.js",
  })

  const outcomes = require(`${__hooks}/delete_outcomes.js`)
  const collection = app.findCollectionByNameOrId("asset_workers")
  const changed = outcomes.applyToCollection(collection)
  if (changed.length) app.save(collection)

  applyTemplate(app, "artworks")
  applyTemplate(app, "captions")
  applyTemplate(app, "trips")
  applyTemplate(app, "days")
  applyTemplate(app, "occasions")
}, (app) => {
  const rules = require(`${__hooks}/collection_rules.js`)
  const t1 = rules.RULES.T1
  for (const name of ["artworks", "captions", "trips", "days", "occasions"]) {
    try {
      const collection = app.findCollectionByNameOrId(name)
      collection.listRule = t1.listRule
      collection.viewRule = t1.viewRule
      collection.createRule = t1.createRule
      collection.updateRule = t1.updateRule
      collection.deleteRule = t1.deleteRule
      app.save(collection)
    } catch (e) {}
  }
  try { app.delete(app.findCollectionByNameOrId("asset_workers")) } catch (e) {}
})
