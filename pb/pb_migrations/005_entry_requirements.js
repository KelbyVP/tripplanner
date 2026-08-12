/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 03 PR2: entry fields on travelers, documents, tasks.
 * Mutates tasks.source values to include "entry"; adds authority/pack_version/detail.
 * Down refuses while any task has source = "entry".
 */
migrate((app) => {
  const travelers = app.findCollectionByNameOrId("travelers")
  // ISO 3166-1 alpha-2 (e.g. US not USA). max 2 enforces length; entry_rules_lib
  // normalizeNationality maps common aliases (USA->US) at read/eval time.
  travelers.fields.add(new TextField({
    name: "nationality",
    required: false,
    max: 2,
  }))
  app.save(travelers)

  const documents = app.findCollectionByNameOrId("documents")
  documents.fields.add(new DateField({
    name: "issued_on",
    required: false,
  }))
  documents.fields.add(new TextField({
    name: "issuing_country",
    required: false,
    max: 2,
  }))
  app.save(documents)

  const tasks = app.findCollectionByNameOrId("tasks")
  let sourceField = null
  try {
    sourceField = tasks.fields.getByName("source")
  } catch (e) {
    sourceField = null
  }
  if (!sourceField) {
    const fields = tasks.fields
    const len = typeof fields.length === "number" ? fields.length : 0
    for (let i = 0; i < len; i++) {
      const f = fields[i] || (fields.get ? fields.get(i) : null)
      if (f && f.name === "source") {
        sourceField = f
        break
      }
    }
  }
  if (!sourceField) {
    throw new Error("005_entry_requirements: tasks.source SelectField not found")
  }
  sourceField.values = ["trip", "watch", "entry"]

  tasks.fields.add(new SelectField({
    name: "authority",
    required: false,
    maxSelect: 1,
    values: ["check", "likely", "unknown"],
  }))
  tasks.fields.add(new TextField({
    name: "pack_version",
    required: false,
    max: 32,
  }))
  tasks.fields.add(new TextField({
    name: "detail",
    required: false,
    max: 1000,
  }))
  app.save(tasks)
}, (app) => {
  const entryTasks = app.findRecordsByFilter(
    "tasks",
    "source = 'entry'",
    "",
    1,
    0,
  )
  if (entryTasks && entryTasks.length > 0) {
    throw new Error(
      "cannot down 005_entry_requirements: tasks with source=entry still exist",
    )
  }

  const tasks = app.findCollectionByNameOrId("tasks")
  let sourceField = null
  try {
    sourceField = tasks.fields.getByName("source")
  } catch (e) {
    sourceField = null
  }
  if (!sourceField) {
    const fields = tasks.fields
    const len = typeof fields.length === "number" ? fields.length : 0
    for (let i = 0; i < len; i++) {
      const f = fields[i] || (fields.get ? fields.get(i) : null)
      if (f && f.name === "source") {
        sourceField = f
        break
      }
    }
  }
  if (sourceField) {
    sourceField.values = ["trip", "watch"]
  }
  try { tasks.fields.removeByName("authority") } catch (e) {}
  try { tasks.fields.removeByName("pack_version") } catch (e) {}
  try { tasks.fields.removeByName("detail") } catch (e) {}
  app.save(tasks)

  const travelers = app.findCollectionByNameOrId("travelers")
  try { travelers.fields.removeByName("nationality") } catch (e) {}
  app.save(travelers)

  const documents = app.findCollectionByNameOrId("documents")
  try { documents.fields.removeByName("issued_on") } catch (e) {}
  try { documents.fields.removeByName("issuing_country") } catch (e) {}
  app.save(documents)
})
