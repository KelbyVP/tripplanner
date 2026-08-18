/// <reference path="../pb_data/types.d.ts" />
/**
 * Subtract album_exclusions from album_media. Later render calls this.
 * GET /api/tp/albums/{id}/media applies it so a client filter cannot leak.
 */

function asId(val) {
  if (val == null || val === "") return ""
  if (typeof val === "string") return val
  if (val.id) return String(val.id)
  return ""
}

function fieldOf(row, name) {
  if (!row) return ""
  if (typeof row.get === "function") {
    try {
      return asId(row.get(name))
    } catch (err) {
      return ""
    }
  }
  return asId(row[name])
}

function isExcluded(albumId, memoryId, exclusionRows) {
  var album = asId(albumId)
  var memory = asId(memoryId)
  if (!album || !memory) return false
  var list = Array.isArray(exclusionRows) ? exclusionRows : []
  for (var i = 0; i < list.length; i++) {
    if (fieldOf(list[i], "album") === album && fieldOf(list[i], "memory") === memory) {
      return true
    }
  }
  return false
}

function filterAlbumMedia(mediaRows, exclusionRows) {
  if (!Array.isArray(mediaRows)) return []
  var out = []
  for (var i = 0; i < mediaRows.length; i++) {
    var row = mediaRows[i]
    if (isExcluded(fieldOf(row, "album"), fieldOf(row, "memory"), exclusionRows)) {
      continue
    }
    out.push(row)
  }
  return out
}

function asIdList(val) {
  if (!val) return []
  if (!Array.isArray(val)) {
    var one = asId(val)
    return one ? [one] : []
  }
  var out = []
  for (var i = 0; i < val.length; i++) {
    var id = asId(val[i])
    if (id) out.push(id)
  }
  return out
}

function loadExclusions(app) {
  if (!app || typeof app.findAllRecords !== "function") {
    throw new Error("album_exclusions: findAllRecords unavailable")
  }
  return app.findAllRecords("album_exclusions") || []
}

function requestAlbumId(e) {
  if (e && typeof e.pathParam === "function") {
    var fromPath = e.pathParam("id")
    if (fromPath) return String(fromPath)
  }
  if (e && e.request && typeof e.request.pathValue === "function") {
    var fromValue = e.request.pathValue("id")
    if (fromValue) return String(fromValue)
  }
  return ""
}

function recordPublicId(row) {
  if (!row) return ""
  if (row.id) return String(row.id)
  if (typeof row.get === "function") {
    try {
      return asId(row.get("id")) || asId(row.id)
    } catch (err) {
      return ""
    }
  }
  return ""
}

function loadAlbumMedia(app, albumId) {
  if (app && typeof app.findRecordsByFilter === "function") {
    return (
      app.findRecordsByFilter(
        "album_media",
        "album = {:album}",
        "",
        200,
        0,
        { album: albumId }
      ) || []
    )
  }
  if (app && typeof app.findAllRecords === "function") {
    var all = app.findAllRecords("album_media") || []
    var matched = []
    for (var i = 0; i < all.length; i++) {
      if (fieldOf(all[i], "album") === albumId) matched.push(all[i])
    }
    return matched
  }
  throw new Error("album_exclusions: findRecordsByFilter unavailable")
}

function handleAlbumMediaList(e) {
  if (!e || !e.auth || !e.auth.id) {
    throw new UnauthorizedError("authentication required")
  }
  var albumId = requestAlbumId(e)
  if (!albumId) throw new BadRequestError("album id is required")
  var app = e.app
  if (!app || typeof app.findRecordById !== "function") {
    throw new Error("album_exclusions: findRecordById unavailable")
  }
  var album
  try {
    album = app.findRecordById("albums", albumId)
  } catch (err) {
    throw new NotFoundError("not found")
  }
  var scopeId = fieldOf(album, "scope")
  var scope
  try {
    scope = app.findRecordById("scopes", scopeId)
  } catch (err2) {
    throw new NotFoundError("not found")
  }
  var members = asIdList(
    typeof scope.get === "function" ? scope.get("members") : scope.members
  )
  if (members.indexOf(String(e.auth.id)) < 0) {
    throw new NotFoundError("not found")
  }
  var media = loadAlbumMedia(app, albumId)
  var filtered = filterAlbumMedia(media, loadExclusions(app))
  var items = []
  for (var i = 0; i < filtered.length; i++) {
    var row = filtered[i]
    items.push({
      id: recordPublicId(row),
      album: fieldOf(row, "album"),
      memory: fieldOf(row, "memory"),
    })
  }
  return e.json(200, { items: items })
}

module.exports = {
  asId: asId,
  fieldOf: fieldOf,
  asIdList: asIdList,
  isExcluded: isExcluded,
  filterAlbumMedia: filterAlbumMedia,
  handleAlbumMediaList: handleAlbumMediaList,
}
