/// <reference path="../pb_data/types.d.ts" />
/**
 * TDD Phase 1's migration wave (tdd-01-architecture.md 8, steps 1.2 tail,
 * 1.3, 1.4, 1.6, 1.10, 1.11, 1.12, 1.16, 1.18, 1.19, 1.20).
 *
 * The phase says "one migration wave" and means it: every schema change Phase 1
 * asks for rides here, because each one of them alone would be a separate
 * production window, and a rule that names a field the schema lacks fails
 * closed and hides live rows (access-control-contract.md 11).
 *
 * What lands, in the order it lands:
 *
 *   1.2 tail   `rev` and `contested_fields` on the synced set (6.9). The synced
 *              set is "every define() collection with a scope relation" - so it
 *              is DISCOVERED here, not listed, the same way denorm discovers
 *              which collections it applies to.
 *   1.3        Every relation's delete outcome, from delete_outcomes.js. The
 *              table is the author of `required` and `cascadeDelete` on every
 *              relation in the schema from this migration on. Cascades stay
 *              disabled (K4, step 1.15).
 *   1.4        `devices` -> T7. C12: T4 keyed `created_by`, so a device the
 *              owner enrolled for another traveler was invisible to that
 *              traveler and could not be revoked by them.
 *   1.6        `published_media` T1 (S15). The published surface of the media
 *              plane; `memories` stays T4 and stays default-deny.
 *   1.7        `invites` T5, unscoped (D13, D25).
 *   1.10       `conflicts` -> T6, and `notice_log.task` optional beside a new
 *              `conflict` relation and `subject_ref` (6.9.6).
 *   1.11       `backup_targets` T3 (C27, D26). One row per scope.
 *   1.12       `album_exclusions` T3 (6.8.4).
 *   1.16       `days.ship_time_offset_min` (C13) - see the long note below; the
 *              column cannot carry the answer and the request guard does.
 *   1.18       Licensing on `sources` (C28).
 *   1.19       Plane 3b: `claims`, `ships`, `decks`, `cabins`, and
 *              `facts.source` multi (S28).
 *   1.20       Per-trip packing state (S12): `items.state` goes, and
 *              `packing_plans.item_states` carries it per trip.
 *
 * Tree-only. Applying it to :8091 is a K-4-class ops step and is Kelby's.
 */
migrate((app) => {
  const rules = require(`${__hooks}/collection_rules.js`)
  const outcomes = require(`${__hooks}/delete_outcomes.js`)
  const { define, rel, patchRelation, applyTemplate } = rules
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")

  // ---- 1.7  invites (T5, unscoped). Contract 7.5 / 11. -------------------
  define(app, users, scopes, "invites", "T5", [
    { type: "text", name: "code", required: true, max: 64 },
    rel("user", users.id, { required: true }),
    rel("home_scope", scopes.id, { required: true }),
    { type: "json", name: "granted_scopes", required: false },
    { type: "bool", name: "redeemed", required: false },
    { type: "date", name: "redeemed_on", required: false },
    // T5 is unscoped, so define() adds no created_by pair. An invite still
    // records who minted it, because contract 11 names the field and because
    // the mint route refuses a caller who does not own every named scope.
    rel("created_by", users.id, { required: true }),
  ], {
    migration: "020",
    indexes: ["CREATE UNIQUE INDEX idx_invites_code ON invites (code)"],
  })

  // ---- 1.6  published_media (T1). Contract 7.4 / 11, TDD 6.8.2. ----------
  const memories = app.findCollectionByNameOrId("memories")
  const days = app.findCollectionByNameOrId("days")
  define(app, users, scopes, "published_media", "T1", [
    rel("source_memory", memories.id, { required: false }),
    rel("day", days.id, { required: false }),
    {
      type: "select",
      name: "kind",
      required: true,
      maxSelect: 1,
      values: ["photo", "voice", "note", "video"],
    },
    {
      type: "file",
      name: "media",
      required: false,
      maxSelect: 1,
      maxSize: 52428800,
      protected: true,
      mimeTypes: [
        "image/jpeg",
        "image/png",
        "image/webp",
        "audio/mpeg",
        "audio/mp4",
        "audio/wav",
        "video/mp4",
      ],
    },
    { type: "text", name: "caption", required: false, max: 500 },
    { type: "text", name: "captured_at", required: false, max: 40 },
    { type: "text", name: "ship_time", required: false, max: 40 },
  ], { migration: "020" })

  // ---- 1.12  album_exclusions (T3). TDD 6.8.4. --------------------------
  const albums = app.findCollectionByNameOrId("albums")
  define(app, users, scopes, "album_exclusions", "T3", [
    rel("album", albums.id, { required: true }),
    rel("memory", memories.id, { required: true }),
    { type: "text", name: "reason", required: false, max: 200 },
  ], { migration: "020" })

  // ---- 1.11  backup_targets (T3). TDD 6.8.7, C27, D26. ------------------
  // T3 and not T1: a destination carries one partner's connected account, and
  // T1 would show it to the whole scope.
  define(app, users, scopes, "backup_targets", "T3", [
    {
      type: "select",
      name: "provider",
      required: true,
      maxSelect: 1,
      values: ["google_drive"],
    },
    { type: "text", name: "account_id", required: true, max: 200 },
    { type: "text", name: "folder_id", required: true, max: 200 },
    // A REFERENCE to the stored OAuth token, never the token. The credential
    // store is DPAPI on SERVER-2019, outside pb_data.
    { type: "text", name: "token_ref", required: true, max: 200 },
    { type: "bool", name: "encrypt", required: false },
    { type: "text", name: "key_ref", required: false, max: 200 },
    { type: "date", name: "last_run_at", required: false },
    { type: "date", name: "last_verified_at", required: false },
  ], {
    migration: "020",
    // One row per scope. A scope with no row is reported unbacked, never
    // defaulted to another person's destination (D26).
    indexes: [
      "CREATE UNIQUE INDEX idx_backup_targets_scope ON backup_targets (scope)",
    ],
  })

  // ---- 1.19  Plane 3b schema (S28, TDD 6.3b). ---------------------------
  // Enrichment folds many source claims into one current fact. `facts` already
  // exists and holds the fold; `claims` is what gets folded, and it is the one
  // collection whose cardinality is many-per-key on purpose.
  const sources = app.findCollectionByNameOrId("sources")
  define(app, users, scopes, "claims", "T5", [
    { type: "text", name: "subject_ref", required: true, max: 200 },
    { type: "text", name: "key", required: true, max: 120 },
    { type: "json", name: "value", required: false },
    rel("source", sources.id, { required: true }),
    { type: "date", name: "observed_on", required: false },
    { type: "number", name: "confidence", required: false },
    { type: "text", name: "rule_version", required: false, max: 32 },
    {
      type: "select",
      name: "stage",
      required: true,
      maxSelect: 1,
      values: ["ingest", "parse", "extract", "aggregate", "serve"],
    },
  ], {
    migration: "020",
    indexes: ["CREATE INDEX idx_claims_subject ON claims (subject_ref, key)"],
  })

  const shipsId = define(app, users, scopes, "ships", "T5", [
    { type: "text", name: "name", required: true, max: 200 },
    { type: "text", name: "line", required: false, max: 120 },
    { type: "text", name: "imo", required: false, max: 32 },
  ], { migration: "020" })

  const decksId = define(app, users, scopes, "decks", "T5", [
    rel("ship", shipsId, { required: true }),
    { type: "number", name: "number", required: false },
    { type: "text", name: "name", required: false, max: 120 },
  ], { migration: "020" })

  define(app, users, scopes, "cabins", "T5", [
    rel("ship", shipsId, { required: true }),
    rel("deck", decksId, { required: false }),
    { type: "text", name: "number", required: true, max: 32 },
    { type: "text", name: "category", required: false, max: 80 },
  ], { migration: "020" })

  // `facts.source` was maxSelect 1, which is exactly the constraint 6.3b says
  // enrichment must not have: one fact is folded from several sources.
  const facts = app.findCollectionByNameOrId("facts")
  patchRelation(facts, "source", { maxSelect: 8 })
  app.save(facts)

  // ---- 1.18  Licensing on sources (C28). --------------------------------
  // Store-time and export-time checks read these; license_lib.js is the one
  // author of what they mean. Every field is optional at the column so
  // assertSourceLicense is the single author of the refusal and there is one
  // message, the shape 2b.7 settled for quota_targets.
  // The column's values come from `license_lib.licenseKeys()`, which exists in
  // that file for exactly this and was being ignored here. Typing the seven
  // names out again would be a second home for the vocabulary: an eighth
  // licence would then be accepted by `decideSourceLicense` and refused by the
  // column, with the refusal coming from PocketBase rather than from the one
  // author of what a licence means.
  const licenseLib = require(`${__hooks}/license_lib.js`)
  const sourcesCol = app.findCollectionByNameOrId("sources")
  sourcesCol.fields.add(new SelectField({
    name: "license",
    required: false,
    maxSelect: 1,
    values: licenseLib.licenseKeys(),
  }))
  sourcesCol.fields.add(new URLField({ name: "license_url", required: false }))
  sourcesCol.fields.add(new TextField({
    name: "attribution",
    required: false,
    max: 300,
  }))
  sourcesCol.fields.add(new DateField({ name: "retrieved_on", required: false }))
  app.save(sourcesCol)

  // ---- 1.10  notice_log gains a conflict subject (6.9.6). ---------------
  // `task` becomes optional in the delete-outcome sweep below; this is the
  // other half - a notice may be about a conflict instead.
  const conflicts = app.findCollectionByNameOrId("conflicts")
  const noticeLog = app.findCollectionByNameOrId("notice_log")
  noticeLog.fields.add(new RelationField({
    name: "conflict",
    collectionId: conflicts.id,
    maxSelect: 1,
    required: false,
  }))
  noticeLog.fields.add(new TextField({
    name: "subject_ref",
    required: false,
    max: 200,
  }))
  app.save(noticeLog)

  // ---- 1.20  Per-trip packing state (S12). ------------------------------
  // `items.state` said one thing for every trip: an item packed for the Escape
  // read as packed for the next trip too. State is per (trip, traveler), which
  // is exactly the grain packing_plans already has.
  const items = app.findCollectionByNameOrId("items")
  items.fields.removeByName("state")
  app.save(items)

  const packingPlans = app.findCollectionByNameOrId("packing_plans")
  packingPlans.fields.add(new JSONField({
    name: "item_states",
    required: false,
  }))
  app.save(packingPlans)

  // ---- 1.2 tail  rev + contested_fields on the synced set (6.9). --------
  // The synced set is discovered, never listed: every collection carrying a
  // `scope` relation. T5 collections carry none, `users` and `scopes` are the
  // spine. A list here would be a second answer to a question denorm already
  // answers at write time.
  const synced = []
  for (const name of collectionNames(app)) {
    const collection = app.findCollectionByNameOrId(name)
    if (collection.type !== "base") continue
    if (!hasField(collection, "scope")) continue
    if (hasField(collection, "rev")) continue
    collection.fields.add(new NumberField({ name: "rev", required: false }))
    collection.fields.add(new JSONField({
      name: "contested_fields",
      required: false,
    }))
    app.save(collection)
    synced.push(name)
  }
  if (!synced.length) {
    throw new Error("020: the synced set came out empty, which cannot be right")
  }

  // ---- 1.4 / 1.10  the two template moves. ------------------------------
  // applyTemplate reads TEMPLATE_OF and RULES. The five strings are never
  // written here, because a second copy of a template beside RULES is the
  // shape that let the live rules drift from RULES (C8).
  applyTemplate(app, "devices")
  applyTemplate(app, "conflicts")

  // ---- 1.3  the delete outcome of every relation (C6). ------------------
  // Last, so it reaches the relations this migration itself created. It throws
  // on a relation delete_outcomes.js does not name, so a future migration
  // cannot add one without deciding the outcome.
  outcomes.assertTable()
  for (const name of collectionNames(app)) {
    const collection = app.findCollectionByNameOrId(name)
    if (collection.type !== "base") continue
    const changed = outcomes.applyToCollection(collection)
    if (changed.length) app.save(collection)
  }

  // ---- 1.16  days.ship_time_offset_min (C13). ---------------------------
  // The column STAYS optional, and that is the fix, not a shortfall.
  // PocketBase's `required` on a number rejects the zero value, so a required
  // column would refuse offset 0 - a legal UTC day - while still storing an
  // absent offset as 0. Requiring it at the column therefore cannot tell the
  // two apart and forbids one of them. The one place absence IS visible is the
  // request body, before PocketBase folds a missing key into the column
  // default, so the guard is a REQUEST_BODY entry on `days` create
  // (catalog.js, decideDayBody). This assertion holds that reading in place.
  const daysCol = app.findCollectionByNameOrId("days")
  const offset = daysCol.fields.getByName("ship_time_offset_min")
  if (offset.required) {
    throw new Error(
      "020: days.ship_time_offset_min must stay optional - a required number " +
        "rejects 0, which is a legal offset (C13). The guard is REQUEST_BODY."
    )
  }

  function collectionNames(a) {
    const found = []
    for (const key of Object.keys(rules.TEMPLATE_OF)) {
      if (key === "scopes") continue
      let collection
      try {
        collection = a.findCollectionByNameOrId(key)
      } catch (err) {
        // TEMPLATE_OF is the AFTER-every-migration answer (step 1.4), so a
        // later migration may legitimately create a collection it names -
        // 022_intown.js adds taste_profiles and the intown set. This replay
        // runs mid-chain: skip what does not exist here yet. Totality is held
        // after all migrations by collection_rules.test.js and
        // rule_freeze.test.js, which compare TEMPLATE_OF to the fully
        // replayed schema and to the live server.
        continue
      }
      if (collection) found.push(key)
    }
    return found
  }

  function hasField(collection, name) {
    try {
      return !!collection.fields.getByName(name)
    } catch (err) {
      return false
    }
  }
}, (app) => {
  // Development-only. Production rollback is a pb_data restore (A.3).
  const drop = [
    "cabins", "decks", "ships", "claims",
    "backup_targets", "album_exclusions", "published_media", "invites",
  ]
  for (const name of drop) {
    try { app.delete(app.findCollectionByNameOrId(name)) } catch (e) {}
  }
})
