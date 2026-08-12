/// <reference path="../pb_data/types.d.ts" />
/**
 * Runtime catalog for hooks.
 *
 * PARENT_OF: when a row carries this relation, scope is copied from the parent.
 * AFTER_WRITE: per-collection integrity checks (one call site in denorm).
 *
 * Schema + API rules live in pb_migrations/002 (define factory).
 */
module.exports = {
  PARENT_OF: {
    segments: { field: "trip", collection: "trips" },
    days: { field: "trip", collection: "trips" },
    occasions: { field: "day", collection: "days" },
    activities: { field: "occasion", collection: "occasions" },
    // outfits REMOVED (Brief 05 K4): private scope; may point at shared occasion
    album_media: { field: "album", collection: "albums" },
    quota_targets: { field: "pack", collection: "attribute_packs" },
    device_clocks: { field: "device", collection: "devices" },
    med_plans: { field: "traveler", collection: "travelers" },
  },

  /**
   * Name of check functions exported from scope_lib (resolved at call time).
   * Keeps feature checks out of denorm branches.
   */
  AFTER_WRITE: {
    album_media: "assertAlbumMediaScope",
    occasions: "assertOccasionDayScope",
    activities: "assertActivityOccasionScope",
    outfits: "assertOutfitOccasionExists",
  },
}
