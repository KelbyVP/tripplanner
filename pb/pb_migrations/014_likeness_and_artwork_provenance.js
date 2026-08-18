/// <reference path="../pb_data/types.d.ts" />
/**
 * Add likeness_consent on travelers and source_media plus input_sha256
 * on artworks. Skip a name that is already present so a clean replay
 * does not double-add. Field ids are unique to this file so down does
 * not drop fields that define() already wrote.
 */

var LIKENESS_ID = "json014likeness"
var SOURCE_MEDIA_ID = "json014sourcemedia"
var INPUT_SHA_ID = "text014inputsha"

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
  var travelers = app.findCollectionByNameOrId("travelers")
  var travDirty = addIfMissing(
    travelers,
    "likeness_consent",
    new JSONField({
      id: LIKENESS_ID,
      name: "likeness_consent",
    })
  )
  if (travDirty) app.save(travelers)

  var artworks = app.findCollectionByNameOrId("artworks")
  var artDirty = false
  if (addIfMissing(
    artworks,
    "source_media",
    new JSONField({
      id: SOURCE_MEDIA_ID,
      name: "source_media",
    })
  )) {
    artDirty = true
  }
  if (addIfMissing(
    artworks,
    "input_sha256",
    new TextField({
      id: INPUT_SHA_ID,
      name: "input_sha256",
      max: 64,
    })
  )) {
    artDirty = true
  }
  if (artDirty) app.save(artworks)
}, (app) => {
  var travelers = app.findCollectionByNameOrId("travelers")
  try {
    travelers.fields.removeById(LIKENESS_ID)
  } catch (err) {
    /* field may belong to define() */
  }
  app.save(travelers)

  var artworks = app.findCollectionByNameOrId("artworks")
  try {
    artworks.fields.removeById(SOURCE_MEDIA_ID)
  } catch (err) {
    /* field may belong to define() */
  }
  try {
    artworks.fields.removeById(INPUT_SHA_ID)
  } catch (err) {
    /* field may belong to define() */
  }
  app.save(artworks)
})
