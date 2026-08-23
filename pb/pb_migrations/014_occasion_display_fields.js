/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 11 K9: the two occasion display columns.
 *
 * The diary maps a live occasion row onto the same struct the design fixture
 * fills, and K10 forbids the mapper from substituting a constant for any display
 * field. `eyebrow` and `detail` had nowhere to come from, so the live list was
 * strictly poorer than the fixture list and the swap deleted product content.
 * These are the two columns that close that gap - and nothing else moves.
 *
 * Both are OPTIONAL text. The curator fills them on the live instance; the seed
 * writes them empty and agents author neither (K6). `note` stays `dress_code`
 * and `critical` stays derived, so this migration adds no third column.
 *
 * Numbering: Phase 1 step 1.2 holds 012 and Brief 12 holds 013.
 *
 * Maxima. `eyebrow` is a kicker above the title - one short line, so 60, under
 * `label`'s 120. `detail` is the sheet body, a sentence or three, so 400: the
 * longest authored fixture detail is about 100 characters.
 *
 * The collection is resolved BY NAME and each field appended with `fields.add`,
 * never a generated `pbc_` id and never a positional `addAt` (A.4). No autodate
 * field is written here: `define()` owns the created/updated pair, and a
 * hand-written one is what produced the caption republish defect.
 */
migrate((app) => {
  const occasions = app.findCollectionByNameOrId("occasions")
  occasions.fields.add(new TextField({
    name: "eyebrow",
    required: false,
    max: 60,
  }))
  occasions.fields.add(new TextField({
    name: "detail",
    required: false,
    max: 400,
  }))
  app.save(occasions)
}, (app) => {
  const occasions = app.findCollectionByNameOrId("occasions")
  try {
    occasions.fields.removeByName("eyebrow")
  } catch (e) {}
  try {
    occasions.fields.removeByName("detail")
  } catch (e) {}
  app.save(occasions)
})
