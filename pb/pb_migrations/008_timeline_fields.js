/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 05: occasions.label + activities.name only.
 * No activities.currency. No days.segment.
 */
migrate((app) => {
  const occasions = app.findCollectionByNameOrId("occasions")
  occasions.fields.add(new TextField({
    name: "label",
    required: false,
    max: 120,
  }))
  app.save(occasions)

  const activities = app.findCollectionByNameOrId("activities")
  activities.fields.add(new TextField({
    name: "name",
    required: false,
    max: 120,
  }))
  app.save(activities)
}, (app) => {
  const occasions = app.findCollectionByNameOrId("occasions")
  try {
    occasions.fields.removeByName("label")
  } catch (e) {}
  app.save(occasions)

  const activities = app.findCollectionByNameOrId("activities")
  try {
    activities.fields.removeByName("name")
  } catch (e) {}
  app.save(activities)
})
