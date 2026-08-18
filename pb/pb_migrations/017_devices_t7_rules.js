/// <reference path="../pb_data/types.d.ts" />
/**
 * Existing data dirs still have T4 on devices (created_by).
 * A clean replay already writes T7 from define().
 * Live unset is null; treat "" as the same closed rule.
 */

var KEYS = ["listRule", "viewRule", "createRule", "updateRule", "deleteRule"]

function sameRule(live, expected) {
  var a = live == null || live === "" ? null : live
  var b = expected == null || expected === "" ? null : expected
  return a === b
}

function applyRules(app, name, rules) {
  var col
  try {
    col = app.findCollectionByNameOrId(name)
  } catch (err) {
    return
  }
  if (!col || !rules) return
  var dirty = false
  for (var i = 0; i < KEYS.length; i++) {
    var k = KEYS[i]
    if (!sameRule(col[k], rules[k])) {
      col[k] = rules[k]
      dirty = true
    }
  }
  if (dirty) app.save(col)
}

migrate((app) => {
  var rules = require(`${__hooks}/collection_rules.js`)
  applyRules(app, "devices", rules.RULES.T7)
}, (app) => {
  // Dev-only restore. Production rollback is a pb_data copy.
  var rules = require(`${__hooks}/collection_rules.js`)
  applyRules(app, "devices", rules.RULES.T4)
})
