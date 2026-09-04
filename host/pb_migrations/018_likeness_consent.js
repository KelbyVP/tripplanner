/// <reference path="../pb_data/types.d.ts" />
/**
 * TDD step 2.9, gap C29: likeness consent and input provenance.
 *
 * The try-on descriptor (tdd-01-architecture 6.3) generates an image OF A
 * PERSON from photographs of that person. Before this migration there was
 * nowhere to record that the person had agreed, and nowhere to record what the
 * image had been made from - so a try-on could be requested for a traveller
 * who had declined, and afterwards nobody could say what it was derived from.
 *
 * This is the control CLAUDE.md agreement 5 admits: it stops a MISTAKE by one
 * of four named people, not an attacker, and `docs/product-spec.md` calls the
 * cost of that mistake permanent.
 *
 * FOUR COLUMNS, ALL OPTIONAL.
 *
 *   travelers.likeness_consent      the decision
 *   travelers.likeness_consent_on   the date it was taken. A bare boolean with
 *                                   no record of WHEN is not a consent record,
 *                                   and consent that cannot be dated cannot be
 *                                   reviewed or withdrawn with any confidence.
 *   artworks.source_media           the memories rows the image was made from
 *   artworks.input_sha256           a hash over those input bytes
 *
 * Optional on purpose. `host/pb_hooks/likeness_lib.js` is the SINGLE author of
 * the 400 - the shape Brief 12 K19 established, so one rule owns one message -
 * and a required column here would instead produce PocketBase's own error on
 * every ordinary day postcard, which names no traveller and has no input.
 *
 * ABSENT IS NOT YES. `likeness_consent` reads false on every row that predates
 * the question, which is exactly the answer those rows should give.
 *
 * Numbering: 017 is Brief 15's face enrollment, in the tree and not yet applied
 * to production. This is 018 and is also tree-only.
 *
 * Collections are resolved BY NAME and each field appended with `fields.add`,
 * never a generated `pbc_` id and never a positional `addAt` (A.4). No autodate
 * pair is written here: `define()` owns that, and a hand-written one is what
 * produced the caption republish defect.
 */
migrate((app) => {
  const travelers = app.findCollectionByNameOrId("travelers")
  travelers.fields.add(new BoolField({
    name: "likeness_consent",
    required: false,
  }))
  travelers.fields.add(new TextField({
    name: "likeness_consent_on",
    required: false,
    max: 40,
  }))
  app.save(travelers)

  const memories = app.findCollectionByNameOrId("memories")
  const artworks = app.findCollectionByNameOrId("artworks")
  artworks.fields.add(new RelationField({
    name: "source_media",
    collectionId: memories.id,
    // A try-on is built from several photographs of one person, so this is a
    // list. The ceiling matches the five enrollment photos 017 allows plus
    // room for the garment itself.
    maxSelect: 8,
    required: false,
  }))
  artworks.fields.add(new TextField({
    name: "input_sha256",
    required: false,
    max: 64,
  }))
  app.save(artworks)
}, (app) => {
  const travelers = app.findCollectionByNameOrId("travelers")
  try {
    travelers.fields.removeByName("likeness_consent")
  } catch (e) {}
  try {
    travelers.fields.removeByName("likeness_consent_on")
  } catch (e) {}
  app.save(travelers)

  const artworks = app.findCollectionByNameOrId("artworks")
  try {
    artworks.fields.removeByName("source_media")
  } catch (e) {}
  try {
    artworks.fields.removeByName("input_sha256")
  } catch (e) {}
  app.save(artworks)
})
