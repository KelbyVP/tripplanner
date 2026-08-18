/// <reference path="../pb_data/types.d.ts" />
/**
 * Shared collection RULES + define (T1–T7).
 * PocketBase 0.39 multi-relation rules use `.id ?=`.
 * Required from migrations inside the migrate callback:
 *   require(`${__hooks}/collection_rules.js`)
 */

var AUTH = '@request.auth.id != ""'
var SM = "scope.members.id ?= @request.auth.id"
var SE = "scope.editors.id ?= @request.auth.id"
var SO = "scope.owners.id ?= @request.auth.id"
var BY = "created_by = @request.auth.id"
var SP = "participants.id ?= @request.auth.id"
var T6_ACCESS = AUTH + " && " + SM + " && ( " + SP + " || " + SO + " )"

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
  T6: {
    listRule: T6_ACCESS,
    viewRule: T6_ACCESS,
    createRule: null,
    updateRule: T6_ACCESS,
    deleteRule: null,
  },
  T7: {
    listRule: AUTH + " && user = @request.auth.id",
    viewRule: AUTH + " && user = @request.auth.id",
    updateRule: AUTH + " && user = @request.auth.id",
    deleteRule: AUTH + " && user = @request.auth.id",
    createRule: null,
  },
}

function rel(name, collectionId, opts) {
  opts = opts || {}
  var onDelete = opts.onDelete
  // A missing outcome used to null the child. A required child then blocks later writes.
  if (
    onDelete !== "cascade" &&
    onDelete !== "block" &&
    onDelete !== "null-and-tolerate"
  ) {
    throw new Error(
      "rel(" + name + ") requires onDelete: cascade | block | null-and-tolerate"
    )
  }
  return {
    type: "relation",
    name: name,
    collectionId: collectionId,
    maxSelect: opts.maxSelect != null ? opts.maxSelect : 1,
    required: !!opts.required,
    cascadeDelete: onDelete === "cascade",
  }
}

/**
 * @param {*} app PocketBase app
 * @param {*} users users collection
 * @param {*} scopes scopes collection
 * @param {string} name
 * @param {string} template T1–T7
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
        rel("scope", scopes.id, { required: true, onDelete: "block" }),
        rel("created_by", users.id, { required: true, onDelete: "block" }),
      ]
    : []
  var allFields = baseFields.concat(extraFields || []).concat([
    { type: "autodate", name: "created", onCreate: true, onUpdate: false },
    { type: "autodate", name: "updated", onCreate: true, onUpdate: true },
  ])
  if (scoped) {
    allFields = allFields.concat([
      { type: "number", name: "rev" },
      { type: "json", name: "contested_fields" },
    ])
  }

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
  SP: SP,
  RULES: RULES,
  rel: rel,
  define: define,
}
