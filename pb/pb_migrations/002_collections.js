/// <reference path="../pb_data/types.d.ts" />
/**
 * All non-spine collections from one catalog + rule templates.
 *
 * PB 0.39 multi-relation rules use `.id ?=` (see 001 header note).
 * Templates match access-control-contract.md §4 (T1–T5).
 */
migrate((app) => {
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")

  // ---- Rule templates (single definition) ----
  // Contract prose uses `members ?=`; PB 0.39 requires `members.id ?=`.
  const AUTH = '@request.auth.id != ""'
  const SM = "scope.members.id ?= @request.auth.id"
  const SE = "scope.editors.id ?= @request.auth.id"
  const SO = "scope.owners.id ?= @request.auth.id"
  const BY = "created_by = @request.auth.id"

  const RULES = {
    T1: {
      listRule: AUTH + " && " + SM,
      viewRule: AUTH + " && " + SM,
      createRule: AUTH + " && " + SE,
      updateRule: AUTH + " && " + SE,
      deleteRule: AUTH + " && " + SE,
    },
    T2: {
      listRule: AUTH + " && " + SM,
      viewRule: AUTH + " && " + SM,
      createRule: AUTH + " && " + SM,
      updateRule: AUTH + " && " + SM + " && " + BY,
      deleteRule: AUTH + " && " + SM + " && " + BY,
    },
    T3: {
      listRule: AUTH + " && " + SM,
      viewRule: AUTH + " && " + SM,
      createRule: AUTH + " && " + SO,
      updateRule: AUTH + " && " + SO,
      deleteRule: AUTH + " && " + SO,
    },
    T4: {
      listRule: AUTH + " && " + BY,
      viewRule: AUTH + " && " + BY,
      createRule: AUTH + " && " + SM,
      updateRule: AUTH + " && " + BY,
      deleteRule: AUTH + " && " + BY,
    },
    T5: {
      listRule: null,
      viewRule: null,
      createRule: null,
      updateRule: null,
      deleteRule: null,
    },
  }

  function rel(name, collectionId, opts) {
    opts = opts || {}
    return {
      type: "relation",
      name: name,
      collectionId: collectionId,
      maxSelect: opts.maxSelect != null ? opts.maxSelect : 1,
      required: !!opts.required,
    }
  }

  /**
   * @param {string} name
   * @param {string} template T1–T5
   * @param {object[]} extraFields
   * @param {{ scoped?: boolean }} opts  scoped:false = no scope/created_by (T5 reference data)
   */
  function define(name, template, extraFields, opts) {
    opts = opts || {}
    const rules = RULES[template]
    if (!rules) throw new Error("unknown template " + template + " for " + name)
    // Default: T5 is unscoped; all others carry scope + created_by.
    const scoped = opts.scoped != null ? !!opts.scoped : template !== "T5"
    const baseFields = scoped
      ? [
          rel("scope", scopes.id, { required: true }),
          rel("created_by", users.id, { required: true }),
        ]
      : []
    const allFields = baseFields.concat(extraFields || [])

    // A collection may already exist if an earlier revision of these migrations
    // created it under a different file number (devices moved from 001 to 002).
    //
    // Do NOT adopt it. Adoption looks helpful and is not: this migration's down
    // step deletes every collection it names, so an adopted collection and its
    // rows would be dropped by a `migrate down` that never created them. An
    // adopted collection also keeps fields the current catalog no longer
    // defines, and that recovery path is untestable from the gate, which builds
    // a fresh data dir on every run. Fail with the remedy instead.
    let existing = null
    try {
      existing = app.findCollectionByNameOrId(name)
    } catch (err) {
      existing = null
    }
    if (existing) {
      throw new Error(
        "collection '" +
          name +
          "' already exists, so this data dir was built by an earlier revision " +
          "of these migrations. Delete pb_data and re-run, or migrate down " +
          "before applying 002. This migration will not adopt a collection it " +
          "did not create, because its down step would then delete it."
      )
    }

    const collection = new Collection({
      type: "base",
      name: name,
      listRule: rules.listRule,
      viewRule: rules.viewRule,
      createRule: rules.createRule,
      updateRule: rules.updateRule,
      deleteRule: rules.deleteRule,
      fields: allFields,
    })

    app.save(collection)
    return collection.id
  }

  // ---- Catalog (order respects relations) ----

  // devices first so later T4 rows can relate to them (uses RULES, not hand-built).
  const devicesId = define("devices", "T4", [
    rel("user", users.id, { required: true }),
    { type: "text", name: "label", required: false, max: 120 },
    {
      type: "select",
      name: "platform",
      required: false,
      maxSelect: 1,
      values: ["android", "desktop", "camera", "other"],
    },
  ])

  const tripsId = define("trips", "T1", [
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
  }))
  app.save(scopes)

  define("segments", "T1", [
    rel("trip", tripsId, { required: true }),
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

  const daysId = define("days", "T1", [
    rel("trip", tripsId, { required: true }),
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

  const placesId = define("places", "T5", [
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
  ], { scoped: false })

  const occasionsId = define("occasions", "T1", [
    rel("day", daysId, { required: true }),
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

  define("activities", "T1", [
    rel("occasion", occasionsId, { required: true }),
    rel("place", placesId, { required: false }),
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

  const travelersId = define("travelers", "T1", [
    rel("user", users.id, { required: true }),
    { type: "json", name: "sizes", required: false },
    { type: "json", name: "preferences", required: false },
    { type: "json", name: "dietary", required: false },
    { type: "json", name: "loyalty", required: false },
  ])

  define("documents", "T2", [
    rel("traveler", travelersId, { required: false }),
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

  define("med_plans", "T2", [
    rel("traveler", travelersId, { required: true }),
    { type: "text", name: "drug", required: true, max: 200 },
    { type: "text", name: "form", required: false, max: 80 },
    { type: "json", name: "schedule", required: false },
    { type: "text", name: "storage", required: false, max: 120 },
    { type: "json", name: "customs_flags", required: false },
  ])

  define("tasks", "T1", [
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

  define("expenses", "T2", [
    rel("trip", tripsId, { required: false }),
    rel("day", daysId, { required: false }),
    { type: "number", name: "amount", required: true },
    { type: "text", name: "currency", required: true, max: 8 },
    rel("payer", users.id, { required: false }),
    { type: "text", name: "split_rule", required: false, max: 120 },
    { type: "text", name: "note", required: false, max: 400 },
  ])

  define("cash_plans", "T1", [
    rel("trip", tripsId, { required: true }),
    { type: "text", name: "country", required: true, max: 80 },
    { type: "text", name: "currency", required: true, max: 8 },
    { type: "number", name: "amount", required: true },
    { type: "json", name: "denominations", required: false },
    { type: "json", name: "reasons", required: false },
  ])

  const itemsId = define("items", "T1", [
    rel("traveler", travelersId, { required: false }),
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

  define("outfits", "T1", [
    rel("occasion", occasionsId, { required: true }),
    rel("traveler", travelersId, { required: false }),
    rel("items", itemsId, { maxSelect: 50, required: false }),
    { type: "number", name: "score", required: false },
  ])

  const packsId = define("attribute_packs", "T3", [
    { type: "text", name: "name", required: true, max: 120 },
    { type: "json", name: "rules", required: false },
  ])

  define("quota_targets", "T3", [
    rel("pack", packsId, { required: true }),
    { type: "text", name: "key", required: true, max: 80 },
    { type: "number", name: "target", required: true },
  ])

  // memories: create then add self-relation source_memory
  const memoriesId = define("memories", "T4", [
    rel("day", daysId, { required: false }),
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
    rel("device", devicesId, { required: false }),
    { type: "text", name: "ship_time", required: false, max: 40 },
    { type: "text", name: "caption", required: false, max: 500 },
  ])
  const memoriesCol = app.findCollectionByNameOrId("memories")
  memoriesCol.fields.add(new RelationField({
    name: "source_memory",
    collectionId: memoriesId,
    maxSelect: 1,
    required: false,
  }))
  app.save(memoriesCol)

  const albumsId = define("albums", "T1", [
    { type: "text", name: "audience_label", required: true, max: 120 },
    { type: "json", name: "chapters", required: false },
  ])

  define("album_media", "T1", [
    rel("album", albumsId, { required: true }),
    rel("memory", memoriesId, { required: true }),
  ])

  define("share_proposals", "T4", [
    rel("memory", memoriesId, { required: true }),
    rel("target_scope", scopes.id, { required: true }),
    {
      type: "select",
      name: "status",
      required: true,
      maxSelect: 1,
      values: ["pending", "approved", "rejected", "revoked"],
    },
  ])

  define("conflicts", "T1", [
    { type: "text", name: "entity_ref", required: true, max: 200 },
    { type: "text", name: "field", required: true, max: 80 },
    { type: "json", name: "versions", required: false },
    rel("participants", users.id, { maxSelect: 50, required: false }),
    { type: "json", name: "thread", required: false },
    { type: "text", name: "resolution", required: false, max: 200 },
  ])

  const segmentsCol = app.findCollectionByNameOrId("segments")
  define("device_clocks", "T4", [
    rel("device", devicesId, { required: true }),
    rel("segment", segmentsCol.id, { required: false }),
    { type: "number", name: "detected_offset", required: false },
    { type: "number", name: "confidence", required: false },
  ])

  // T5: unscoped reference data (no scope / created_by fields).
  const sourcesId = define("sources", "T5", [
    { type: "text", name: "name", required: true, max: 200 },
    { type: "url", name: "url", required: false },
    {
      type: "select",
      name: "class",
      required: false,
      maxSelect: 1,
      values: ["official", "vendor", "derived", "manual"],
    },
  ], { scoped: false })

  define("facts", "T5", [
    { type: "text", name: "subject_ref", required: true, max: 200 },
    { type: "text", name: "key", required: true, max: 120 },
    { type: "json", name: "value", required: false },
    rel("source", sourcesId, { required: false }),
    { type: "date", name: "observed_on", required: false },
    { type: "number", name: "confidence", required: false },
  ], { scoped: false })

  define("sync_log", "T4", [
    rel("device", devicesId, { required: false }),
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
