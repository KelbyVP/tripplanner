/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 15 K35: enroll a face once, globally, on `users`.
 *
 * Number is 017 because 015_walks.js and 016_checkins.js shipped walks and
 * checkins after the brief froze 015.
 *
 * Three fields, nothing else. No new collection, no autodate pair (users
 * already has one; a hand-written pair is the caption defect), no catalog
 * row, no hook. The collection is resolved BY NAME and each field appended
 * with `fields.add`, never a generated `pbc_` id and never a positional
 * `addAt` (A.4).
 *
 * Keep five vectors on `face_signature`. Do not average them. The 4 KB
 * ceiling is the field's `maxSize`. `enrollment_photos` is five image files.
 */
migrate((app) => {
  const users = app.findCollectionByNameOrId("users")
  users.fields.add(new FileField({
    name: "enrollment_photos",
    required: false,
    maxSelect: 5,
    mimeTypes: ["image/jpeg", "image/png", "image/webp", "image/gif"],
  }))
  users.fields.add(new JSONField({
    name: "face_signature",
    required: false,
    maxSize: 4096,
  }))
  users.fields.add(new TextField({
    name: "face_signature_model",
    required: false,
    max: 160,
  }))
  app.save(users)
}, (app) => {
  const users = app.findCollectionByNameOrId("users")
  try {
    users.fields.removeByName("enrollment_photos")
  } catch (e) {}
  try {
    users.fields.removeByName("face_signature")
  } catch (e) {}
  try {
    users.fields.removeByName("face_signature_model")
  } catch (e) {}
  app.save(users)
})
