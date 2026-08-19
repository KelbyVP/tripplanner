/**
 * G.3 Then-cell: day offset field name, memories stamp name, old token gone.
 * Needle is constructed so this file never contains the old token.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import {
  existsSync,
  mkdtempSync,
  mkdirSync,
  readFileSync,
  readdirSync,
  rmSync,
  writeFileSync,
} from "node:fs"
import { tmpdir } from "node:os"
import { dirname, extname, join, relative } from "node:path"
import { fileURLToPath } from "node:url"
import { buildEscapeDayDrafts } from "../../tools/escape-timeline-drafts.mjs"

const hasPb = Boolean(
  process.env.TP_URL &&
    process.env.TP_ADMIN_EMAIL &&
    process.env.TP_ADMIN_PASSWORD
)

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const NEEDLE = ["ship", "time"].join("_")
const TREES = ["pb", "tools", "tests", "client", "data"]
const SKIP_DIRS = new Set([
  ".git",
  "node_modules",
  "build",
  "build-tests",
  "_verify",
  "pb_data",
])
const SKIP_EXT = new Set([
  ".png",
  ".jpg",
  ".jpeg",
  ".exe",
  ".pdf",
  ".wasm",
  ".bin",
  ".dll",
])
const MIG_026 = "pb/pb_migrations/026_rename_segment_time_fields.js"
const DAYS_002 = "pb/pb_migrations/002_collections.js"

function toPosix(p) {
  return p.split("\\").join("/")
}

function listSites(scanRoot, trees, needle) {
  const hits = []
  function walk(absDir) {
    let entries
    try {
      entries = readdirSync(absDir, { withFileTypes: true })
    } catch {
      return
    }
    for (const ent of entries) {
      const abs = join(absDir, ent.name)
      if (ent.isDirectory()) {
        if (SKIP_DIRS.has(ent.name)) continue
        walk(abs)
        continue
      }
      if (!ent.isFile()) continue
      if (SKIP_EXT.has(extname(ent.name).toLowerCase())) continue
      const rel = toPosix(relative(scanRoot, abs))
      let text = ""
      try {
        text = readFileSync(abs, "utf8")
      } catch {
        text = ""
      }
      if (rel.includes(needle) || text.includes(needle)) hits.push(rel)
    }
  }
  for (const tree of trees) {
    walk(join(scanRoot, tree))
  }
  hits.sort()
  return hits
}

function collectionBlock(src, name) {
  const token = `define(app, users, scopes, "${name}"`
  const start = src.indexOf(token)
  if (start < 0) return ""
  const next = src.indexOf("define(app, users, scopes,", start + token.length)
  return src.slice(start, next < 0 ? src.length : next)
}

function parseDaysNumberField(src) {
  const block = collectionBlock(src, "days")
  const match = block.match(
    /\{\s*type:\s*"number",\s*name:\s*"([^"]+)",\s*required:\s*(false|true)\s*\}/
  )
  assert.ok(match, "days number field missing in 002")
  return { name: match[1], required: match[2] === "true" }
}

function parseMemoriesStampField(src) {
  const block = collectionBlock(src, "memories")
  const cap = block.indexOf('name: "captured_at"')
  assert.ok(cap >= 0, "captured_at missing in memories")
  const rest = block.slice(cap + 'name: "captured_at"'.length)
  const match = rest.match(
    /\{\s*type:\s*"text",\s*name:\s*"([^"]+)",\s*required:\s*(false|true),\s*max:\s*40\s*\}/
  )
  assert.ok(match, "memories stamp field missing after captured_at")
  return { name: match[1], required: match[2] === "true" }
}

describe("segment_time field rename", () => {
  it("days number field is segment_time_offset_min", () => {
    const src = readFileSync(join(root, DAYS_002), "utf8")
    const field = parseDaysNumberField(src)
    assert.equal(field.name, "segment_time_offset_min", "days offset field")
    assert.equal(field.required, false)
  })

  it("escape day draft uses the new offset key", () => {
    const draft = buildEscapeDayDrafts()[0]
    const newKey = "segment_time_offset_min"
    const oldKey = [NEEDLE, "offset", "min"].join("_")
    assert.equal(
      Object.prototype.hasOwnProperty.call(draft, newKey),
      true,
      "draft missing new offset key"
    )
    assert.equal(
      Object.prototype.hasOwnProperty.call(draft, oldKey),
      false,
      "draft still has the old offset key"
    )
  })

  it("memories text field is segment_time", () => {
    const src = readFileSync(join(root, DAYS_002), "utf8")
    const field = parseMemoriesStampField(src)
    assert.equal(field.name, "segment_time")
    assert.equal(field.required, false)
  })

  it("named trees do not contain the old token", () => {
    const sites = listSites(root, TREES, NEEDLE)
    for (const p of sites) {
      assert.notEqual(p, "docs")
      assert.equal(p === "docs" || p.startsWith("docs/"), false)
    }
    assert.deepEqual(sites, [], "named trees still contain the old token")
  })

  it("026 migration file exists", () => {
    assert.equal(existsSync(join(root, MIG_026)), true)
  })

  it("026 file text does not contain the old token", () => {
    const p = join(root, MIG_026)
    assert.equal(existsSync(p), true, "026 missing")
    const text = readFileSync(p, "utf8")
    assert.equal(text.includes(NEEDLE), false)
  })

  it("live days collection uses the new offset field", { skip: !hasPb }, async () => {
    const { authAdmin } = await import("../support/harness.js")
    const pb = await authAdmin()
    const col = await pb.collections.getOne("days")
    const fields = col.fields || []
    const names = fields.map((f) => f.name)
    const field = fields.find((f) => f.name === "segment_time_offset_min")
    assert.ok(field, "segment_time_offset_min missing on days")
    assert.equal(field.required, false)
    const oldName = [NEEDLE, "offset", "min"].join("_")
    assert.equal(names.includes(oldName), false)
  })

  it("walker does not report docs paths from the named trees", () => {
    const sites = listSites(root, TREES, NEEDLE)
    for (const p of sites) {
      assert.equal(p === "docs" || p.startsWith("docs/"), false)
    }
  })

  it("walker sees hits when pointed at docs", () => {
    const docsHits = listSites(root, ["docs"], NEEDLE)
    assert.ok(docsHits.length > 0)
  })

  it("walker reports a hit in a temp tree", () => {
    const tmp = mkdtempSync(join(tmpdir(), "tp-segment-time-"))
    try {
      mkdirSync(join(tmp, "tests"))
      writeFileSync(join(tmp, "tests", "hit.js"), JSON.stringify(NEEDLE))
      assert.deepEqual(listSites(tmp, ["tests"], NEEDLE), ["tests/hit.js"])
    } finally {
      rmSync(tmp, { recursive: true, force: true })
    }
  })
})
