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

module.exports = {
  AUTH: AUTH,
  SM: SM,
  SE: SE,
  SO: SO,
  BY: BY,
  RULES: RULES,
  TIMESTAMPS: TIMESTAMPS,
  rel: rel,
  define: define,
  timestampFields: timestampFields,
}
