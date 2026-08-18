/// <reference path="../pb_data/types.d.ts" />
/**
 * Existing data dirs still have the PocketBase default (null the child).
 * A clean replay already writes the flag from rel().
 */

// collection, field, cascadeDelete
var NAMED = [
  ["devices", "user", false],
  ["segments", "trip", true],
  ["days", "trip", true],
  ["occasions", "day", true],
  ["activities", "occasion", true],
  ["activities", "place", false],
  ["travelers", "user", false],
  ["documents", "traveler", false],
  ["med_plans", "traveler", false],
  ["expenses", "trip", false],
  ["expenses", "day", false],
  ["expenses", "payer", false],
  ["cash_plans", "trip", true],
  ["items", "traveler", false],
  ["outfits", "occasion", true],
  ["outfits", "traveler", false],
  ["outfits", "items", false],
  ["quota_targets", "pack", true],
  ["memories", "day", false],
  ["memories", "device", false],
  ["memories", "source_memory", false],
  ["album_media", "album", true],
  ["album_media", "memory", true],
  ["share_proposals", "memory", false],
  ["share_proposals", "target_scope", false],
  ["conflicts", "participants", false],
  ["device_clocks", "device", false],
  ["device_clocks", "segment", false],
  ["facts", "source", false],
  ["sync_log", "device", false],
  ["push_tokens", "user", false],
  ["notice_log", "task", false],
  ["notice_log", "push_token", false],
  ["notice_log", "conflict", false],
  ["packing_plans", "trip", true],
  ["packing_plans", "traveler", true],
  ["captions", "trip", true],
  ["tasks", "traveler", false],
  ["tasks", "document", false],
  ["tasks", "trip", false],
  ["scopes", "trip", false],
  ["scopes", "members", false],
  ["scopes", "editors", false],
  ["scopes", "owners", false],
  ["users", "visible_peers", false],
]

function isAppCollection(col) {
  if (!col || !col.name) return false
  if (col.name.charAt(0) === "_") return false
  if (col.type === "view") return false
  return true
}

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
  return String(t || "").toLowerCase()
}

function getField(col, name) {
  try {
    return col.fields.getByName(name)
  } catch (err) {
    return null
  }
}

function setCascade(field, want) {
  if (!field) return false
  if (fieldTypeName(field) !== "relation") return false
  var current = !!field.cascadeDelete
  if (current === want) return false
  field.cascadeDelete = want
  return true
}

function applyNamed(app, rows, onlyClearEnabled) {
  var dirty = {}
  for (var i = 0; i < rows.length; i++) {
    var cname = rows[i][0]
    var fname = rows[i][1]
    var want = rows[i][2]
    if (onlyClearEnabled) {
      if (!want) continue
      want = false
    }
    var col
    try {
      col = app.findCollectionByNameOrId(cname)
    } catch (err) {
      continue
    }
    if (setCascade(getField(col, fname), want)) dirty[cname] = col
  }
  var names = Object.keys(dirty)
  for (var j = 0; j < names.length; j++) app.save(dirty[names[j]])
}

function applyBase(app) {
  var cols = app.findAllCollections()
  var n = cols.length
  for (var i = 0; i < n; i++) {
    var col = cols[i]
    if (!isAppCollection(col)) continue
    var dirty = false
    if (setCascade(getField(col, "scope"), false)) dirty = true
    if (setCascade(getField(col, "created_by"), false)) dirty = true
    if (dirty) app.save(col)
  }
}

migrate((app) => {
  applyNamed(app, NAMED, false)
  applyBase(app)
}, (app) => {
  applyNamed(app, NAMED, true)
})
