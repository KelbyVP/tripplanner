/**
 * Domain enumerations must match schema, code tables, and twinned packs.
 * No live PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readFileSync } from "node:fs"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { comparePacks, loadJsonPack, loadJsPack } from "../../tools/sync-pack-twin.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const schemaSrc = readFileSync(
  join(root, "pb/pb_migrations/002_collections.js"),
  "utf8"
)

function schemaSelectValues(collection, field) {
  const needle = 'define(app, users, scopes, "' + collection + '"'
  const start = schemaSrc.indexOf(needle)
  assert.ok(start >= 0, "missing define() for " + collection)
  const next = schemaSrc.indexOf('define(app, users, scopes, "', start + needle.length)
  const block = schemaSrc.slice(start, next < 0 ? undefined : next)
  const fieldNeedle = 'name: "' + field + '"'
  const fieldAt = block.indexOf(fieldNeedle)
  assert.ok(fieldAt >= 0, collection + " missing field " + field)
  const after = block.slice(fieldAt)
  const m = after.match(/values:\s*\[([^\]]+)\]/)
  assert.ok(m, collection + "." + field + " has no values array")
  return Array.from(m[1].matchAll(/"([^"]+)"/g), (hit) => hit[1])
}

function loadTwin(jsRel, jsonRel) {
  const jsPath = join(root, jsRel)
  const jsonPath = join(root, jsonRel)
  assert.ok(existsSync(jsPath), "missing JS twin " + jsRel)
  assert.ok(existsSync(jsonPath), "missing JSON pack " + jsonRel)
  const jsPack = loadJsPack(jsPath)
  const jsonPack = loadJsonPack(jsonPath)
  const result = comparePacks(jsonPack, jsPack)
  assert.equal(result.ok, true, (result.issues || []).join("; "))
  return jsPack
}

function sorted(list) {
  return list.slice().sort()
}

describe("domain enumeration twins", () => {
  it("documents.kind matches DEFAULT_WATCH via the document_kinds pack", () => {
    const pack = loadTwin(
      "pb/pb_hooks/document_kinds_pack.js",
      "data/document_kinds/packs/2026.08.1.json"
    )
    const schema = schemaSelectValues("documents", "kind")
    const reminders = require(join(root, "pb/pb_hooks/reminders_lib.js"))
    assert.deepEqual(schema, pack.values)
    assert.deepEqual(sorted(Object.keys(reminders.DEFAULT_WATCH)), sorted(pack.values))
    assert.deepEqual(reminders.DEFAULT_WATCH, pack.watch)
  })

  it("days.kind matches DAY_KINDS via the day_kinds pack", () => {
    const pack = loadTwin(
      "pb/pb_hooks/day_kinds_pack.js",
      "data/day_kinds/packs/2026.08.1.json"
    )
    const schema = schemaSelectValues("days", "kind")
    const timeline = require(join(root, "pb/pb_hooks/timeline_lib.js"))
    assert.deepEqual(schema, pack.values)
    assert.deepEqual(timeline.DAY_KINDS, pack.values)
    assert.deepEqual(sorted(Object.keys(pack.kinds || {})), sorted(pack.values))
  })

  it("occasions.kind matches OCCASION_KINDS via the occasion_kinds pack", () => {
    const pack = loadTwin(
      "pb/pb_hooks/occasion_kinds_pack.js",
      "data/occasion_kinds/packs/2026.08.1.json"
    )
    const schema = schemaSelectValues("occasions", "kind")
    const timeline = require(join(root, "pb/pb_hooks/timeline_lib.js"))
    assert.deepEqual(schema, pack.values)
    assert.deepEqual(timeline.OCCASION_KINDS, pack.values)
  })

  it("exposure matches the timeline table via the exposure pack", () => {
    const pack = loadTwin(
      "pb/pb_hooks/exposure_pack.js",
      "data/exposure/packs/2026.08.1.json"
    )
    const schema = schemaSelectValues("occasions", "exposure")
    const timeline = require(join(root, "pb/pb_hooks/timeline_lib.js"))
    assert.deepEqual(schema, pack.values)
    assert.deepEqual(timeline.EXPOSURE, pack.values)
  })

  it("activity_level matches the timeline table via the activity_level pack", () => {
    const pack = loadTwin(
      "pb/pb_hooks/activity_level_pack.js",
      "data/activity_level/packs/2026.08.1.json"
    )
    const schema = schemaSelectValues("occasions", "activity_level")
    const timeline = require(join(root, "pb/pb_hooks/timeline_lib.js"))
    assert.deepEqual(schema, pack.values)
    assert.deepEqual(timeline.ACTIVITY_LEVEL, pack.values)
  })

  it("tasks.status matches statusFromState via the task_status pack", () => {
    const pack = loadTwin(
      "pb/pb_hooks/task_status_pack.js",
      "data/task_status/packs/2026.08.1.json"
    )
    const schema = schemaSelectValues("tasks", "status")
    const util = require(join(root, "pb/pb_hooks/reminders_util.js"))
    assert.deepEqual(schema, pack.values)
    assert.equal(util.statusFromState("confirmed"), pack.from_state.confirmed)
    assert.equal(util.statusFromState("dismissed"), pack.from_state.dismissed)
    assert.equal(util.statusFromState("sent"), pack.default)
    assert.ok(pack.values.includes(pack.from_state.confirmed))
    assert.ok(pack.values.includes(pack.from_state.dismissed))
    assert.ok(pack.values.includes(pack.default))
  })
})
