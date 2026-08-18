/// <reference path="../../pb_data/types.d.ts" />
/**
 * Model hooks fire for app.save() and app.delete(); request hooks do not.
 * Each callback requires its library itself: JSVM does not close over
 * file-level helpers.
 */

var registered = false

function register() {
  if (registered) return
  registered = true
  var names = [
    "devices", "trips", "segments", "days", "occasions", "activities",
    "travelers", "documents", "med_plans", "tasks", "expenses", "cash_plans",
    "items", "outfits", "attribute_packs", "quota_targets", "memories",
    "albums", "album_media", "share_proposals", "conflicts", "device_clocks",
    "sync_log", "push_tokens", "notice_log", "packing_plans", "artworks", "captions",
  ]
  onRecordCreate(
    function (e) {
      try {
        var access = require(`${__hooks}/access_lib.js`)
        var scope = require(`${__hooks}/scope_lib.js`)
        var name = access.collectionName(e)
        var col = access.eventCollection(e)
        var skipField = col && col.fields && !scope.collectionHasScopeField(col)
        if (name && !access.shouldSkipCollection(name) && !skipField) {
          var parent = scope.parentScope(e.app, name, e.record)
          var created = access.decideCreate({
            parentScope: parent,
            explicitScope: e.record.get("scope"),
            createdBy: e.record.get("created_by"),
          })
          if (created.ok) {
            e.record.set("scope", created.scope)
            e.record.set("created_by", created.createdBy)
          } else if (e.record.get("scope") === "" || e.record.get("created_by") === "") {
            throw new BadRequestError(created.error)
          }
          scope.runAfterWriteChecks(e.app, name, e.record)
        }
      } catch (err) {
        if (err && err.name === "BadRequestError") throw err
        console.log("access: create failed: " + err)
      }
      e.next()
    },
    names[0], names[1], names[2], names[3], names[4], names[5], names[6],
    names[7], names[8], names[9], names[10], names[11], names[12], names[13],
    names[14], names[15], names[16], names[17], names[18], names[19], names[20],
    names[21], names[22], names[23], names[24], names[25], names[26], names[27]
  )
  onRecordUpdate(
    function (e) {
      try {
        var access = require(`${__hooks}/access_lib.js`)
        var scope = require(`${__hooks}/scope_lib.js`)
        var name = access.collectionName(e)
        var col = access.eventCollection(e)
        var skipField = col && col.fields && !scope.collectionHasScopeField(col)
        if (name && !access.shouldSkipCollection(name) && !skipField) {
          var existing
          try {
            existing = e.app.findRecordById(name, e.record.id)
          } catch (err) {
            console.log(
              "access: findRecordById failed for " + name + "/" + e.record.id + ": " + err
            )
            if (String(err).indexOf("missing") >= 0) {
              throw new NotFoundError("record not found")
            }
            e.next()
            return
          }
          var updated = access.decideUpdate({
            oldScope: existing.get("scope"),
            newScope: e.record.get("scope"),
            oldCreatedBy: existing.get("created_by"),
            collectionName: name,
            recordId: e.record.id,
          })
          if (!updated.ok) throw new BadRequestError(updated.error)
          e.record.set("scope", updated.scope)
          if (updated.createdBy) e.record.set("created_by", updated.createdBy)
          scope.runAfterWriteChecks(e.app, name, e.record)
        }
      } catch (err) {
        if (err && (err.name === "BadRequestError" || err.name === "NotFoundError")) throw err
        console.log("access: update failed: " + err)
      }
      e.next()
    },
    names[0], names[1], names[2], names[3], names[4], names[5], names[6],
    names[7], names[8], names[9], names[10], names[11], names[12], names[13],
    names[14], names[15], names[16], names[17], names[18], names[19], names[20],
    names[21], names[22], names[23], names[24], names[25], names[26], names[27]
  )
  onRecordDelete(
    function (e) { e.next() },
    names[0], names[1], names[2], names[3], names[4], names[5], names[6],
    names[7], names[8], names[9], names[10], names[11], names[12], names[13],
    names[14], names[15], names[16], names[17], names[18], names[19], names[20],
    names[21], names[22], names[23], names[24], names[25], names[26], names[27]
  )
}

register()

if (typeof module !== "undefined" && module.exports) {
  module.exports = { register: register }
}
