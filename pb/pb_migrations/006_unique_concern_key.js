/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 03: unique concern_key for engine upsert idempotency.
 * Replaces non-unique idx_tasks_concern with a PARTIAL unique index so
 * fixture/manual tasks with empty concern_key remain allowed (multiple "").
 * Up refuses when duplicate non-empty concern_key values exist.
 * Down restores non-unique index.
 */
migrate((app) => {
  const tasks = app.findCollectionByNameOrId("tasks")
  const seen = {}
  const dupes = []
  const pageSize = 200
  let offset = 0
  let usedFallback = false

  // Paginate duplicate scan until exhausted (do not rely on a single 5000 cap).
  for (;;) {
    let page = []
    try {
      page = app.findRecordsByFilter("tasks", "id != ''", "", pageSize, offset)
    } catch (e) {
      page = null
    }
    if (!page) {
      if (offset === 0 && !usedFallback) {
        usedFallback = true
        try {
          page = app.findAllRecords("tasks")
        } catch (e2) {
          page = []
        }
      } else {
        page = []
      }
    }
    if (!page || page.length === 0) break

    for (let i = 0; i < page.length; i++) {
      const k = String(page[i].get("concern_key") || "")
      if (!k) continue
      if (seen[k]) {
        if (dupes.indexOf(k) < 0) dupes.push(k)
      } else {
        seen[k] = true
      }
    }

    if (usedFallback || page.length < pageSize) break
    offset += pageSize
  }

  if (dupes.length > 0) {
    throw new Error(
      "006_unique_concern_key: duplicate concern_key values exist (" +
        dupes.slice(0, 5).join(", ") +
        "). Collapse duplicates before applying UNIQUE index."
    )
  }

  const indexes = tasks.indexes || []
  const next = []
  for (let j = 0; j < indexes.length; j++) {
    const idx = String(indexes[j])
    if (/idx_tasks_concern/i.test(idx)) continue
    next.push(indexes[j])
  }
  // Partial unique: empty concern_key rows (manual/fixture) may repeat.
  next.push(
    "CREATE UNIQUE INDEX idx_tasks_concern ON tasks (concern_key) WHERE concern_key != ''"
  )
  tasks.indexes = next
  app.save(tasks)
}, (app) => {
  const tasks = app.findCollectionByNameOrId("tasks")
  const indexes = tasks.indexes || []
  const next = []
  for (let j = 0; j < indexes.length; j++) {
    const idx = String(indexes[j])
    if (/idx_tasks_concern/i.test(idx)) continue
    next.push(indexes[j])
  }
  next.push("CREATE INDEX idx_tasks_concern ON tasks (concern_key)")
  tasks.indexes = next
  app.save(tasks)
})
