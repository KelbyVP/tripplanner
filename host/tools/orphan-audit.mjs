#!/usr/bin/env node
/**
 * The orphan audit (TDD step 1.15, gap C6, decision K4).
 *
 * Step 1.3 declared a delete outcome for every relation and shipped every
 * cascade DISABLED. This tool is what has to run before one is turned on: for
 * each relation it counts the rows whose parent id resolves to nothing. A
 * cascade enabled over a population that already carries orphans deletes rows
 * whose parent went missing for some other reason, and no undo exists after it
 * runs.
 *
 * Read-only. It creates nothing, updates nothing and deletes nothing - the one
 * thing it writes is its report, on stdout.
 *
 * Usage:
 *   node host/tools/orphan-audit.mjs [--json]
 *
 * The report names, per relation, its declared outcome, whether the cascade is
 * enabled, how many rows were read and how many of them are orphans. Turning a
 * cascade on is then two edits in `host/pb_hooks/delete_outcomes.js`:
 * `enabled: true` and an `enabledBy` naming this report. The gate refuses the
 * first without the second.
 */
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join, resolve } from "node:path"
import { connectAdmin } from "./lib/pb-connect.mjs"

const require = createRequire(import.meta.url)
const here = dirname(fileURLToPath(import.meta.url))
const repoRoot = resolve(here, "..", "..")
const outcomes = require(join(repoRoot, "host/pb_hooks/delete_outcomes.js"))

/** Relation rows of the table, expanded past the two wildcards. */
export function relationsToAudit(table, collections) {
  const rows = []
  for (const key of Object.keys(table)) {
    const entry = table[key]
    if (key.startsWith("*.")) {
      const field = key.slice(2)
      for (const name of collections) rows.push({ collection: name, field, entry })
      continue
    }
    const at = key.indexOf(".")
    rows.push({
      collection: key.slice(0, at),
      field: key.slice(at + 1),
      entry,
    })
  }
  rows.sort((a, b) =>
    a.collection === b.collection
      ? a.field < b.field
        ? -1
        : a.field > b.field
          ? 1
          : 0
      : a.collection < b.collection
        ? -1
        : 1
  )
  return rows
}

/** The ids a relation value names, single or multi. */
export function idsOf(value) {
  if (value == null || value === "") return []
  const list = Array.isArray(value) ? value : [value]
  const out = []
  for (const item of list) {
    const id = typeof item === "object" && item ? String(item.id || "") : String(item)
    if (id) out.push(id)
  }
  return out
}

/**
 * One relation's count. `readRows` and `parentExists` are injected so the whole
 * walk is testable without a server.
 */
export async function auditRelation(row, { readRows, parentExists }) {
  let rows
  try {
    rows = await readRows(row.collection)
  } catch (err) {
    return { ...row, skipped: String(err && err.message) || "unreadable" }
  }
  let read = 0
  let orphans = 0
  const examples = []
  for (const record of rows) {
    if (!(row.field in record)) continue
    read += 1
    for (const id of idsOf(record[row.field])) {
      if (await parentExists(row.collection, row.field, id)) continue
      orphans += 1
      if (examples.length < 5) examples.push(String(record.id) + " -> " + id)
    }
  }
  return { ...row, read, orphans, examples }
}

/** The whole audit, as report lines. */
export async function runAudit(table, collections, io) {
  const out = []
  for (const row of relationsToAudit(table, collections)) {
    out.push(await auditRelation(row, io))
  }
  return out
}

/** One report line, as text. */
export function formatLine(result) {
  const key = result.collection + "." + result.field
  if (result.skipped) return `SKIP  ${key}  ${result.skipped}`
  const state =
    result.entry.outcome === outcomes.CASCADE
      ? result.entry.enabled
        ? "cascade/enabled"
        : "cascade/disabled"
      : result.entry.outcome
  const verdict = result.orphans === 0 ? "clean" : "ORPHANS " + result.orphans
  return `${verdict.padEnd(12)} ${key.padEnd(34)} ${state.padEnd(16)} rows ${result.read}`
}

export function formatReport(results) {
  const lines = results.map(formatLine)
  const orphaned = results.filter((r) => !r.skipped && r.orphans > 0)
  lines.push("")
  lines.push(
    orphaned.length === 0
      ? "ORPHAN_AUDIT_CLEAN " + results.length + " relations"
      : "ORPHAN_AUDIT_DIRTY " +
        orphaned.length +
        " relations carry orphans: " +
        orphaned.map((r) => r.collection + "." + r.field).join(", ")
  )
  return lines.join("\n")
}

async function main() {
  const asJson = process.argv.includes("--json")
  const pb = await connectAdmin()
  const collections = Object.keys(
    require(join(repoRoot, "host/pb_hooks/collection_rules.js")).TEMPLATE_OF
  )
  const cache = new Map()
  const schema = await pb.collections.getFullList({ batch: 200 })
  const targetOf = targetResolver(schema)
  const io = {
    async readRows(collection) {
      if (!cache.has(collection)) {
        cache.set(collection, await pb.collection(collection).getFullList({ batch: 500 }))
      }
      return cache.get(collection)
    },
    async parentExists(collection, field, id) {
      const target = targetOf(collection, field)
      if (!target) return true
      try {
        await pb.collection(target).getOne(id)
        return true
      } catch (err) {
        return false
      }
    },
  }
  const results = await runAudit(outcomes.DELETE_OUTCOME, collections, io)
  console.log(asJson ? JSON.stringify(results, null, 2) : formatReport(results))
}

/**
 * The collection each relation points at, read off the LIVE schema.
 *
 * Never a table here. A map of relation -> target would be a second copy of the
 * migrations, which is the shape the delete outcome table exists to avoid, and
 * it would go stale the first time a relation moved.
 *
 * @param {object[]} collections the /api/collections list
 * @returns {(collection: string, field: string) => string} target name, or ""
 */
export function targetResolver(collections) {
  const nameById = new Map()
  const byName = new Map()
  for (const col of collections || []) {
    nameById.set(String(col.id), String(col.name))
    byName.set(String(col.name), col)
  }
  return function targetOf(collection, field) {
    const col = byName.get(String(collection))
    if (!col) return ""
    const found = (col.fields || []).find((f) => String(f.name) === String(field))
    if (!found || String(found.type) !== "relation") return ""
    return nameById.get(String(found.collectionId)) || ""
  }
}

const isMain =
  process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)

if (isMain) {
  main().catch((err) => {
    console.error(err.message || err)
    process.exit(1)
  })
}
