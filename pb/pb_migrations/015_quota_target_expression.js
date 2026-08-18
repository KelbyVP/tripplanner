/// <reference path="../pb_data/types.d.ts" />
/**
 * quota_targets.target cannot stay a number: a percent, a per-group
 * minimum, and a per-group maximum are different shapes.
 * PocketBase 0.39 cannot recast NumberField to JSONField in place.
 */

var TARGET_JSON_ID = "json015quotatarget"
var TARGET_NUMBER_ID = "number015quotatarget"

function fieldTypeName(field) {
  if (!field) return ""
  var t = ""
  if (typeof field.type === "function") {
    try {
      t = field.type()
    } catch (err) {
      t = ""
    }
  } else if (field.type != null) {
    t = field.type
  }
  t = String(t || "").toLowerCase()
  if (t) return t
  var name = ""
  try {
    name = String((field.constructor && field.constructor.name) || "")
  } catch (err2) {
    name = ""
  }
  name = name.toLowerCase()
  if (name.indexOf("json") >= 0) return "json"
  if (name.indexOf("number") >= 0) return "number"
  return ""
}

function getTargetField(col) {
  try {
    return col.fields.getByName("target")
  } catch (err) {
    return null
  }
}

function loadRows(app) {
  var rows
  try {
    rows = app.findAllRecords("quota_targets")
  } catch (err) {
    rows = null
  }
  if (!rows) {
    try {
      rows = app.findRecordsByFilter("quota_targets", "id != ''", "", 500, 0)
    } catch (err2) {
      throw new Error(
        "015_quota_target_expression: cannot read quota_targets rows"
      )
    }
  }
  return rows || []
}

function convertPairs(rows, toJson) {
  var lib = require(`${__hooks}/quota_target_lib.js`)
  var out = []
  for (var i = 0; i < rows.length; i++) {
    var rec = rows[i]
    var raw = rec.get("target")
    var expr
    try {
      expr = toJson ? lib.convertStoredTarget(raw) : lib.convertStoredTarget(raw).bound
    } catch (err) {
      throw new Error(
        "015_quota_target_expression: row " +
          rec.id +
          " target is not convertible: " +
          (err && err.message ? err.message : err)
      )
    }
    out.push({ id: rec.id, value: expr })
  }
  return out
}

function writePairs(app, pairs) {
  for (var i = 0; i < pairs.length; i++) {
    var rec
    try {
      rec = app.findRecordById("quota_targets", pairs[i].id)
    } catch (err) {
      throw new Error(
        "015_quota_target_expression: lost row " + pairs[i].id
      )
    }
    rec.set("target", pairs[i].value)
    app.save(rec)
  }
}

function replaceTarget(col, makeField) {
  var field = getTargetField(col)
  if (!field) {
    throw new Error("015_quota_target_expression: quota_targets.target is missing")
  }
  var required = field.required !== false
  try {
    col.fields.removeByName("target")
  } catch (err) {
    throw new Error(
      "015_quota_target_expression: cannot drop target field in place: " +
        (err && err.message ? err.message : err)
    )
  }
  col.fields.add(makeField(required))
}

migrate((app) => {
  var col
  try {
    col = app.findCollectionByNameOrId("quota_targets")
  } catch (err) {
    throw new Error("015_quota_target_expression: quota_targets is missing")
  }
  var field = getTargetField(col)
  if (!field) {
    throw new Error("015_quota_target_expression: quota_targets.target is missing")
  }
  var typeName = fieldTypeName(field)
  if (!typeName) {
    throw new Error(
      "015_quota_target_expression: cannot read quota_targets.target field type"
    )
  }
  var rows = loadRows(app)
  var pairs = convertPairs(rows, true)
  if (typeName !== "json") {
    if (typeName !== "number") {
      throw new Error(
        "015_quota_target_expression: quota_targets.target is " +
          typeName +
          ", not number or json"
      )
    }
    replaceTarget(col, function (required) {
      return new JSONField({
        id: TARGET_JSON_ID,
        name: "target",
        required: required,
      })
    })
    app.save(col)
    col = app.findCollectionByNameOrId("quota_targets")
    var after = getTargetField(col)
    if (fieldTypeName(after) !== "json") {
      throw new Error(
        "015_quota_target_expression: PocketBase did not change target to json"
      )
    }
  }
  writePairs(app, pairs)
}, (app) => {
  var col
  try {
    col = app.findCollectionByNameOrId("quota_targets")
  } catch (err) {
    return
  }
  var field = getTargetField(col)
  if (!field) return
  var typeName = fieldTypeName(field)
  if (typeName !== "json") return
  var rows = loadRows(app)
  var pairs = convertPairs(rows, false)
  replaceTarget(col, function (required) {
    return new NumberField({
      id: TARGET_NUMBER_ID,
      name: "target",
      required: required,
    })
  })
  app.save(col)
  writePairs(app, pairs)
})
