/// <reference path="../pb_data/types.d.ts" />
/**
 * Add missing created/updated on every app collection, and rev plus
 * contested_fields on collections that already have a scope relation.
 * Skip a name that is already present so a clean replay does not double-add.
 * Field ids are unique to this file so down does not drop system autodate
 * or fields that define() already wrote.
 */

var CREATED_ID = "autodate013created"
var UPDATED_ID = "autodate013updated"
var REV_ID = "number013rev"
var CONTESTED_ID = "json013contested"

function hasField(col, name) {
  try {
    var f = col.fields.getByName(name)
    return !!f
  } catch (err) {
    return false
  }
}

function isAppCollection(col) {
  if (!col || !col.name) return false
  if (col.name.charAt(0) === "_") return false
  if (col.type === "view") return false
  return true
}

function addMissing(col) {
  var dirty = false
  if (!hasField(col, "created")) {
    col.fields.add(new AutodateField({
      id: CREATED_ID,
      name: "created",
      onCreate: true,
      onUpdate: false,
    }))
    dirty = true
  }
  if (!hasField(col, "updated")) {
    col.fields.add(new AutodateField({
      id: UPDATED_ID,
      name: "updated",
      onCreate: true,
      onUpdate: true,
    }))
    dirty = true
  }
  if (col.name !== "users" && hasField(col, "scope")) {
    if (!hasField(col, "rev")) {
      col.fields.add(new NumberField({
        id: REV_ID,
        name: "rev",
      }))
      dirty = true
    }
    if (!hasField(col, "contested_fields")) {
      col.fields.add(new JSONField({
        id: CONTESTED_ID,
        name: "contested_fields",
      }))
      dirty = true
    }
  }
  return dirty
}

function removeAdded(col) {
  col.fields.removeById(CREATED_ID)
  col.fields.removeById(UPDATED_ID)
  col.fields.removeById(REV_ID)
  col.fields.removeById(CONTESTED_ID)
}

migrate((app) => {
  var cols = app.findAllCollections()
  var n = cols.length
  for (var i = 0; i < n; i++) {
    var col = cols[i]
    if (!isAppCollection(col)) continue
    if (addMissing(col)) app.save(col)
  }
}, (app) => {
  var cols = app.findAllCollections()
  var n = cols.length
  for (var i = 0; i < n; i++) {
    var col = cols[i]
    if (!isAppCollection(col)) continue
    if (col.name === "users") continue
    removeAdded(col)
    app.save(col)
  }
})
