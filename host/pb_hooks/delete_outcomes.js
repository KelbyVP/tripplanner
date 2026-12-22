/// <reference path="../pb_data/types.d.ts" />
/**
 * The delete outcome of every relation (TDD step 1.3, gap C6).
 *
 * tdd-01-architecture.md 6.1: "One blanket `cascadeDelete` is the wrong repair
 * (D11). Every parent relation names one of cascade / block /
 * null-and-tolerate." Until this file existed the outcome was whatever the
 * relation's `required` flag happened to be, decided one migration at a time
 * and written down in a doc table that stopped at Brief 05. Twenty-nine of the
 * relations below post-date that table.
 *
 * THE MECHANISM IS THE SCHEMA, not a hook. PocketBase strips a deleted id from
 * every relation that references it, so:
 *
 *   block   -> `required: true` on a single relation. The row cannot become
 *              empty, so the parent delete fails with 400 and the child stays
 *              whole. This is the mechanism access-control-contract.md 7.6
 *              measured on 0.39.5 for `created_by`.
 *   cascade -> `cascadeDelete: true`. The child goes with the parent.
 *   null    -> `required: false`, `cascadeDelete: false`. The child outlives
 *              the parent and every reader tolerates an empty relation.
 *
 * DELETES ARE DISABLED (step 1.3). Every cascade row ships `enabled: false`,
 * which leaves `cascadeDelete` off, and a cascade relation is `required` too,
 * so the parent delete fails closed rather than removing rows nobody named.
 * Turning one on is step 1.15 and decision K4: run `host/tools/orphan-audit.mjs`,
 * then set `enabled: true` AND cite the audit in `enabledBy`. A cascade that
 * claims to be enabled without citing one fails the gate.
 *
 * `host/tests/schema/delete_outcomes.test.js` derives every relation field by
 * replaying the migrations and holds this table total in both directions, so a
 * relation added without an outcome is a red gate and not a silent default.
 */

var CASCADE = "cascade"
var BLOCK = "block"
var NULLABLE = "null"
var OUTCOMES = [CASCADE, BLOCK, NULLABLE]

/** A parent whose child has no meaning without it. Disabled until K4. */
function cascade(reason) {
  return { outcome: CASCADE, enabled: false, enabledBy: null, reason: reason }
}

/** Consent, identity, or an observation nobody can recompute. */
function block(reason) {
  return { outcome: BLOCK, enabled: true, enabledBy: null, reason: reason }
}

/** The child outlives the parent and readers accept an empty relation. */
function tolerate(reason) {
  return { outcome: NULLABLE, enabled: true, enabledBy: null, reason: reason }
}

/**
 * Every relation field in the schema, keyed `collection.field`.
 *
 * The first block is the table in tdd-01-architecture.md 6.1, verbatim in its
 * outcomes. The rest are the relations that table predates - the scope spine,
 * Briefs 07-14, and the collections step 1.6-1.20 add - each carrying its own
 * reason rather than inheriting one.
 */
var DELETE_OUTCOME = {
  // ---- The scope spine. Every scoped collection carries this pair. ----
  // A scope with rows in it cannot be deleted out from under them (I1: the
  // rows would lose the only thing that says who may read them).
  "*.scope": block("a scope cannot be deleted while rows still name it"),
  // access-control-contract.md 7.6 ruling 2, measured on 0.39.5: authorship
  // survives account deletion, because the account cannot be deleted while it
  // holds authorship.
  "*.created_by": block("authorship survives account deletion (contract 7.6)"),

  // ---- tdd-01-architecture.md 6.1, unchanged ----
  "devices.user": block("a device names its owner; revocation is a delete of the device"),
  "segments.trip": cascade("a segment has no meaning without its trip"),
  "days.trip": cascade("a day has no meaning without its trip"),
  "occasions.day": cascade("an occasion has no meaning without its day"),
  "activities.occasion": cascade("an activity has no meaning without its occasion"),
  "activities.place": tolerate("the activity text names the place; the row need not"),
  "travelers.user": block("identity: a traveler row is a person"),
  "documents.traveler": tolerate("a scanned passport outlives the traveler row"),
  "med_plans.traveler": block("medication is identity-bound and unrecomputable"),
  "expenses.trip": tolerate("an expense is money spent whether or not the trip row stays"),
  "expenses.day": tolerate("an expense keeps its own date"),
  "expenses.payer": tolerate("who paid is text on the row for the reader"),
  "cash_plans.trip": cascade("a cash plan is computed for one trip"),
  "items.traveler": tolerate("wardrobe outlives a traveler row"),
  "outfits.occasion": cascade("an outfit is chosen for one occasion"),
  "outfits.traveler": tolerate("the outfit keeps its items"),
  "outfits.items": tolerate("an outfit reads short rather than vanishing"),
  "quota_targets.pack": cascade("a quota belongs to one attribute pack"),
  "memories.day": tolerate("captured_at survives; the day row need not"),
  "memories.device": tolerate("the photo outlives the phone that took it"),
  "memories.source_memory": tolerate("a published copy outlives its original"),
  "album_media.album": cascade("a join row has no meaning without its album"),
  "album_media.memory": cascade("6.8.1: album_media.memory must cascade"),
  "share_proposals.memory": block("consent names one photo; a dangling proposal is unreadable"),
  "share_proposals.target_scope": block("consent names one destination scope"),
  "conflicts.participants": tolerate("a departed participant leaves the history readable"),
  "device_clocks.device": block("a measured offset belongs to one device and cannot be recomputed"),
  "device_clocks.segment": tolerate("the offset stands on its own"),
  "facts.source": tolerate("a fact keeps its value when a source row goes"),
  "sync_log.device": tolerate("the log line is the record"),

  // ---- Relations the 6.1 table predates ----
  "users.visible_peers": tolerate("a peer list shortens when an account goes"),
  "scopes.members": tolerate("contract 7.6: a membership-only account deletes cleanly"),
  "scopes.editors": tolerate("same as members"),
  "scopes.owners": tolerate("same as members"),
  "scopes.trip": tolerate("a personal scope outlives the trip it was cut for"),
  "tasks.traveler": tolerate("the task keeps concern_key and its own text"),
  "tasks.document": tolerate("the deadline is on the task, not the document"),
  "tasks.trip": tolerate("a watch task has no trip at all"),
  "push_tokens.user": block("a token names the person it notifies"),
  // Step 1.10 makes this optional: 6.9.6 gives notice_log a conflict subject
  // as well as a task one, so a task cannot be required.
  "notice_log.task": tolerate("a delivery attempt is a record of what happened"),
  "notice_log.push_token": tolerate("the attempt outlives the registration"),
  "notice_log.conflict": tolerate("6.9.6: a notice may name a conflict instead of a task"),
  "packing_plans.trip": cascade("a plan is computed for one trip"),
  "packing_plans.traveler": cascade("a plan is computed for one traveler"),
  "artworks.source_media": tolerate("input_sha256 keeps the provenance the ids would lose"),
  "captions.trip": cascade("a caption is written for one trip"),
  "walks.trip": cascade("walk minutes are measured for one trip"),
  "checkins.trip": cascade("a check-in is a moment on one trip"),
  "checkins.day": tolerate("the check-in keeps its own created stamp"),
  "trip_items.trip": cascade("a booking row has no meaning without its trip"),
  "asset_workers.user": block("the worker list names one account; dropping it would leave a password with no rule"),
  "asset_workers.scope": tolerate("an unassigned worker holds no scope and fails closed"),

  // ---- Collections steps 1.6-1.20 add ----
  "invites.user": block("an invite names the person it admits"),
  "invites.home_scope": block("the invite records what the owner granted at mint"),
  "published_media.source_memory": tolerate("6.8.2: revoking deletes the copy, never the original"),
  "published_media.day": tolerate("the copy keeps captured_at"),
  "album_exclusions.album": cascade("an exclusion has no meaning without its album"),
  "album_exclusions.memory": cascade("an exclusion names one photo"),
  "claims.source": block("a claim without its source cannot be weighed (6.3b)"),
  "cabins.ship": cascade("a cabin has no meaning without its ship"),
  "decks.ship": cascade("a deck has no meaning without its ship"),
  "cabins.deck": tolerate("a cabin number stands without a deck row"),

  // ---- Brief 20 In Town (022) ----
  "intown_options.window": cascade("an option has no meaning without its voting window"),
  "intown_votes.window": cascade("a vote has no meaning without its voting window"),
  "intown_itineraries.window": cascade("an itinerary has no meaning without its voting window"),
}

/** The wildcard keys, which apply to every collection carrying that field. */
var WILDCARD_FIELDS = ["scope", "created_by"]

/**
 * The entry for `collection.field`, or null.
 * `scope` and `created_by` resolve through the wildcard, because `define()`
 * writes the same pair on every scoped collection and 35 identical rows would
 * be 35 chances to disagree.
 */
function outcomeFor(collection, field) {
  var exact = DELETE_OUTCOME[collection + "." + field]
  if (exact) return exact
  if (WILDCARD_FIELDS.indexOf(field) >= 0) {
    return DELETE_OUTCOME["*." + field] || null
  }
  return null
}

/**
 * The two field flags an outcome demands.
 *
 * A cascade relation is `required` as well: the child has no meaning without
 * the parent, so an empty relation is not a state the child may reach. While
 * the cascade is disabled that `required` is what fails the parent delete.
 */
function fieldShapeFor(entry) {
  if (!entry) throw new Error("delete_outcomes: no entry")
  if (entry.outcome === CASCADE) {
    return { required: true, cascadeDelete: !!entry.enabled }
  }
  if (entry.outcome === BLOCK) return { required: true, cascadeDelete: false }
  if (entry.outcome === NULLABLE) return { required: false, cascadeDelete: false }
  throw new Error(
    "delete_outcomes: unknown outcome '" +
      entry.outcome +
      "'; known outcomes: " +
      OUTCOMES.join(", ")
  )
}

/**
 * Every table entry that is malformed, as sentences. Empty is the pass.
 * Read by the gate and by `assertTable()` so a bad row cannot boot.
 */
function tableFaults() {
  var faults = []
  var keys = Object.keys(DELETE_OUTCOME)
  for (var i = 0; i < keys.length; i++) {
    var key = keys[i]
    var entry = DELETE_OUTCOME[key]
    if (OUTCOMES.indexOf(entry.outcome) < 0) {
      faults.push(key + ": unknown outcome '" + entry.outcome + "'")
      continue
    }
    if (!entry.reason) faults.push(key + ": no reason")
    if (entry.outcome === CASCADE && entry.enabled && !entry.enabledBy) {
      faults.push(
        key +
          ": cascade is enabled with no cited orphan audit (step 1.15, K4). " +
          "Run host/tools/orphan-audit.mjs and name its report in enabledBy."
      )
    }
    if (entry.outcome !== CASCADE && entry.enabledBy) {
      faults.push(key + ": enabledBy is for a cascade, and this row is " + entry.outcome)
    }
  }
  return faults
}

/** Throw on a malformed table. Called at boot, before any write is admitted. */
function assertTable() {
  var faults = tableFaults()
  if (faults.length) {
    throw new Error("delete_outcomes table is malformed: " + faults.join("; "))
  }
}

/**
 * Apply the table to one live collection's relation fields.
 *
 * The migration calls this rather than writing `required` and `cascadeDelete`
 * by hand, so the table is the author of both flags on every relation and a
 * later edit here is a schema change rather than a comment.
 *
 * It walks the TABLE's rows for this collection rather than the collection's
 * own field list, because the live `FieldsList` offers no enumeration a hook
 * may rely on - only `getByName` and the mutators.
 *
 * @returns {string[]} names of the fields this call changed
 */
function applyToCollection(collection) {
  var rules = require("./collection_rules.js")
  var name = String(collection.name)
  var prefix = name + "."
  var keys = []
  var i
  var all = Object.keys(DELETE_OUTCOME)
  for (i = 0; i < all.length; i++) {
    if (all[i].indexOf(prefix) === 0) keys.push(all[i].slice(prefix.length))
  }
  for (i = 0; i < WILDCARD_FIELDS.length; i++) keys.push(WILDCARD_FIELDS[i])

  var changed = []
  for (i = 0; i < keys.length; i++) {
    var field = fieldOrNull(collection, keys[i])
    // A table row naming a field this collection does not have is not an error
    // here: `*.scope` is asked of every collection and `sources` has none.
    // Totality in both directions is the gate's job
    // (host/tests/schema/delete_outcomes.test.js), which derives the relation
    // set by replaying the migrations rather than reading one live collection.
    if (!field || rules.fieldType(field) !== "relation") continue
    var shape = fieldShapeFor(outcomeFor(name, keys[i]))
    if (
      !!field.required === shape.required &&
      !!field.cascadeDelete === shape.cascadeDelete
    ) {
      continue
    }
    rules.patchRelation(collection, keys[i], {
      required: shape.required,
      cascadeDelete: shape.cascadeDelete,
    })
    changed.push(keys[i])
  }
  return changed
}

/** The named field, or null. `getByName` throws rather than answering null. */
function fieldOrNull(collection, name) {
  try {
    return collection.fields.getByName(name) || null
  } catch (err) {
    return null
  }
}

module.exports = {
  CASCADE: CASCADE,
  BLOCK: BLOCK,
  NULLABLE: NULLABLE,
  OUTCOMES: OUTCOMES,
  DELETE_OUTCOME: DELETE_OUTCOME,
  WILDCARD_FIELDS: WILDCARD_FIELDS,
  outcomeFor: outcomeFor,
  fieldShapeFor: fieldShapeFor,
  tableFaults: tableFaults,
  assertTable: assertTable,
  applyToCollection: applyToCollection,
  fieldOrNull: fieldOrNull,
}
