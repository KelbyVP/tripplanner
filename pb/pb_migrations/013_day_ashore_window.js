/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 12 K16: the seven `days` call-time columns.
 *
 * A day row could say where the ship is and when its clock runs, but not when
 * a guest may leave it or when they must be back. The ashore window had
 * nowhere to come from, so the only "ashore 8:00 - 4:30" in the product was a
 * literal in one design fixture. These seven columns are where that line comes
 * from, and nothing else moves: no new collection, no new access template, no
 * `define()` call, no index (K16). Collection count unchanged, migration
 * count +1.
 *
 * Every column is OPTIONAL. K19 lets an editor save one bound and come back for
 * the other, and refuses to require a pair on `kind=port`; the client is what
 * hides an incomplete row (K5/K6). A sea day writes empty string / false / 0.
 *
 * FIELD SHAPE. The three clocks are text like `occasions.start`
 * (002_collections.js:104) with the same `max: 32`, and the three durations
 * carry no `min` like `ship_time_offset_min` (002_collections.js:79). Shape
 * validation lives in `ashore_lib.validateDayAshore`, reached by the
 * `assertDayAshore` AFTER_WRITE check (K17), NOT in the field. A schema `min`
 * would answer a negative duration with PocketBase's own message instead of the
 * check's, which is one rule split across two enforcers with two messages.
 *
 * NAMES ARE LOCKED (K10). `all_aboard`, never `allAboard`; `gangway_queue_min`
 * is the only gangway-queue column, never `queue_min`. Brief 13 maps any draft
 * `queue_min` onto this name rather than adding a sibling.
 *
 * `ship_time_offset_min` is NOT one of the seven. It is a pre-existing eighth
 * column (002_collections.js:79) that Brief 10 persists; Brief 12 owns only its
 * seeded values (K13). This migration must not touch it.
 *
 * Numbering: Phase 1 step 1.2 holds 012 and Brief 11 took 014.
 *
 * The collection is resolved BY NAME and each field appended with `fields.add`,
 * never a generated `pbc_` id and never a positional `addAt` (A.4). No autodate
 * field is written here: `define()` owns the created/updated pair, and a
 * hand-written one is what produced the caption republish defect.
 *
 * `008_timeline_fields.js` refused `days.segment` (Brief 05 K9) and this
 * migration still does not add it.
 */
migrate((app) => {
  const days = app.findCollectionByNameOrId("days")
  days.fields.add(new TextField({
    name: "arrival",
    required: false,
    max: 32,
  }))
  days.fields.add(new TextField({
    name: "gangway_open",
    required: false,
    max: 32,
  }))
  days.fields.add(new TextField({
    name: "all_aboard",
    required: false,
    max: 32,
  }))
  days.fields.add(new BoolField({
    name: "tender",
    required: false,
  }))
  days.fields.add(new NumberField({
    name: "tender_out_min",
    required: false,
  }))
  days.fields.add(new NumberField({
    name: "tender_back_min",
    required: false,
  }))
  days.fields.add(new NumberField({
    name: "gangway_queue_min",
    required: false,
  }))
  app.save(days)
}, (app) => {
  const days = app.findCollectionByNameOrId("days")
  // Per field, in try/catch: a partially applied UP must still roll back, and
  // the eighth column is never in this list.
  const names = [
    "arrival",
    "gangway_open",
    "all_aboard",
    "tender",
    "tender_out_min",
    "tender_back_min",
    "gangway_queue_min",
  ]
  for (let i = 0; i < names.length; i++) {
    try {
      days.fields.removeByName(names[i])
    } catch (e) {}
  }
  app.save(days)
})
