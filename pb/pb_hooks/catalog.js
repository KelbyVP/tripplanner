/// <reference path="../pb_data/types.d.ts" />
/**
 * Runtime catalog for hooks.
 *
 * PARENT_OF: when a row carries this relation, scope is copied from the parent.
 * AFTER_WRITE: per-collection integrity checks. denorm runs them on the
 * create/update request, before e.next(); they must not need the new row id.
 *
 * RULES and define() live in collection_rules.js. 002, 009, and 010 call define().
 */
module.exports = {
  /**
   * Subject types that may request artwork. A new subject type is a table
   * entry, never a new branch (Brief 08 K5). Size comes from the style-pack
   * role recipe, not from this table.
   */
  ARTWORK_OF: {
    days: {
      roles: ["postcard"],
      facts: ["port_name", "country", "kind", "date"],
      subjectKey: ["country", "port_name"],
      style: "journal-watercolour",
    },
  },

  PARENT_OF: {
    segments: { field: "trip", collection: "trips" },
    days: { field: "trip", collection: "trips" },
    occasions: { field: "day", collection: "days" },
    activities: { field: "occasion", collection: "occasions" },
    album_media: { field: "album", collection: "albums" },
    quota_targets: { field: "pack", collection: "attribute_packs" },
    device_clocks: { field: "device", collection: "devices" },
    med_plans: { field: "traveler", collection: "travelers" },
  },

  /**
   * Name of check functions. Bodies live in after_write_lib (packing,
   * artwork) or scope_lib (01-05). Keeps feature checks out of denorm.
   */
  AFTER_WRITE: {
    album_media: "assertAlbumMediaScope",
    occasions: "assertOccasionDayScope",
    activities: "assertActivityOccasionScope",
    // Brief 05 K4: outfits are not in PARENT_OF. Occasion must exist.
    outfits: "assertOutfitOccasionExists",
    packing_plans: "assertPackingPlanRefsExist",
    artworks: "assertArtworkSubjectScope",
  },
}
