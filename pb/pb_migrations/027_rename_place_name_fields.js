/// <reference path="../pb_data/types.d.ts" />
/**
 * Rename days place label field. Idempotent: a fresh install already has the
 * new name from 002, so up no-ops. Down reverses the pair for throwaway replay.
 */

var oldName = ["port", "name"].join("_")
var newName = ["place", "name"].join("_")

function getNamedField(col, name) {
  try {
    return col.fields.getByName(name)
  } catch (err) {
    return null
  }
}

function renameIfNeeded(app, collectionName, from, to) {
  var col = app.findCollectionByNameOrId(collectionName)
  var oldField = getNamedField(col, from)
  var newField = getNamedField(col, to)
  if (!oldField && !newField) {
    throw new Error(
      "027_rename_place_name_fields: " +
        collectionName +
        " has neither field"
    )
  }
  if (oldField && newField) {
    throw new Error(
      "027_rename_place_name_fields: " +
        collectionName +
        " has both names"
    )
  }
  if (!oldField && newField) return
  oldField.name = to
  app.save(col)
}

migrate((app) => {
  renameIfNeeded(app, "days", oldName, newName)
}, (app) => {
  renameIfNeeded(app, "days", newName, oldName)
})
