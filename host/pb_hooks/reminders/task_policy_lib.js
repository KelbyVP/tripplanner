/// <reference path="../../pb_data/types.d.ts" />
/**
 * Concern-key namespace lookups (TDD step 2b.5, gap S34).
 * No database, no network, no clock.
 *
 * Three policies used to be three string literals in three files:
 * `task_cutover_lib` decided a scope rule from the substring `":cash_order"`,
 * `reminders_util` decided a document write from the prefix `"watch:"`, and
 * `reminders_lib` decided a notice's `source` from `"entry:"`. Nothing named
 * the set of namespaces the product has, so a fourth one was a fourth literal
 * in a fourth file. A namespace is a pack row now, and every policy question
 * is answered from that row.
 */

var pack = require("../task_policy_pack.js")

/** The rows whose token matches, in pack order. */
function policiesFor(concernKey) {
  var key = concernKey == null ? "" : String(concernKey)
  var out = []
  if (!key) return out
  for (var i = 0; i < pack.policies.length; i++) {
    var row = pack.policies[i]
    var hit =
      row.match === "prefix"
        ? key.indexOf(row.token) === 0
        : key.indexOf(row.token) >= 0
    if (hit) out.push(row)
  }
  return out
}

/** True when any matching namespace declares the flag. */
function flag(concernKey, name) {
  var rows = policiesFor(concernKey)
  for (var i = 0; i < rows.length; i++) {
    if (rows[i][name] === true) return true
  }
  return false
}

/**
 * concern_key is unique and scope is immutable after create, so a namespace
 * marked scope_bound cannot be moved between scopes by an update.
 */
function isScopeBound(concernKey) {
  return flag(concernKey, "scope_bound")
}

/**
 * Only a namespace that declares it may stamp `documents.last_confirmed_on`.
 * Trip passport prompts reuse watch: keys deliberately, and so they stamp.
 */
function stampsDocumentOnConfirm(concernKey) {
  return flag(concernKey, "stamps_document_on_confirm")
}

/** The first matching namespace with an opinion, else the pack's default. */
function sourceFor(concernKey) {
  var rows = policiesFor(concernKey)
  for (var i = 0; i < rows.length; i++) {
    if (rows[i].source) return rows[i].source
  }
  return pack.default_source
}

/** The id of the first scope-bound namespace a key matches, or "". */
function scopeBoundIdOf(concernKey) {
  var rows = policiesFor(concernKey)
  for (var i = 0; i < rows.length; i++) {
    if (rows[i].scope_bound === true) return rows[i].id
  }
  return ""
}

module.exports = {
  policiesFor: policiesFor,
  isScopeBound: isScopeBound,
  stampsDocumentOnConfirm: stampsDocumentOnConfirm,
  sourceFor: sourceFor,
  scopeBoundIdOf: scopeBoundIdOf,
  PACK_VERSION: pack.pack_version,
}
