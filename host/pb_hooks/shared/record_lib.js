/**
 * The one reader of a live record field. A json column comes back as the
 * bytes of its text; recordValue normalizes those and nothing else does.
 */

function normalizeJson(value) {
  if (value == null || value === "") return null
  if (typeof value === "string") {
    var text = value.trim()
    if (!text || text === "null") return null
    try {
      return JSON.parse(text)
    } catch (err) {
      return value
    }
  }
  if (Array.isArray(value)) {
    if (!value.length) return null
    var chars = ""
    for (var i = 0; i < value.length; i++) {
      if (typeof value[i] !== "number") return value
      chars += String.fromCharCode(value[i])
    }
    try {
      return JSON.parse(chars)
    } catch (err) {
      return value
    }
  }
  return value
}

function isJsonField(record, field) {
  try {
    var rules = require("../collection_rules.js")
    var collection = record.collection()
    return rules.fieldType(collection.fields.getByName(field)) === "json"
  } catch (err) {
    return false
  }
}

function recordValue(record, field) {
  if (!record || typeof record.get !== "function") return undefined
  var value = record.get(field)
  return isJsonField(record, field) ? normalizeJson(value) : value
}

function collectionFieldNames(col) {
  if (!col) return []
  if (Array.isArray(col.fieldNames)) return col.fieldNames.slice()
  var names = []
  var fields = col.fields
  var n = fields && fields.length
  if (!n) return names
  for (var i = 0; i < n; i++) {
    var name = fields[i] && fields[i].name
    if (name) names.push(name)
  }
  return names
}

module.exports = {
  normalizeJson: normalizeJson,
  isJsonField: isJsonField,
  recordValue: recordValue,
  collectionFieldNames: collectionFieldNames,
}
