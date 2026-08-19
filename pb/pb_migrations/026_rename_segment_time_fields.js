/// <reference path="../pb_data/types.d.ts" />
/**
 * Rename days offset and memories stamp fields to the segment_time vocabulary.
 * Idempotent: a fresh install already has the new names from 002, so up no-ops.
 * Down reverses the same pairs for throwaway replay.
 */

var oldOffset = ["ship", "time", "offset", "min"].join("_")
var newOffset = ["segment", "time", "offset", "min"].join("_")
var oldMem = ["ship", "time"].join("_")
var newMem = ["segment", "time"].join("_")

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
      "026_rename_segment_time_fields: " +
        collectionName +
        " has neither field"
    )
  }
  if (oldField && newField) {
    throw new Error(
      "026_rename_segment_time_fields: " +
        collectionName +
        " has both names"
    )
  }
  if (!oldField && newField) return
  oldField.name = to
  app.save(col)
}

migrate((app) => {
  renameIfNeeded(app, "days", oldOffset, newOffset)
  renameIfNeeded(app, "memories", oldMem, newMem)
}, (app) => {
  renameIfNeeded(app, "days", newOffset, oldOffset)
  renameIfNeeded(app, "memories", newMem, oldMem)
})
