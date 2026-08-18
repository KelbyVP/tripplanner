/// <reference path="../pb_data/types.d.ts" />
/**
 * Add license fields on sources. Skip a name that is already present so a
 * clean replay does not double-add. Field ids are unique to this file so
 * down does not drop fields that define() already wrote.
 *
 * BoolField.required means always true, so both bools stay optional. A
 * missing bool key is refused on create by the write check, not by schema.
 */

var LICENSE_ID = "text023license"
var TERMS_ID = "url023terms"
var MAY_STORE_ID = "bool023maystore"
var MAY_REDIST_ID = "bool023mayredist"
var ATTRIB_ID = "text023attrib"
var FETCHED_ID = "date023fetched"

function hasField(col, name) {
  try {
    var f = col.fields.getByName(name)
    return !!f
  } catch (err) {
    return false
  }
}

function addIfMissing(col, name, field) {
  if (hasField(col, name)) return false
  col.fields.add(field)
  return true
}

migrate((app) => {
  var sources = app.findCollectionByNameOrId("sources")
  var dirty = false
  if (addIfMissing(
    sources,
    "license",
    new TextField({ id: LICENSE_ID, name: "license", required: true, max: 80 })
  )) {
    dirty = true
  }
  if (addIfMissing(
    sources,
    "terms_url",
    new URLField({ id: TERMS_ID, name: "terms_url", required: true })
  )) {
    dirty = true
  }
  if (addIfMissing(
    sources,
    "may_store_raw",
    new BoolField({ id: MAY_STORE_ID, name: "may_store_raw", required: false })
  )) {
    dirty = true
  }
  if (addIfMissing(
    sources,
    "may_redistribute",
    new BoolField({ id: MAY_REDIST_ID, name: "may_redistribute", required: false })
  )) {
    dirty = true
  }
  if (addIfMissing(
    sources,
    "attribution",
    new TextField({ id: ATTRIB_ID, name: "attribution", required: false, max: 500 })
  )) {
    dirty = true
  }
  if (addIfMissing(
    sources,
    "fetched_on",
    new DateField({ id: FETCHED_ID, name: "fetched_on", required: true })
  )) {
    dirty = true
  }
  if (dirty) app.save(sources)
}, (app) => {
  var sources = app.findCollectionByNameOrId("sources")
  var ids = [LICENSE_ID, TERMS_ID, MAY_STORE_ID, MAY_REDIST_ID, ATTRIB_ID, FETCHED_ID]
  for (var i = 0; i < ids.length; i++) {
    try {
      sources.fields.removeById(ids[i])
    } catch (err) {
      /* field may belong to define() */
    }
  }
  app.save(sources)
})
