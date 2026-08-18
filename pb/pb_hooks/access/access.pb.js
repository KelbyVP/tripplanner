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
    "published_media", "backup_targets", "album_exclusions", "packing_item_states",
  ]
  // Function.apply scrambled Go hook registration.
  onRecordCreate(
    function (e) {
      var access = require(`${__hooks}/access_lib.js`)
      var scope = require(`${__hooks}/dispatch_lib.js`)
      var name = access.collectionName(e)
      var col = access.eventCollection(e)
      var skipField = col && col.fields && !scope.collectionHasScopeField(col)
      if (name && !access.shouldSkipCollection(name) && !skipField) {
        var parent = scope.parentScope(e.app, name, e.record)
        var rawScope = e.record.get("scope")
        var rawBy = e.record.get("created_by")
        var created = access.decideCreate({
          parentScope: parent,
          explicitScope: rawScope,
          createdBy: rawBy,
        })
        if (created.ok) {
          e.record.set("scope", created.scope)
          e.record.set("created_by", created.createdBy)
        } else if (access.createShouldThrow(created, rawScope, rawBy)) {
          throw new BadRequestError(created.error)
        }
        scope.runAfterWriteChecks(e.app, name, e.record, e)
      }
      e.next()
    },
    names[0], names[1], names[2], names[3], names[4], names[5], names[6],
    names[7], names[8], names[9], names[10], names[11], names[12], names[13],
    names[14], names[15], names[16], names[17], names[18], names[19], names[20],
    names[21], names[22], names[23], names[24], names[25], names[26], names[27],
    names[28], names[29], names[30], names[31]
  )
  onRecordUpdate(
    function (e) {
      var access = require(`${__hooks}/access_lib.js`)
      var scope = require(`${__hooks}/dispatch_lib.js`)
      var name = access.collectionName(e)
      var col = access.eventCollection(e)
      var skipField = col && col.fields && !scope.collectionHasScopeField(col)
      if (name && !access.shouldSkipCollection(name) && !skipField) {
        var existing
        try {
          existing = e.app.findRecordById(name, e.record.id)
        } catch (err) {
          // Fail closed. A miss or a lock both skip immutability if swallowed.
          console.log(
            "access: findRecordById failed for " + name + "/" + e.record.id + ": " + err
          )
          throw new NotFoundError("record not found")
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
        scope.runAfterWriteChecks(e.app, name, e.record, e)
      }
      e.next()
    },
    names[0], names[1], names[2], names[3], names[4], names[5], names[6],
    names[7], names[8], names[9], names[10], names[11], names[12], names[13],
    names[14], names[15], names[16], names[17], names[18], names[19], names[20],
    names[21], names[22], names[23], names[24], names[25], names[26], names[27],
    names[28], names[29], names[30], names[31]
  )
  onRecordDelete(
    function (e) { e.next() },
    names[0], names[1], names[2], names[3], names[4], names[5], names[6],
    names[7], names[8], names[9], names[10], names[11], names[12], names[13],
    names[14], names[15], names[16], names[17], names[18], names[19], names[20],
    names[21], names[22], names[23], names[24], names[25], names[26], names[27],
    names[28], names[29], names[30], names[31]
  )
}

register()

if (typeof module !== "undefined" && module.exports) {
  module.exports = { register: register }
}
