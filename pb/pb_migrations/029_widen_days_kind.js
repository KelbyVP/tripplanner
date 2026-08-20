/// <reference path="../pb_data/types.d.ts" />
/**
 * Widen days.kind to the nine day_kinds pack keys. Idempotent add-if-missing.
 * Down is a no-op on values so a one-step down does not undo 002.
 */

var REQUIRED_KINDS = [
  "port",
  "sea",
  "drive",
  "rest",
  "flight",
  "rail",
  "hotel",
  "embark",
  "disembark",
]

function getNamedField(col, name) {
  try {
    return col.fields.getByName(name)
  } catch (err) {
    return null
  }
}

migrate((app) => {
  var days = app.findCollectionByNameOrId("days")
  var field = getNamedField(days, "kind")
  if (!field) {
    throw new Error("029_widen_days_kind: days.kind not found")
  }
  var values = field.values || []
  var have = {}
  for (var i = 0; i < values.length; i++) have[String(values[i])] = true
  var changed = false
  for (var j = 0; j < REQUIRED_KINDS.length; j++) {
    var k = REQUIRED_KINDS[j]
    if (!have[k]) {
      values.push(k)
      changed = true
    }
  }
  if (changed) {
    field.values = values
    app.save(days)
  }
}, (app) => {
})
