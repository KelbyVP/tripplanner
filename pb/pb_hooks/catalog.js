/// <reference path="../pb_data/types.d.ts" />
/**
 * Runtime catalog for hooks (access-control contract).
 *
 * Parent map: when a row carries this relation, scope is copied from the parent.
 * Do not hand-list SCOPED collections here — denorm discovers any collection
 * that has a `scope` field (except scopes itself).
 *
 * Schema fields and API rules live in pb_migrations (single factory). When you
 * add a parented collection, add it here so scope is derived correctly.
 */
module.exports = {
  /**
   * collectionName -> { field, collection }
   * field: relation on the new row; collection: parent collection name.
   */
  PARENT_OF: {
    segments: { field: "trip", collection: "trips" },
    days: { field: "trip", collection: "trips" },
    occasions: { field: "day", collection: "days" },
    activities: { field: "occasion", collection: "occasions" },
    outfits: { field: "occasion", collection: "occasions" },
    album_media: { field: "album", collection: "albums" },
    quota_targets: { field: "pack", collection: "attribute_packs" },
    device_clocks: { field: "device", collection: "devices" },
    med_plans: { field: "traveler", collection: "travelers" },
  },

  /** Collections with null rules (server-only). Client denorm still skips them. */
  SERVER_ONLY: ["places", "facts", "sources"],
}
