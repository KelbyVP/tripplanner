/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 11: optional occasions.eyebrow and occasions.detail.
 * Idempotent add-if-missing. T1 unchanged. Collection count unchanged.
 */
migrate((app) => {
  const occasions = app.findCollectionByNameOrId("occasions")
  function addText(name, max) {
    var existing = null
    try { existing = occasions.fields.getByName(name) } catch (e) { existing = null }
    if (existing) return
    occasions.fields.add(new TextField({ name: name, required: false, max: max }))
  }
  addText("eyebrow", 80)
  addText("detail", 500)
  app.save(occasions)
}, (app) => {
  const occasions = app.findCollectionByNameOrId("occasions")
  try { occasions.fields.removeByName("eyebrow") } catch (e) {}
  try { occasions.fields.removeByName("detail") } catch (e) {}
  app.save(occasions)
})
