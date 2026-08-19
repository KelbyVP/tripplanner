/**
 * G.4 Then-cell: day place field name, old token gone from named trees.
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
import { REQUIRED_FACT_PHRASES } from "../../tools/sync-artwork-styles.mjs"

const hasPb = Boolean(
  process.env.TP_URL &&
    process.env.TP_ADMIN_EMAIL &&
    process.env.TP_ADMIN_PASSWORD
)

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const NEEDLE = ["port", "name"].join("_")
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
const MIG_027 = "pb/pb_migrations/027_rename_place_name_fields.js"
const DAYS_002 = "pb/pb_migrations/002_collections.js"
const ARTWORK_PACK = "data/artwork_styles/packs/2026.08.1.json"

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

function parseDaysPlaceField(src) {
  const block = collectionBlock(src, "days")
  const match = block.match(
    /\{\s*type:\s*"text",\s*name:\s*"([^"]+)",\s*required:\s*(false|true),\s*max:\s*120\s*\}/
  )
  assert.ok(match, "days place field missing in 002")
  return { name: match[1], required: match[2] === "true" }
}

describe("place_name field rename", () => {
  it("days text field is place_name", () => {
    const src = readFileSync(join(root, DAYS_002), "utf8")
    const field = parseDaysPlaceField(src)
    assert.equal(field.name, "place_name", "days place field")
    assert.equal(field.required, false)
  })

  it("escape day draft uses the new place key", () => {
    const draft = buildEscapeDayDrafts()[0]
    const newKey = "place_name"
    assert.equal(
      Object.prototype.hasOwnProperty.call(draft, newKey),
      true,
      "draft missing new place key"
    )
    assert.equal(
      Object.prototype.hasOwnProperty.call(draft, NEEDLE),
      false,
      "draft still has the old place key"
    )
  })

  it("named trees do not contain the old token", () => {
    const sites = listSites(root, TREES, NEEDLE)
    for (const p of sites) {
      assert.notEqual(p, "docs")
      assert.equal(p === "docs" || p.startsWith("docs/"), false)
    }
    assert.deepEqual(sites, [], "named trees still contain the old token")
  })

  it("027 migration file exists", () => {
    assert.equal(existsSync(join(root, MIG_027)), true)
  })

  it("027 file text does not contain the old token", () => {
    const p = join(root, MIG_027)
    assert.equal(existsSync(p), true, "027 missing")
    const text = readFileSync(p, "utf8")
    assert.equal(text.includes(NEEDLE), false)
  })

  it("artwork style pack fact phrase key is place_name", () => {
    const pack = JSON.parse(readFileSync(join(root, ARTWORK_PACK), "utf8"))
    const phrases = pack.fact_phrases || {}
    assert.equal(
      Object.prototype.hasOwnProperty.call(phrases, "place_name"),
      true,
      "pack missing new fact phrase key"
    )
    assert.equal(
      Object.prototype.hasOwnProperty.call(phrases, NEEDLE),
      false,
      "pack still has the old fact phrase key"
    )
    assert.equal(REQUIRED_FACT_PHRASES.includes("place_name"), true)
    assert.equal(REQUIRED_FACT_PHRASES.includes(NEEDLE), false)
  })

  it("live days collection uses the new place field", { skip: !hasPb }, async () => {
    const { authAdmin } = await import("../support/harness.js")
    const pb = await authAdmin()
    const col = await pb.collections.getOne("days")
    const fields = col.fields || []
    const names = fields.map((f) => f.name)
    const field = fields.find((f) => f.name === "place_name")
    assert.ok(field, "place_name missing on days")
    assert.equal(field.required, false)
    assert.equal(names.includes(NEEDLE), false)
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
    const tmp = mkdtempSync(join(tmpdir(), "tp-place-name-"))
    try {
      mkdirSync(join(tmp, "tests"))
      writeFileSync(join(tmp, "tests", "hit.js"), JSON.stringify(NEEDLE))
      assert.deepEqual(listSites(tmp, ["tests"], NEEDLE), ["tests/hit.js"])
    } finally {
      rmSync(tmp, { recursive: true, force: true })
    }
  })
})
