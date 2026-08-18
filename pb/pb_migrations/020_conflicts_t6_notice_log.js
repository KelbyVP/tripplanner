/// <reference path="../pb_data/types.d.ts" />
/**
 * Existing data dirs still have T1 on conflicts and a required
 * notice_log.task. A clean replay already writes T6 and the optional
 * fields from define().
 */

var KEYS = ["listRule", "viewRule", "createRule", "updateRule", "deleteRule"]
var CONFLICT_ID = "rel020conflict"
var SUBJECT_REF_ID = "text020subjectref"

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

function hasField(col, name) {
  try {
    var f = col.fields.getByName(name)
    return !!f
  } catch (err) {
    return false
  }
}

function applyNoticeLog(app) {
  var col
  try {
    col = app.findCollectionByNameOrId("notice_log")
  } catch (err) {
    return
  }
  if (!col) return
  var dirty = false
  var task = null
  try {
    task = col.fields.getByName("task")
  } catch (err) {
    task = null
  }
  if (task && task.required) {
    task.required = false
    dirty = true
  }
  if (!hasField(col, "conflict")) {
    var conflicts = app.findCollectionByNameOrId("conflicts")
    col.fields.add(new RelationField({
      id: CONFLICT_ID,
      name: "conflict",
      collectionId: conflicts.id,
      maxSelect: 1,
      required: false,
      cascadeDelete: false,
    }))
    dirty = true
  }
  if (!hasField(col, "subject_ref")) {
    col.fields.add(new TextField({
      id: SUBJECT_REF_ID,
      name: "subject_ref",
      required: false,
      max: 200,
    }))
    dirty = true
  }
  if (dirty) app.save(col)
}

migrate((app) => {
  var rules = require(`${__hooks}/collection_rules.js`)
  applyRules(app, "conflicts", rules.RULES.T6)
  applyNoticeLog(app)
}, (app) => {
  // Dev-only restore. Production rollback is a pb_data copy.
  var rules = require(`${__hooks}/collection_rules.js`)
  applyRules(app, "conflicts", rules.RULES.T1)
  var col
  try {
    col = app.findCollectionByNameOrId("notice_log")
  } catch (err) {
    return
  }
  if (!col) return
  try {
    col.fields.removeById(CONFLICT_ID)
  } catch (err) {
    /* field may belong to define() */
  }
  try {
    col.fields.removeById(SUBJECT_REF_ID)
  } catch (err) {
    /* field may belong to define() */
  }
  app.save(col)
})
