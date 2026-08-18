/// <reference path="../pb_data/types.d.ts" />
/**
 * All non-spine collections from one catalog + rule templates.
 *
 * PB 0.39 multi-relation rules use `.id ?=` (see 001 header note).
 * Templates match access-control-contract.md §4 (T1–T7).
 */
migrate((app) => {
  const { define, rel } = require(`${__hooks}/collection_rules.js`)
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")

  // ---- Catalog (order respects relations) ----

  // devices first so later T4 rows can relate to them (uses RULES, not hand-built).
  const devicesId = define(app, users, scopes, "devices", "T7", [
    rel("user", users.id, { required: true, onDelete: "block" }),
    { type: "text", name: "label", required: false, max: 120 },
    {
      type: "select",
      name: "platform",
      required: false,
      maxSelect: 1,
      values: ["android", "desktop", "camera", "other"],
    },
  ])

  const tripsId = define(app, users, scopes, "trips", "T1", [
    {
      type: "select",
      name: "type",
      required: true,
      maxSelect: 1,
      values: ["cruise", "road", "general"],
    },
    { type: "text", name: "name", required: true, max: 200 },
    { type: "date", name: "start", required: true },
    { type: "date", name: "end", required: true },
    { type: "text", name: "reservation", required: false, max: 64 },
    { type: "text", name: "ship", required: false, max: 120 },
  ])

  // Wire scopes.trip now that trips exists (no interim trip_id field).
  scopes.fields.add(new RelationField({
    name: "trip",
    collectionId: tripsId,
    maxSelect: 1,
    required: false,
    cascadeDelete: false,
  }))
  app.save(scopes)

  define(app, users, scopes, "segments", "T1", [
    rel("trip", tripsId, { required: true, onDelete: "cascade" }),
    {
      type: "select",
      name: "kind",
      required: true,
      maxSelect: 1,
      values: ["sail", "flight", "drive", "stay"],
    },
    { type: "date", name: "start", required: false },
    { type: "date", name: "end", required: false },
    { type: "text", name: "operator", required: false, max: 120 },
  ])

  const daysId = define(app, users, scopes, "days", "T1", [
    rel("trip", tripsId, { required: true, onDelete: "cascade" }),
    { type: "date", name: "date", required: true },
    {
      type: "select",
      name: "kind",
      required: true,
      maxSelect: 1,
      values: ["port", "sea", "drive", "rest", "embark", "disembark"],
    },
    { type: "text", name: "port_name", required: false, max: 120 },
    { type: "text", name: "country", required: false, max: 80 },
    { type: "text", name: "currency", required: false, max: 8 },
    { type: "number", name: "ship_time_offset_min", required: false },
  ])

  const placesId = define(app, users, scopes, "places", "T5", [
    { type: "text", name: "name", required: true, max: 200 },
    { type: "text", name: "country", required: false, max: 80 },
    { type: "json", name: "coords", required: false },
    {
      type: "select",
      name: "type",
      required: true,
      maxSelect: 1,
      values: ["port", "city", "stop", "attraction"],
    },
  ])

  const occasionsId = define(app, users, scopes, "occasions", "T1", [
    rel("day", daysId, { required: true, onDelete: "cascade" }),
    {
      type: "select",
      name: "kind",
      required: true,
      maxSelect: 1,
      values: ["excursion", "dinner", "show", "pool", "transit", "lunch", "other"],
    },
    { type: "text", name: "start", required: false, max: 32 },
    { type: "text", name: "end", required: false, max: 32 },
    { type: "text", name: "dress_code", required: false, max: 80 },
    {
      type: "select",
      name: "exposure",
      required: false,
      maxSelect: 1,
      values: ["indoor", "outdoor", "mixed"],
    },
    {
      type: "select",
      name: "activity_level",
      required: false,
      maxSelect: 1,
      values: ["low", "moderate", "high"],
    },
  ])

  define(app, users, scopes, "activities", "T1", [
    rel("occasion", occasionsId, { required: true, onDelete: "cascade" }),
    rel("place", placesId, { required: false, onDelete: "null-and-tolerate" }),
    { type: "number", name: "cost", required: false },
    { type: "text", name: "booking_ref", required: false, max: 80 },
    { type: "bool", name: "cash_required", required: false },
    {
      type: "select",
      name: "status",
      required: false,
      maxSelect: 1,
      values: ["planned", "booked", "done", "cancelled"],
    },
  ])

  const travelersId = define(app, users, scopes, "travelers", "T1", [
    rel("user", users.id, { required: true, onDelete: "block" }),
    { type: "json", name: "sizes", required: false },
    { type: "json", name: "preferences", required: false },
    { type: "json", name: "dietary", required: false },
    { type: "json", name: "loyalty", required: false },
    { type: "json", name: "likeness_consent", required: false },
  ])

  define(app, users, scopes, "documents", "T2", [
    rel("traveler", travelersId, { required: false, onDelete: "null-and-tolerate" }),
    {
      type: "select",
      name: "kind",
      required: true,
      maxSelect: 1,
      values: ["passport", "visa", "boarding_pass", "insurance", "other"],
    },
    {
      type: "file",
      name: "file",
      required: false,
      maxSelect: 1,
      maxSize: 20971520,
      protected: true,
      mimeTypes: ["image/jpeg", "image/png", "image/webp", "application/pdf"],
    },
    { type: "date", name: "expires_on", required: false },
    { type: "number", name: "remediation_days", required: false },
    { type: "text", name: "label", required: false, max: 120 },
  ])

  define(app, users, scopes, "med_plans", "T2", [
    rel("traveler", travelersId, { required: true, onDelete: "block" }),
    { type: "text", name: "drug", required: true, max: 200 },
    { type: "text", name: "form", required: false, max: 80 },
    { type: "json", name: "schedule", required: false },
    { type: "text", name: "storage", required: false, max: 120 },
    { type: "json", name: "customs_flags", required: false },
  ])

  define(app, users, scopes, "tasks", "T1", [
    { type: "text", name: "title", required: true, max: 200 },
    { type: "text", name: "due_rule", required: false, max: 200 },
    { type: "number", name: "lead_days", required: false },
    {
      type: "select",
      name: "status",
      required: false,
      maxSelect: 1,
      values: ["open", "done", "skipped"],
    },
    { type: "text", name: "module", required: false, max: 80 },
  ])

  define(app, users, scopes, "expenses", "T2", [
    rel("trip", tripsId, { required: false, onDelete: "null-and-tolerate" }),
    rel("day", daysId, { required: false, onDelete: "null-and-tolerate" }),
    { type: "number", name: "amount", required: true },
    { type: "text", name: "currency", required: true, max: 8 },
    rel("payer", users.id, { required: false, onDelete: "null-and-tolerate" }),
    { type: "text", name: "split_rule", required: false, max: 120 },
    { type: "text", name: "note", required: false, max: 400 },
  ])

  define(app, users, scopes, "cash_plans", "T1", [
    rel("trip", tripsId, { required: true, onDelete: "cascade" }),
    { type: "text", name: "country", required: true, max: 80 },
    { type: "text", name: "currency", required: true, max: 8 },
    { type: "number", name: "amount", required: true },
    { type: "json", name: "denominations", required: false },
    { type: "json", name: "reasons", required: false },
  ])

  const itemsId = define(app, users, scopes, "items", "T1", [
    rel("traveler", travelersId, { required: false, onDelete: "null-and-tolerate" }),
    { type: "text", name: "category", required: true, max: 80 },
    { type: "text", name: "name", required: false, max: 120 },
    { type: "json", name: "attributes", required: false },
    {
      type: "select",
      name: "state",
      required: false,
      maxSelect: 1,
      values: ["owned", "to_buy", "packed", "worn"],
    },
  ])

  define(app, users, scopes, "outfits", "T1", [
    rel("occasion", occasionsId, { required: true, onDelete: "cascade" }),
    rel("traveler", travelersId, { required: false, onDelete: "null-and-tolerate" }),
    rel("items", itemsId, { maxSelect: 50, required: false, onDelete: "null-and-tolerate" }),
    { type: "number", name: "score", required: false },
  ])

  const packsId = define(app, users, scopes, "attribute_packs", "T3", [
    { type: "text", name: "name", required: true, max: 120 },
    { type: "json", name: "rules", required: false },
  ])

  define(app, users, scopes, "quota_targets", "T3", [
    rel("pack", packsId, { required: true, onDelete: "cascade" }),
    { type: "text", name: "key", required: true, max: 80 },
    { type: "json", name: "target", required: true },
  ])

  // memories: create then add self-relation source_memory
  const memoriesId = define(app, users, scopes, "memories", "T4", [
    rel("day", daysId, { required: false, onDelete: "null-and-tolerate" }),
    {
      type: "select",
      name: "kind",
      required: true,
      maxSelect: 1,
      values: ["photo", "voice", "note", "video"],
    },
    {
      type: "file",
      name: "media",
      required: false,
      maxSelect: 1,
      maxSize: 52428800,
      protected: true,
      mimeTypes: [
        "image/jpeg",
        "image/png",
        "image/webp",
        "audio/mpeg",
        "audio/mp4",
        "audio/wav",
        "video/mp4",
      ],
    },
    { type: "json", name: "coords", required: false },
    { type: "text", name: "captured_at", required: false, max: 40 },
    rel("device", devicesId, { required: false, onDelete: "null-and-tolerate" }),
    { type: "text", name: "ship_time", required: false, max: 40 },
    { type: "text", name: "caption", required: false, max: 500 },
  ])
  const memoriesCol = app.findCollectionByNameOrId("memories")
  memoriesCol.fields.add(new RelationField({
    name: "source_memory",
    collectionId: memoriesId,
    maxSelect: 1,
    required: false,
    cascadeDelete: false,
  }))
  app.save(memoriesCol)

  const albumsId = define(app, users, scopes, "albums", "T1", [
    { type: "text", name: "audience_label", required: true, max: 120 },
    { type: "json", name: "chapters", required: false },
  ])

  define(app, users, scopes, "album_media", "T1", [
    rel("album", albumsId, { required: true, onDelete: "cascade" }),
    rel("memory", memoriesId, { required: true, onDelete: "cascade" }),
  ])

  define(app, users, scopes, "share_proposals", "T4", [
    rel("memory", memoriesId, { required: true, onDelete: "block" }),
    rel("target_scope", scopes.id, { required: true, onDelete: "block" }),
    {
      type: "select",
      name: "status",
      required: true,
      maxSelect: 1,
      values: ["pending", "approved", "rejected", "revoked"],
    },
  ])

  define(app, users, scopes, "conflicts", "T6", [
    { type: "text", name: "entity_ref", required: true, max: 200 },
    { type: "text", name: "field", required: true, max: 80 },
    { type: "json", name: "versions", required: false },
    rel("participants", users.id, { maxSelect: 50, required: false, onDelete: "null-and-tolerate" }),
    { type: "json", name: "thread", required: false },
    { type: "text", name: "resolution", required: false, max: 200 },
  ])

  const segmentsCol = app.findCollectionByNameOrId("segments")
  define(app, users, scopes, "device_clocks", "T4", [
    rel("device", devicesId, { required: true, onDelete: "block" }),
    rel("segment", segmentsCol.id, { required: false, onDelete: "null-and-tolerate" }),
    { type: "number", name: "detected_offset", required: false },
    { type: "number", name: "confidence", required: false },
  ])

  // T5: unscoped reference data (no scope / created_by fields).
  const sourcesId = define(app, users, scopes, "sources", "T5", [
    { type: "text", name: "name", required: true, max: 200 },
    { type: "url", name: "url", required: false },
    {
      type: "select",
      name: "class",
      required: false,
      maxSelect: 1,
      values: ["official", "vendor", "derived", "manual"],
    },
    { type: "text", name: "license", required: true, max: 80 },
    { type: "url", name: "terms_url", required: true },
    { type: "bool", name: "may_store_raw", required: false },
    { type: "bool", name: "may_redistribute", required: false },
    { type: "text", name: "attribution", required: false, max: 500 },
    { type: "date", name: "fetched_on", required: true },
  ])

  const shipsId = define(app, users, scopes, "ships", "T5", [
    { type: "text", name: "code", required: true, max: 32 },
    { type: "text", name: "name", required: true, max: 120 },
  ], {
    indexes: ["CREATE UNIQUE INDEX idx_ships_code ON ships (code)"],
  })

  const decksId = define(app, users, scopes, "decks", "T5", [
    rel("ship", shipsId, { required: true, onDelete: "block" }),
    { type: "text", name: "code", required: true, max: 16 },
    { type: "text", name: "name", required: false, max: 80 },
  ], {
    indexes: ["CREATE UNIQUE INDEX idx_decks_ship_code ON decks (ship, code)"],
  })

  define(app, users, scopes, "cabins", "T5", [
    rel("deck", decksId, { required: true, onDelete: "block" }),
    { type: "text", name: "cabin_number", required: true, max: 16 },
  ], {
    indexes: ["CREATE UNIQUE INDEX idx_cabins_deck_number ON cabins (deck, cabin_number)"],
  })

  define(app, users, scopes, "claims", "T5", [
    { type: "text", name: "subject_ref", required: true, max: 200 },
    { type: "text", name: "key", required: true, max: 120 },
    { type: "json", name: "value", required: false },
    rel("source", sourcesId, { required: true, onDelete: "block" }),
    { type: "date", name: "observed_on", required: false },
    { type: "number", name: "confidence", required: false },
    { type: "text", name: "extractor_version", required: true, max: 40 },
    {
      type: "select",
      name: "status",
      required: true,
      maxSelect: 1,
      values: ["current", "superseded"],
    },
  ])

  define(app, users, scopes, "facts", "T5", [
    { type: "text", name: "subject_ref", required: true, max: 200 },
    { type: "text", name: "key", required: true, max: 120 },
    { type: "json", name: "value", required: false },
    rel("source", sourcesId, { required: false, maxSelect: 20, onDelete: "null-and-tolerate" }),
    { type: "date", name: "observed_on", required: false },
    { type: "number", name: "confidence", required: false },
    { type: "text", name: "rule_version", required: true, max: 40 },
    { type: "json", name: "derivation", required: false },
  ])

  define(app, users, scopes, "sync_log", "T4", [
    rel("device", devicesId, { required: false, onDelete: "null-and-tolerate" }),
    {
      type: "select",
      name: "status",
      required: true,
      maxSelect: 1,
      values: ["ok", "error", "partial"],
    },
    { type: "text", name: "detail", required: false, max: 1000 },
  ])
}, (app) => {
  const names = [
    "cabins", "claims", "decks", "ships",
    "sync_log", "facts", "sources", "device_clocks", "conflicts",
    "share_proposals", "album_media", "albums", "memories",
    "quota_targets", "attribute_packs", "outfits", "items",
    "cash_plans", "expenses", "tasks", "med_plans", "documents", "travelers",
    "activities", "occasions", "places", "days", "segments", "trips", "devices",
  ]
  for (let i = 0; i < names.length; i++) {
    try { app.delete(app.findCollectionByNameOrId(names[i])) } catch (e) {}
  }
  try {
    const scopes = app.findCollectionByNameOrId("scopes")
    scopes.fields.removeByName("trip")
    app.save(scopes)
  } catch (e) {}
})
