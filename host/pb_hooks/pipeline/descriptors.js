/// <reference path="../../pb_data/types.d.ts" />
/**
 * The derivation descriptors (tdd-01-architecture 6.3, invariant I3).
 *
 * A new ASSET type is one descriptor here. A new SUBJECT type is one row in
 * the catalog table this descriptor names. Neither is a new file, and neither
 * is a branch (Brief 08 K5).
 *
 * ARTWORK_OF and CAPTION_OF stay separate tables (Brief 09 K5/K9): artwork is
 * stop-keyed, captions are day-keyed, and the coalesce policies are opposites.
 * Only the reading code is shared. Everything Brief 09 needs that Brief 08 does
 * not is a slot below, so the caption pipeline is this file plus catalog rows
 * rather than a second copy of the engine:
 *
 *   partitionField          the trip that narrows a repeating date key (K6)
 *   liveStatuses            pending only, so last-good coexists with a refresh
 *   lastGoodStatuses        the row a refresh supersedes (K25)
 *   coalescePolicy          restamp-and-supersede, not skip-if-live
 *   contextShape            an envelope of trip-wide reads, not one row (K23)
 *   snapshotField           where the serialized context lands (facts_json)
 *   contextFallbackFields   what the context answers when the fill did not
 *   requiredValues          a caption without a trip is not enqueued
 *   bodyFields              trip is stamped from the subject, not from the fill
 *   identityFields          written once, on create; never on a restamp
 *
 * `assertDescriptor` and `assertAgainstSchema` in contract.js turn a broken
 * promise here into a boot failure rather than a review miss.
 */

var ARTWORK_DESCRIPTOR = {
  name: "artwork",
  collection: "artworks",
  catalogTable: "ARTWORK_OF",
  role: "postcard",
  packModule: "artwork_style_pack.js",
  packField: "style",
  packBucket: "styles",
  packArg: "entry",
  promptModule: "assets/artwork_prompt_lib.js",
  fill: "fillArtworkCreate",
  fillExtra: null,
  factsFn: "copySubjectFacts",
  contextShape: "subject",
  contextFn: "contextFromSubject",
  requires: {
    asset: [
      "created",
      "updated",
      "subject_key",
      "role",
      "status",
      "scope",
      "created_by",
    ],
    subject: ["scope"],
  },
  requiredValues: [],
  partitionField: null,
  order: { key: "created", tiebreak: "id", direction: "asc" },
  publishOrder: { key: "created", tiebreak: "id", direction: "desc" },
  // Brief 08: approved and published are live, so a finished postcard is a
  // cache hit. Captions cannot do this (K25); that is why policy is a slot.
  liveStatuses: ["requested", "generating", "review", "approved", "published"],
  lastGoodStatuses: [],
  coalescePolicy: "skip-if-live",
  liveQuery: "filter",
  rowFields: [],
  identityFields: [
    "subject_collection",
    "subject_id",
    "role",
    "scope",
    "created_by",
  ],
  bodyFields: [],
  stampFields: [
    "subject_key",
    "prompt",
    "negative",
    "prompt_source",
    "prompt_hash",
    "prompt_version",
    "style_version",
    "seed",
    "attempt",
    "status",
  ],
  optionalStampFields: ["bundle_key"],
  snapshotField: null,
  contextFallbackFields: [],
  provenanceFields: [
    "prompt",
    "prompt_hash",
    "prompt_version",
    "style_version",
    "provider_id",
    "model_id",
    "seed",
    "params_json",
  ],
  logTag: "artwork",
}

var CAPTION_DESCRIPTOR = {
  name: "caption",
  collection: "captions",
  catalogTable: "CAPTION_OF",
  role: "hero",
  packModule: "caption_voice_pack.js",
  packField: "voice",
  packBucket: "voice",
  // fillCaptionCreate takes the whole voice pack, not the named entry; the
  // entry still has to resolve, which is what packBucket is validated against.
  packArg: "module",
  promptModule: "assets/caption_lib.js",
  fill: "fillCaptionCreate",
  // The uniqueness ledger. Empty on the enqueue path: a requested row carries
  // no text yet, so there is nothing to be unique against until the worker runs.
  fillExtra: [],
  // caption_lib takes no catalog and has no copySubjectFacts (Brief 09 K7 and
  // the file-text guard in lib_punctuate.test.js). The engine copies spec.facts.
  factsFn: null,
  contextShape: "envelope",
  contextFn: "deriveContext",
  requires: {
    asset: [
      "created",
      "updated",
      "trip",
      "subject_key",
      "role",
      "status",
      "facts_hash",
    ],
    subject: ["scope", "trip"],
  },
  requiredValues: ["trip"],
  // A date repeats across trips; a stop key does not (K6).
  partitionField: "trip",
  order: { key: "created", tiebreak: "id", direction: "asc" },
  publishOrder: { key: "created", tiebreak: "id", direction: "desc" },
  // Pending only (Brief 09 K25). A last-good approved row must sit beside a
  // refresh, so approved and published are deliberately absent here and named
  // as lastGoodStatuses instead.
  liveStatuses: ["requested", "generating", "review"],
  lastGoodStatuses: ["approved", "published"],
  coalescePolicy: "restamp-and-supersede",
  liveQuery: "all",
  // text so a superseding decision can see the last-good sentence (K26).
  rowFields: ["trip", "text"],
  identityFields: [
    "subject_collection",
    "subject_id",
    "role",
    "scope",
    "created_by",
  ],
  bodyFields: ["trip"],
  stampFields: [
    "trip",
    "subject_key",
    "status",
    "facts_json",
    "facts_hash",
    "prompt",
    "prompt_source",
    "prompt_hash",
    "prompt_version",
    "voice_version",
    "provider_id",
    "model_id",
    "seed",
    "attempt",
    "params_json",
  ],
  optionalStampFields: ["supersedes"],
  snapshotField: "facts_json",
  contextFallbackFields: ["facts_hash"],
  provenanceFields: [
    "prompt",
    "prompt_hash",
    "prompt_version",
    "voice_version",
    "provider_id",
    "model_id",
    "seed",
    "params_json",
  ],
  // Caption's ladder adds two edges artwork forbids. lifecycle_lib owns the
  // base; these are the only extras.
  extraTransitions: {
    review: { requested: true },
    approved: { superseded: true },
  },
  logTag: "caption",
}

/**
 * Walk minutes (Brief 13 follow-up). The third asset type, and the proof that
 * the second one did not hard-code a pair: everything walk needs that neither
 * of the other two has is a slot below, and the only new files are a pure
 * prompt library and a curated method pack.
 *
 * Three slots carry the whole of what makes a walk different:
 *
 *   requiredValues   a day with no trip, no port name, no country or no
 *                    all-aboard time is not a shore stop. Every sea day carries
 *                    country "", and every day nobody goes ashore on carries
 *                    all_aboard "" (Brief 12's ASHORE_NONE), so New York
 *                    (embark) and Barcelona (disembark) - which do carry a
 *                    country - drop out on the same truthiness gate that
 *                    already exists (enqueue.hasRequiredValues) rather than on
 *                    a new engine slot that tests `kind`.
 *   rowFields        the trip, so coalesce.matches can read the partition off
 *                    the thin live row. Without it another trip's walk row
 *                    reads as this trip's duplicate.
 *   liveQuery        "all", for the same reason: the SQL filter narrows on
 *                    subject_key and role only, so the partition has to be
 *                    applied in JS over the whole set.
 */
var WALK_DESCRIPTOR = {
  name: "walk",
  collection: "walks",
  catalogTable: "WALK_OF",
  role: "ashore",
  packModule: "walk_method_pack.js",
  packField: "method",
  packBucket: "methods",
  // fillWalkCreate takes the named method entry, the way the artwork fill takes
  // the named style: the whole pack is not the argument, but the entry still
  // has to resolve, which is what packBucket is validated against.
  packArg: "entry",
  promptModule: "assets/walk_lib.js",
  fill: "fillWalkCreate",
  fillExtra: null,
  // walk_lib imports no catalog, so the engine copies spec.facts off the
  // projected row (resolve.copyFacts) - caption's choice, not artwork's.
  factsFn: null,
  contextShape: "subject",
  contextFn: "contextFromSubject",
  requires: {
    asset: [
      "created",
      "updated",
      "trip",
      "subject_key",
      "role",
      "status",
      "scope",
      "created_by",
    ],
    subject: ["scope", "trip", "place_name", "country", "all_aboard"],
  },
  // A shore stop, and only a shore stop. Truthiness, not a kind test.
  requiredValues: ["trip", "place_name", "country", "all_aboard"],
  // A port key repeats across trips, so without the partition a second trip
  // would silently never enqueue.
  partitionField: "trip",
  order: { key: "created", tiebreak: "id", direction: "asc" },
  publishOrder: { key: "created", tiebreak: "id", direction: "desc" },
  // Artwork's set, not caption's: an approved walk is a cache hit, because the
  // minutes do not go stale on a day write.
  liveStatuses: ["requested", "generating", "review", "approved", "published"],
  lastGoodStatuses: [],
  coalescePolicy: "skip-if-live",
  liveQuery: "all",
  rowFields: ["trip"],
  identityFields: [
    "subject_collection",
    "subject_id",
    "role",
    "scope",
    "created_by",
  ],
  bodyFields: ["trip"],
  // place_name and country are stamped columns so the exporter keys on a column
  // rather than doing subject_key string surgery.
  stampFields: [
    "trip",
    "subject_key",
    "place_name",
    "country",
    "status",
    "prompt",
    "prompt_source",
    "prompt_hash",
    "prompt_version",
    "method_version",
    "seed",
    "attempt",
  ],
  optionalStampFields: ["bundle_key"],
  snapshotField: null,
  contextFallbackFields: [],
  provenanceFields: [
    "prompt",
    "prompt_hash",
    "prompt_version",
    "method_version",
    "provider_id",
    "model_id",
    "seed",
    "params_json",
  ],
  logTag: "walk",
}

/** Every descriptor, for boot validation. */
var ALL = [ARTWORK_DESCRIPTOR, CAPTION_DESCRIPTOR, WALK_DESCRIPTOR]

/** Descriptors the after-success engine drives. */
var ENQUEUE = [ARTWORK_DESCRIPTOR, CAPTION_DESCRIPTOR, WALK_DESCRIPTOR]

module.exports = {
  ARTWORK_DESCRIPTOR: ARTWORK_DESCRIPTOR,
  CAPTION_DESCRIPTOR: CAPTION_DESCRIPTOR,
  WALK_DESCRIPTOR: WALK_DESCRIPTOR,
  ALL: ALL,
  ENQUEUE: ENQUEUE,
}
