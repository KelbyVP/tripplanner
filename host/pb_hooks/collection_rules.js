/// <reference path="../pb_data/types.d.ts" />
/**
 * Shared collection RULES + define (T1–T5).
 * PocketBase 0.39 multi-relation rules use `.id ?=`.
 * Required from migrations inside the migrate callback:
 *   require(`${__hooks}/collection_rules.js`)
 */

var AUTH = '@request.auth.id != ""'
var SM = "scope.members.id ?= @request.auth.id"
var SE = "scope.editors.id ?= @request.auth.id"
var SO = "scope.owners.id ?= @request.auth.id"
var BY = "created_by = @request.auth.id"
var PARTICIPANT = "participants.id ?= @request.auth.id"
var OWN_USER = "user = @request.auth.id"
// The asset worker is an ordinary users row named in the server-only
// asset_workers collection, scoped to an assigned scope via correlated alias
// `aw_s`. It is not a scope member, editor, or owner.
var WORKER = "@collection.asset_workers:aw_s.user ?= @request.auth.id"
var WORKER_SCOPE = "@collection.asset_workers:aw_s.scope ?= scope"
var ASSET_ART = "@collection.artworks.scope ?= scope"
var ASSET_CAP = "@collection.captions.scope ?= scope"

var RULES = {
  T1: {
    listRule: AUTH + " && " + SM,
    viewRule: AUTH + " && " + SM,
    createRule: AUTH + " && " + SE,
    updateRule: AUTH + " && " + SE,
    deleteRule: AUTH + " && " + SE,
  },
  T2: {
    listRule: AUTH + " && " + SM,
    viewRule: AUTH + " && " + SM,
    createRule: AUTH + " && " + SM,
    updateRule: AUTH + " && " + SM + " && " + BY,
    deleteRule: AUTH + " && " + SM + " && " + BY,
  },
  T3: {
    listRule: AUTH + " && " + SM,
    viewRule: AUTH + " && " + SM,
    createRule: AUTH + " && " + SO,
    updateRule: AUTH + " && " + SO,
    deleteRule: AUTH + " && " + SO,
  },
  // T3O - owner-only read and write. Used for backup_targets (migration 025) so
  // non-owner scope members cannot read a partner's connected Google Drive
  // account_id, folder_id, token_ref, or key_ref.
  T3O: {
    listRule: AUTH + " && " + SO,
    viewRule: AUTH + " && " + SO,
    createRule: AUTH + " && " + SO,
    updateRule: AUTH + " && " + SO,
    deleteRule: AUTH + " && " + SO,
  },
  T4: {
    listRule: AUTH + " && " + BY,
    viewRule: AUTH + " && " + BY,
    createRule: AUTH + " && " + SM,
    updateRule: AUTH + " && " + BY,
    deleteRule: AUTH + " && " + BY,
  },
  T5: {
    listRule: null,
    viewRule: null,
    createRule: null,
    updateRule: null,
    deleteRule: null,
  },
  // T6 - conflict. The participants read it, and so do the scope owners.
  // The `scope.members` conjunct is load-bearing: without it a person the owner
  // removes from a scope keeps a `participants` entry on every past conflict of
  // that scope and goes on reading its history (I1). It stays on updateRule for
  // the same reason. createRule and deleteRule are null on purpose - the server
  // merge route creates a conflict, and a conflict is never deleted, because
  // product-spec 13.2 requires the record that preserves every version.
  T6: {
    listRule: AUTH + " && " + SM + " && (" + PARTICIPANT + " || " + SO + ")",
    viewRule: AUTH + " && " + SM + " && (" + PARTICIPANT + " || " + SO + ")",
    createRule: null,
    updateRule: AUTH + " && " + SM + " && (" + PARTICIPANT + " || " + SO + ")",
    deleteRule: null,
  },
  // T7 - own row, server create. A device belongs to its user, not to whoever
  // registered it (C12: T4 keyed `created_by`, so a device the owner enrolled
  // for another traveler was invisible to that traveler and could not be
  // revoked by them). createRule is null and is NOT an oversight: a new device
  // holds no token, so no rule form can admit its create. POST /api/tp/register
  // writes the row with server privilege (contract 7.5).
  T7: {
    listRule: AUTH + " && " + OWN_USER,
    viewRule: AUTH + " && " + OWN_USER,
    createRule: null,
    updateRule: AUTH + " && " + OWN_USER,
    deleteRule: AUTH + " && " + OWN_USER,
  },
  // T8 - artwork and caption rows. Members read. Editors create, update, and
  // delete, which is T1. A scoped asset worker may read and update rows only
  // in a scope assigned to it on the same asset_workers row (`aw_s`), and may
  // not create or delete.
  T8: {
    listRule:
      AUTH + " && (" + SM + " || " + WORKER + ") && (" + SM + " || " + WORKER_SCOPE + ")",
    viewRule:
      AUTH + " && (" + SM + " || " + WORKER + ") && (" + SM + " || " + WORKER_SCOPE + ")",
    createRule: AUTH + " && " + SE,
    updateRule:
      AUTH + " && (" + SE + " || " + WORKER + ") && (" + SE + " || " + WORKER_SCOPE + ")",
    deleteRule: AUTH + " && " + SE,
  },
  // T8R - the trip, day, and occasion a worker has to read in order to fill
  // a requested asset. Members still read every row (the SM alternative is
  // in every conjunct). The worker reads only an assigned scope (`aw_s`) that
  // already holds an artwork or a caption, and the write rules stay T1.
  T8R: {
    listRule:
      AUTH +
      " && (" + SM + " || " + WORKER + ")" +
      " && (" + SM + " || " + WORKER_SCOPE + ")" +
      " && (" + SM + " || " + ASSET_ART + " || " + ASSET_CAP + ")",
    viewRule:
      AUTH +
      " && (" + SM + " || " + WORKER + ")" +
      " && (" + SM + " || " + WORKER_SCOPE + ")" +
      " && (" + SM + " || " + ASSET_ART + " || " + ASSET_CAP + ")",
    createRule: AUTH + " && " + SE,
    updateRule: AUTH + " && " + SE,
    deleteRule: AUTH + " && " + SE,
  },
}

/**
 * Collection -> the template its rules must equal, AFTER every migration.
 *
 * The one home for that answer (TDD steps 1.4 and 1.13, gap C8). It cannot be
 * read off the `define()` calls: `devices` is created T4 in 002 and moved to T7
 * in 020, and a regex over the migrations reports the create. Three consumers
 * read this table - `applyTemplate()` below, the live rule freeze in
 * `host/tests/access/rule_freeze.test.js`, and the contract 5 inventory check -
 * so the contract, the schema and the running server cannot disagree without a
 * red gate.
 *
 * `scopes` is "special": contract 5.1 publishes its five rules, which no
 * template produces. `users` is the built-in auth collection, ruled by 001.
 */
var TEMPLATE_OF = {
  scopes: "special",
  devices: "T7",
  trips: "T8R",
  segments: "T1",
  days: "T8R",
  places: "T5",
  occasions: "T8R",
  activities: "T1",
  travelers: "T1",
  documents: "T2",
  med_plans: "T2",
  tasks: "T1",
  push_tokens: "T4",
  notice_log: "T4",
  expenses: "T2",
  cash_plans: "T1",
  items: "T1",
  outfits: "T1",
  packing_plans: "T1",
  attribute_packs: "T3",
  quota_targets: "T3",
  memories: "T4",
  albums: "T1",
  album_media: "T1",
  share_proposals: "T4",
  conflicts: "T6",
  artworks: "T8",
  captions: "T8",
  asset_workers: "T5",
  walks: "T1",
  checkins: "T2",
  trip_items: "T1",
  device_clocks: "T4",
  facts: "T5",
  sources: "T5",
  sync_log: "T4",
  invites: "T5",
  published_media: "T1",
  album_exclusions: "T3",
  backup_targets: "T3O",
  claims: "T5",
  ships: "T5",
  decks: "T5",
  cabins: "T5",
  taste_profiles: "T4",
  intown_interests: "T2",
  intown_windows: "T1",
  intown_options: "T1",
  intown_votes: "T2",
  intown_itineraries: "T1",
}

function hasAssetWorkerScope(app) {
  try {
    var col = app.findCollectionByNameOrId("asset_workers")
    if (!col || !col.fields || typeof col.fields.getByName !== "function") return false
    return !!col.fields.getByName("scope")
  } catch (err) {
    return false
  }
}

/**
 * Put a collection's five rules on the template TEMPLATE_OF names for it.
 *
 * A template MOVE is this call and nothing else. Writing the five strings into
 * the migration would put a second copy of the template beside `RULES`, which
 * is the shape that let the live rules drift from `RULES` in the first place.
 */
function applyTemplate(app, name) {
  var template = TEMPLATE_OF[name]
  if (!template || template === "special") {
    throw new Error(
      "applyTemplate: " +
        name +
        " has no rule template in TEMPLATE_OF (a 'special' collection publishes " +
        "its rules in access-control-contract.md 5.1 and is not moved by this call)"
    )
  }
  var rules = RULES[template]
  if (!rules) throw new Error("applyTemplate: unknown template " + template)
  if ((template === "T8" || template === "T8R") && !hasAssetWorkerScope(app)) {
    // Migration 024 creates asset_workers before migration 026 adds its `scope`
    // column; PocketBase validates rules on save, so 024 uses the pre-026 worker
    // atom until 026 adds `scope` and re-applies T8/T8R.
    var legacyWorker = "@collection.asset_workers.user ?= @request.auth.id"
    rules =
      template === "T8"
        ? {
            listRule: AUTH + " && (" + SM + " || " + legacyWorker + ")",
            viewRule: AUTH + " && (" + SM + " || " + legacyWorker + ")",
            createRule: rules.createRule,
            updateRule: AUTH + " && (" + SE + " || " + legacyWorker + ")",
            deleteRule: rules.deleteRule,
          }
        : {
            listRule:
              AUTH +
              " && (" + SM + " || " + legacyWorker + ")" +
              " && (" + SM + " || " + ASSET_ART + " || " + ASSET_CAP + ")",
            viewRule:
              AUTH +
              " && (" + SM + " || " + legacyWorker + ")" +
              " && (" + SM + " || " + ASSET_ART + " || " + ASSET_CAP + ")",
            createRule: rules.createRule,
            updateRule: rules.updateRule,
            deleteRule: rules.deleteRule,
          }
  }
  var collection = app.findCollectionByNameOrId(name)
  collection.listRule = rules.listRule
  collection.viewRule = rules.viewRule
  collection.createRule = rules.createRule
  collection.updateRule = rules.updateRule
  collection.deleteRule = rules.deleteRule
  app.save(collection)
  return template
}

/**
 * The autodate pair every collection carries.
 *
 * PocketBase does NOT give a base collection created/updated; they are autodate
 * fields a collection must declare. `define()` never declared them, and the only
 * autodate in the tree came from an Admin-UI migration that patched one
 * collection by its generated id. So the pipeline comparators sorted on fields
 * 31 of 33 collections did not have, every comparison tied, and a stale
 * published caption kept its subject_key|role slot for ever.
 *
 * One function, called by `define()` and by `001_access_spine.js` (which builds
 * `scopes` by hand) and by `012_autodate.js` (which back-fills a data dir built
 * before either did). A new collection cannot miss the pair, because it does not
 * get to choose.
 */
/**
 * The one declaration of the autodate pair. `pipeline/contract.js` reads the
 * NAMES from here rather than repeating them, so a descriptor that fails to
 * promise them is a boot failure against this list and not against a second
 * copy of it. Never write these two names anywhere else.
 */
var TIMESTAMPS = [
  {
    type: "autodate",
    name: "created",
    onCreate: true,
    onUpdate: false,
  },
  {
    type: "autodate",
    name: "updated",
    onCreate: true,
    onUpdate: true,
  },
]

/** Fresh field objects, so a caller that mutates one cannot edit the list. */
function timestampFields() {
  var out = []
  for (var i = 0; i < TIMESTAMPS.length; i++) {
    var f = TIMESTAMPS[i]
    out.push({
      type: f.type,
      name: f.name,
      onCreate: f.onCreate,
      onUpdate: f.onUpdate,
    })
  }
  return out
}

/**
 * A field's type, whether the object exposes it as a value or as a method.
 *
 * On the live server `type` is `Field.Type()`, a bound method, so
 * `String(field.type)` is the source of a native function and never "relation".
 * The replayed and unit-test stand-ins hold a plain string. One reader for
 * both, because the alternative is a comparison that silently never matches.
 */
function fieldType(field) {
  if (!field) return ""
  var value = field.type
  if (typeof value === "function") {
    try {
      value = value.call(field)
    } catch (err) {
      return ""
    }
  }
  return String(value == null ? "" : value)
}

/**
 * Change the flags on a relation a previous migration created, in place.
 *
 * The only way to edit a field in PocketBase 0.39 is to put a field object
 * carrying the SAME `id` back into the list: that is an update of one column.
 * Dropping the field and adding a fresh one drops the column with it, which on
 * `notice_log` would be 154 delivery records.
 *
 * Two shapes this deliberately does NOT use, both learned from a red gate:
 * `collection.fields.get(i)` does not exist on the live `FieldsList` (only
 * `add`, `addAt`, `getByName`, `removeByName`, `removeById` do), so nothing
 * here enumerates or indexes the list; and the spec is written out field by
 * field rather than copied with `for...in`, because the live field is a wrapped
 * Go struct and its enumerable keys are not this code's business. The field
 * lands at the end of the list rather than at its old position, which is a
 * display order in the Admin UI and nothing else - the `id` is what ties the
 * object to its column.
 *
 * Relations only, because that is what step 1.3 patches and a general version
 * would have to guess at every other field type's required keys.
 *
 * @param {*} collection live collection
 * @param {string} name relation field name
 * @param {{required?: boolean, cascadeDelete?: boolean, maxSelect?: number}} patch
 */
function patchRelation(collection, name, patch) {
  var existing = collection.fields.getByName(name)
  if (fieldType(existing) !== "relation") {
    throw new Error(
      "patchRelation: " + collection.name + "." + name + " is a " + fieldType(existing)
    )
  }
  var p = patch || {}
  var spec = {
    id: existing.id,
    name: name,
    type: "relation",
    collectionId: existing.collectionId,
    maxSelect: p.maxSelect != null ? p.maxSelect : existing.maxSelect,
    required: p.required != null ? !!p.required : !!existing.required,
    cascadeDelete:
      p.cascadeDelete != null ? !!p.cascadeDelete : !!existing.cascadeDelete,
  }
  if (typeof RelationField !== "function") {
    throw new Error("patchRelation: RelationField is not defined in this realm")
  }
  collection.fields.removeByName(name)
  collection.fields.add(new RelationField(spec))
}

function rel(name, collectionId, opts) {
  opts = opts || {}
  return {
    type: "relation",
    name: name,
    collectionId: collectionId,
    maxSelect: opts.maxSelect != null ? opts.maxSelect : 1,
    required: !!opts.required,
  }
}

/**
 * @param {*} app PocketBase app
 * @param {*} users users collection
 * @param {*} scopes scopes collection
 * @param {string} name
 * @param {string} template T1–T5
 * @param {object[]} extraFields
 * @param {{ scoped?: boolean, indexes?: string[] }} opts
 */
function define(app, users, scopes, name, template, extraFields, opts) {
  opts = opts || {}
  var rules = RULES[template]
  if (!rules) throw new Error("unknown template " + template + " for " + name)
  var scoped = opts.scoped != null ? !!opts.scoped : template !== "T5"
  var baseFields = scoped
    ? [
        rel("scope", scopes.id, { required: true }),
        rel("created_by", users.id, { required: true }),
      ]
    : []
  var allFields = baseFields.concat(extraFields || []).concat(timestampFields())

  var existing = null
  try {
    existing = app.findCollectionByNameOrId(name)
  } catch (err) {
    existing = null
  }
  if (existing) {
    var migration = opts.migration || "this migration"
    throw new Error(
      "collection '" +
        name +
        "' already exists, so this data dir was built by an earlier revision " +
        "of these migrations. Delete pb_data and re-run, or migrate down " +
        "before applying " +
        migration +
        ". This migration will not adopt a collection it " +
        "did not create, because its down step would then delete it."
    )
  }

  var spec = {
    type: "base",
    name: name,
    listRule: rules.listRule,
    viewRule: rules.viewRule,
    createRule: rules.createRule,
    updateRule: rules.updateRule,
    deleteRule: rules.deleteRule,
    fields: allFields,
  }
  if (opts.indexes) spec.indexes = opts.indexes

  var collection = new Collection(spec)
  app.save(collection)
  return collection.id
}

/**
 * users and scopes are not a template. 001 writes these strings; the probe
 * reads them here so a second parser of that migration is not the source.
 */
var SPINE_RULES = {
  users: {
    listRule:
      '@request.auth.id != "" && (id = @request.auth.id || @request.auth.visible_peers.id ?= id)',
    viewRule:
      '@request.auth.id != "" && (id = @request.auth.id || @request.auth.visible_peers.id ?= id)',
    createRule: null,
    updateRule:
      '@request.auth.id != "" && id = @request.auth.id && @request.body.visible_peers:isset = false && @request.body.email:isset = false && @request.body.verified:isset = false',
    deleteRule: null,
  },
  scopes: {
    listRule: '@request.auth.id != "" && members.id ?= @request.auth.id',
    viewRule: '@request.auth.id != "" && members.id ?= @request.auth.id',
    createRule: '@request.auth.id != ""',
    updateRule: '@request.auth.id != "" && owners.id ?= @request.auth.id',
    deleteRule: '@request.auth.id != "" && owners.id ?= @request.auth.id',
  },
}

module.exports = {
  AUTH: AUTH,
  SM: SM,
  SE: SE,
  SO: SO,
  BY: BY,
  PARTICIPANT: PARTICIPANT,
  OWN_USER: OWN_USER,
  WORKER: WORKER,
  WORKER_SCOPE: WORKER_SCOPE,
  ASSET_ART: ASSET_ART,
  ASSET_CAP: ASSET_CAP,
  TEMPLATE_OF: TEMPLATE_OF,
  SPINE_RULES: SPINE_RULES,
  applyTemplate: applyTemplate,
  RULES: RULES,
  TIMESTAMPS: TIMESTAMPS,
  rel: rel,
  define: define,
  timestampFields: timestampFields,
  patchRelation: patchRelation,
  fieldType: fieldType,
}
