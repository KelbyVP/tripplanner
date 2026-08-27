/// <reference path="../pb_data/types.d.ts" />
/**
 * Every collection carries created/updated.
 *
 * WHY
 * ---
 * `define()` (host/pb_hooks/collection_rules.js) never appended an autodate pair,
 * and `001_access_spine.js` hand-built `scopes` without one. The only autodate
 * in the tree came from `1786677406_updated_artworks.js`, an Admin-UI file that
 * patched exactly one collection by its generated id. So 31 of 33 collections
 * had neither field while four comparators sorted on them
 * (`host/tools/export-caption-bundle-lib.mjs`, `host/tools/export-artwork-bundle-lib.mjs`,
 * `host/tools/caption-worker-lib.mjs`, `host/tools/artwork-worker-lib.mjs`). Every
 * comparison returned 0, so a stale published caption kept the
 * `subject_key|role` slot and the regenerated one was marked superseded.
 *
 * `define()` and `001` now declare the pair, so a data dir built by the current
 * migration tree already has it and this migration is a no-op there. A data dir
 * built by an EARLIER revision - production - does not, so this adds the pair.
 *
 * HOW
 * ---
 * Collections are resolved BY NAME, never by a generated id
 * (tdd-01-architecture.md A.4), and fields are appended with `fields.add`, never
 * a positional `addAt` that assumes a field count.
 *
 * Idempotent: a collection that already carries `created` is skipped, so
 * production's already-patched `artworks` does not abort the run and a second
 * `migrate up` does nothing.
 *
 * BACKFILL
 * --------
 * PocketBase adds an autodate column as `TEXT DEFAULT '' NOT NULL` and does not
 * backfill. Without the UPDATE below every pre-existing row keeps `created = ''`
 * and every comparison still ties - the defect would survive on exactly the data
 * that has it. The sentinel is not a fabricated ordering: a row written before
 * this migration has no recorded creation time, and "deterministically oldest"
 * is the honest and correct answer for the export sorts.
 */
migrate((app) => {
  const { timestampFields } = require(`${__hooks}/collection_rules.js`)

  // Every application collection. `users` is PocketBase's built-in auth
  // collection and already carries the pair; it is not ours to patch.
  const COLLECTIONS = [
    "activities",
    "album_media",
    "albums",
    "artworks",
    "attribute_packs",
    "captions",
    "cash_plans",
    "conflicts",
    "days",
    "device_clocks",
    "devices",
    "documents",
    "expenses",
    "facts",
    "items",
    "med_plans",
    "memories",
    "notice_log",
    "occasions",
    "outfits",
    "packing_plans",
    "places",
    "push_tokens",
    "quota_targets",
    "scopes",
    "segments",
    "share_proposals",
    "sources",
    "sync_log",
    "tasks",
    "travelers",
    "trips",
  ]

  const SENTINEL = "1970-01-01 00:00:00.000Z"

  for (const name of COLLECTIONS) {
    const collection = app.findCollectionByNameOrId(name)

    let already = false
    try {
      already = !!collection.fields.getByName("created")
    } catch (err) {
      already = false
    }
    if (already) continue

    for (const field of timestampFields()) {
      collection.fields.add(new Field(field))
    }
    app.save(collection)

    app
      .db()
      .newQuery(
        "UPDATE {{" +
          name +
          "}} SET [[created]] = {:sentinel}, [[updated]] = {:sentinel} " +
          "WHERE [[created]] = ''"
      )
      .bind({ sentinel: SENTINEL })
      .execute()
  }
}, (app) => {
  // No-op on purpose, and this is the correct down step, not a missing one.
  //
  // The UP step only ever adds a field to a data dir built BEFORE define() and
  // 001 declared the pair. On a dir built by the current tree it adds nothing,
  // so removing the pair here would strip fields define() and 001 own and leave
  // the schema in a state no migration describes.
  //
  // Production rollback is a pb_data restore, never `migrate down`
  // (tdd-01-architecture.md A.3).
})
