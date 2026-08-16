/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 15 K35: enrollment fields on users.
 * No new collection. No AFTER_WRITE. No hook.
 */
migrate((app) => {
  const users = app.findCollectionByNameOrId("users")

  users.fields.add(new FileField({
    name: "enrollment_photos",
    required: false,
    maxSelect: 5,
    maxSize: 5242880,
    mimeTypes: ["image/jpeg", "image/png", "image/webp"],
    protected: true,
  }))
  users.fields.add(new JSONField({
    name: "face_signature",
    required: false,
    maxSize: 4096,
  }))
  users.fields.add(new TextField({
    name: "face_signature_model",
    required: false,
  }))

  app.save(users)
}, (app) => {
  const users = app.findCollectionByNameOrId("users")
  try { users.fields.removeByName("enrollment_photos") } catch (e) {}
  try { users.fields.removeByName("face_signature") } catch (e) {}
  try { users.fields.removeByName("face_signature_model") } catch (e) {}
  app.save(users)
})
