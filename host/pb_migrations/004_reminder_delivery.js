/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 02 fix: delivery backoff field last_sent_at on tasks.
 */
migrate((app) => {
  const tasks = app.findCollectionByNameOrId("tasks")
  tasks.fields.add(new DateField({
    name: "last_sent_at",
    required: false,
  }))
  app.save(tasks)
}, (app) => {
  const tasks = app.findCollectionByNameOrId("tasks")
  try { tasks.fields.removeByName("last_sent_at") } catch (e) {}
  app.save(tasks)
})
