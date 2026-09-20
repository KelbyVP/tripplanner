/// <reference path="../pb_data/types.d.ts" />
/**
 * Runtime catalog for hooks.
 *
 * PARENT_OF: when a row carries this relation, scope is copied from the parent.
 * AFTER_WRITE: per-collection integrity checks. denorm runs them on the MODEL
 * create/update hooks, before e.next(), so a hook-side app.save() is checked
 * too (C1/C24) - not on the request, which fires for HTTP only. A check must
 * not need the new row id.
 *
 * ARTWORK_OF and CAPTION_OF are the derivation-engine tables (invariant I3).
 * They stay SEPARATE tables on purpose - artwork is stop-keyed, captions are
 * day-keyed, and the coalesce policies are opposites (Brief 09 K5/K9) - but one
 * engine reads both. Every slot below is data the engine reads; none of it is a
 * branch. `pipeline/contract.js` refuses to boot when a row omits one, so a new
 * subject type cannot be half-added.
 *
 * RULES and define() live in collection_rules.js. 002, 009, 010, and 011 call define().
 */
module.exports = {
  /**
   * Subject types that may request artwork. A new subject type is a table
   * entry, never a new branch (Brief 08 K5). Size comes from the style-pack
   * role recipe, not from this table.
   *
   * Per-subject slots the engine reads:
   *   roles       which asset roles this subject may carry
   *   facts       the fields the prompt names
   *   subjectKey  the fields the asset key is built from
   *   style       the style-pack entry (descriptor.packField)
   *   project     the fields resolve.project lifts off the record
   *   isoFields   projected fields narrowed to a calendar day
   *   dirtyOn     a THIRD list: what makes a re-write worth re-enqueueing.
   *               Never `facts`, never `subjectKey`. A day re-enqueues on
   *               country or place_name; editing its date or kind does not
   *               move the postcard.
   *   context     how contextFromSubject reads this subject: which field
   *               carries the time of day, and whether it gets a place phrase
   *   parent      the row whose facts merge in, or null
   *   sources     trip-wide context reads (artwork needs none)
   *   dirtySignals writes elsewhere that dirty this subject's asset
   */
  ARTWORK_OF: {
    days: {
      roles: ["postcard"],
      facts: ["place_name", "country", "kind", "date"],
      subjectKey: ["country", "place_name"],
      style: "journal-watercolour",
      project: ["place_name", "country", "date"],
      isoFields: ["date"],
      dirtyOn: ["country", "place_name"],
      context: { timeOfDay: null, place: false },
      parent: null,
      sources: [],
      dirtySignals: [],
    },
    occasions: {
      roles: ["postcard"],
      facts: ["label", "exposure", "dress_code"],
      // CONTENT, not the record id (TDD step 2.7, gap C40). `date` rides in on
      // the parent merge below; `start` and `label` are the occasion's own.
      // The id was three defects at once: nothing outside the database could
      // name the key, so the exporter could not stamp a fixture occasion (2.8);
      // the client's live path has always asked for a three-part content key,
      // so client and server never matched; and a re-seed rewrote every id and
      // orphaned every rendered plate for data that had not changed.
      subjectKey: ["date", "start", "label"],
      style: "journal-watercolour",
      composition:
        "close or mid view of that event filling the frame, setting and weather behind, wide margin of bare paper",
      project: ["day", "start", "label", "exposure", "dress_code"],
      isoFields: [],
      dirtyOn: ["day", "start", "label"],
      // An occasion has no kind table entry worth trusting, so its time of day
      // comes from the clock. That used to be contextFromOccasion.
      context: { timeOfDay: "start", place: true },
      // loadDayRow + enrichOccasionFromDay, as data.
      parent: {
        field: "day",
        collection: "days",
        onMissing: "open",
        merge: ["place_name", "country", "date", "trip"],
      },
      sources: [],
      dirtySignals: [],
    },
  },

  /**
   * Subject types that may request a hero caption. Day-keyed, not stop-keyed.
   * Do not merge with ARTWORK_OF (Brief 09 K5/K9).
   *
   * `sources` is the trip-wide snapshot the caption context is assembled from
   * (K23). Each read carries its OWN failure policy, because the two answers
   * genuinely differ: a short sibling-day list silently changes days_in_trip
   * and the derived token, so it fails closed; a caption with no occasion facts
   * is still a caption, so that one fails open.
   *
   * `dirtySignals` is K27: an occasion is never a caption subject of its own,
   * but writing one dirties its parent day's caption. That is a catalog row,
   * not a second hook file.
   */
  CAPTION_OF: {
    days: {
      roles: ["hero"],
      facts: ["kind", "date", "place_name", "country", "currency", "segment_time_offset_min"],
      occasionFacts: ["id", "label", "kind", "start"],
      subjectKey: ["date"],
      voice: "journal-note",
      project: [
        "date",
        "kind",
        "place_name",
        "country",
        "currency",
        "segment_time_offset_min",
        "trip",
      ],
      isoFields: ["date"],
      // Empty on purpose (K24): the caption re-derives on every write and the
      // facts hash is the dirty test. Empty is a decision; absent is a defect.
      dirtyOn: [],
      context: {},
      parent: null,
      sources: [
        {
          as: "tripStart",
          kind: "one",
          by: "trip",
          collection: "trips",
          pick: "start",
          iso: true,
          onMissing: "open",
        },
        {
          as: "siblingDays",
          kind: "many",
          collection: "days",
          field: "trip",
          equals: "trip",
          project: "self",
          onMissing: "closed",
        },
        {
          as: "occasions",
          kind: "many",
          collection: "occasions",
          field: "day",
          equals: "id",
          project: "occasionFacts",
          onMissing: "open",
        },
      ],
      dirtySignals: [{ collection: "occasions", field: "day" }],
    },
  },

  /**
   * Subject types that may request walk minutes. A third table, not a second
   * role on ARTWORK_OF: `assertCatalogTable` validates `spec[packField]`
   * against `pack[packBucket]`, so a walk descriptor reading ARTWORK_OF would
   * demand that every artwork row also name a walk method.
   *
   * The subject is `days`, keyed exactly as ARTWORK_OF.days is. `places` would
   * be the tidier noun and is referenced by zero hooks and zero tools, so it
   * would mean seeding a second entity before a single walk row could exist.
   *
   * Sea days drop out with no engine slot at all: `requiredValues` on the
   * descriptor is a truthiness gate, and every sea day carries country "".
   * That is why there is no `requiredMatch` slot and no `kind` test here.
   */
  WALK_OF: {
    days: {
      roles: ["ashore"],
      facts: ["place_name", "country", "kind", "date"],
      subjectKey: ["country", "place_name"],
      method: "pier-to-centre-2026.08",
      // all_aboard is projected for the eligibility gate, not for the prompt:
      // WALK_DESCRIPTOR.requiredValues reads it off this row, and hasRequiredValues
      // only sees what project copied. It is deliberately not in `facts` - the
      // walk method never reads a clock.
      project: ["place_name", "country", "date", "trip", "all_aboard"],
      isoFields: ["date"],
      // A THIRD list, never defaulted to `facts`. Walk minutes are a property
      // of the place, so a Brief 12 ashore-time edit or a date fix must not
      // re-enqueue a row whose port has not moved. all_aboard stays out of it
      // for that reason even though it gates eligibility: a day that gains an
      // all-aboard time with its port unmoved is picked up by a full pass of
      // tools/walk-request.mjs, not by churning the day write.
      dirtyOn: ["country", "place_name"],
      context: { timeOfDay: null, place: false },
      parent: null,
      sources: [],
      dirtySignals: [],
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
   * Name of check functions. Every body lives in after_write_lib.js; the
   * name is routed to it by dispatch/after_write.js. Keeps feature checks
   * out of denorm, and out of the Plane 1 access kernel (gap S3).
   */
  AFTER_WRITE: {
    album_media: "assertAlbumMediaScope",
    // Brief 12 K19: field shape of the seven call-time columns. No parent
    // read, no pair requirement - one bound is a legal save.
    // Brief 20 K23: rebuildInTownWindows follows assertDayAshore.
    days: ["assertDayAshore", "rebuildInTownWindows"],
    occasions: "assertOccasionDayScope",
    activities: "assertActivityOccasionScope",
    // Brief 05 K4: outfits are not in PARENT_OF. Occasion must exist.
    outfits: "assertOutfitOccasionExists",
    // TWO checks (TDD step 1.20). The refs, and then the per-trip item states
    // that migration 020 moved off items.state.
    packing_plans: ["assertPackingPlanRefsExist", "assertPackingItemStates"],
    // TDD step 1.9 (gap C42). `participants` is derived from versions[].by;
    // the T6 rule reads it, so nothing else may be its author.
    conflicts: "assertConflictParticipants",
    // TDD step 1.18 (gap C28). Store-time half of the licence rule; the export
    // chokepoint reads the same license_lib table at export time.
    sources: "assertSourceLicense",
    // TDD step 2b.7 (gap C36): the target is an expression now, and quota_lib
    // is the one author of what a legal one is. Registered here rather than
    // enforced by the column, so the refusal has one message.
    quota_targets: "assertQuotaTarget",
    // TWO checks (TDD step 2.9). The scope match, and then likeness consent
    // plus input provenance for a try-on. A list, because a collection can
    // need more than one integrity rule and the second must be visible in this
    // table rather than folded inside the first.
    artworks: ["assertArtworkSubjectScope", "assertLikenessConsent"],
    captions: "assertCaptionSubjectScope",
    walks: "assertWalkSubjectScope",
    // A task's scope must equal its source document's scope; traveler is
    // existence-only (trip-scoped notices legitimately name a personal-scope
    // traveler).
    tasks: "assertTaskSourceScope",
    // Brief 14 K3, security half: trip/scope/day agreement plus the author
    // gate (scope member, real traveler, not the render service account).
    // Deliberately NOT in PARENT_OF - a check-in names its own scope.
    checkins: "assertCheckinRefs",
  },

  /**
   * Collection -> name of the pure decision that judges the raw REQUEST BODY.
   *
   * A second table rather than a second use of AFTER_WRITE, because the two
   * run on two different events and neither can do the other's job. AFTER_WRITE
   * runs on the model hook, which sees a record and no request at all
   * (core.RecordEvent carries app, context, record and type). This one runs on
   * the request hook, which is the only place the body a client actually sent
   * still exists - PocketBase has already dropped every key that matches no
   * column by the time a record exists.
   *
   * Bodies live in the named pure lib; dispatch/request_body.js routes the name
   * and denorm.pb.js calls the router, so denorm never learns a feature
   * collection's name.
   */
  REQUEST_BODY: {
    // Brief 14 K5 guard half. The defence is that migration 016 declares no
    // column a coordinate could land in; this refuses the attempt out loud.
    checkins: "decideCheckinBody",
    // TDD step 1.16 (gap C13). A `days` create must NAME the ship-time offset.
    // This is the one event where absence is still visible: `required: true` on
    // the column would refuse offset 0 and still store an absent offset as 0.
    days: "decideDayBody",
  },
}
