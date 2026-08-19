/// <reference path="../pb_data/types.d.ts" />
/**
 * Runtime catalog for hooks.
 *
 * PARENT_OF: when a row carries this relation, scope is copied from the parent.
 * AFTER_WRITE: per-collection integrity checks. denorm runs them on the
 * create/update request, before e.next(); they must not need the new row id.
 *
 * RULES and define() live in collection_rules.js. 002, 009, 010, and 011 call define().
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
      facts: ["place_name", "country", "kind", "date"],
      subjectKey: ["country", "place_name"],
      style: "journal-watercolour",
    },
    occasions: {
      roles: ["postcard"],
      facts: ["label", "exposure", "dress_code"],
      subjectKey: ["day", "start", "label"],
      style: "journal-watercolour",
      composition:
        "close or mid view of that event filling the frame, setting and weather behind, wide margin of bare paper",
    },
  },

  /**
   * Subject types that may request a try-on render. Separate from
   * ARTWORK_OF so a traveler write does not enqueue a postcard.
   */
  TRYON_OF: {
    travelers: {
      roles: ["tryon"],
      facts: ["likeness_consent"],
      subjectKey: ["user"],
      style: "journal-watercolour",
      inputs: ["base_photo", "garment_photo"],
      consentGate: "likeness",
    },
  },

  /**
   * Subject types that may request a hero caption. Day-keyed, not stop-keyed.
   * Do not merge with ARTWORK_OF (Brief 09 K5/K9).
   */
  CAPTION_OF: {
    days: {
      roles: ["hero"],
      facts: ["kind", "date", "place_name", "country", "currency", "segment_time_offset_min"],
      occasionFacts: ["id", "label", "kind", "start"],
      subjectKey: ["date"],
      voice: "journal-note",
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
    packing_item_states: { field: "packing_plan", collection: "packing_plans" },
  },

  /**
   * Name of check functions. Bodies live in after_write_lib (packing,
   * artwork) or dispatch_lib (01-05). Keeps feature checks out of denorm.
   */
  AFTER_WRITE: {
    album_media: "assertAlbumMediaScope",
    occasions: "assertOccasionDayScope",
    activities: "assertActivityOccasionScope",
    // Brief 05 K4: outfits are not in PARENT_OF. Occasion must exist.
    outfits: "assertOutfitOccasionExists",
    packing_plans: "assertPackingPlanRefsExist",
    packing_item_states: "assertPackingItemStateRefsExist",
    artworks: "assertArtworkSubjectScope",
    captions: "assertCaptionSubjectScope",
    // A json field still stores a bare number; refuse it on write.
    quota_targets: "assertQuotaTargetExpression",
    // participants is the union of versions[].by, not scope membership.
    conflicts: "maintainConflictParticipants",
    // NumberField.required bans 0. Presence is read from the request body.
    days: "assertDaySegmentTimeOffset",
    sources: "assertSourceLicenseFields",
    facts: "assertFactSourceAttribution",
  },

  /**
   * Export class per collection. An unlisted key reads as never (I5).
   * shareable still requires --scope; a differing row.scope is dropped.
   */
  EXPORT_OF: {
    users: "never",
    scopes: "scoped-only",
    devices: "never",
    trips: "scoped-only",
    segments: "scoped-only",
    days: "scoped-only",
    places: "shareable",
    occasions: "scoped-only",
    activities: "scoped-only",
    travelers: "scoped-only",
    documents: "scoped-only",
    med_plans: "scoped-only",
    tasks: "scoped-only",
    expenses: "scoped-only",
    cash_plans: "scoped-only",
    items: "scoped-only",
    outfits: "scoped-only",
    attribute_packs: "scoped-only",
    quota_targets: "scoped-only",
    memories: "never",
    albums: "scoped-only",
    album_media: "scoped-only",
    share_proposals: "never",
    conflicts: "scoped-only",
    device_clocks: "never",
    sources: "shareable",
    facts: "shareable",
    sync_log: "never",
    push_tokens: "never",
    notice_log: "never",
    packing_plans: "scoped-only",
    packing_item_states: "scoped-only",
    artworks: "scoped-only",
    captions: "scoped-only",
    published_media: "scoped-only",
    invites: "never",
    backup_targets: "never",
    album_exclusions: "scoped-only",
    claims: "never",
    ships: "shareable",
    decks: "shareable",
    cabins: "shareable",
    media_screen_state: "never",
  },
}
