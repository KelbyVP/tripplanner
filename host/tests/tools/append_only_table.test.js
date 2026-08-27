/**
 * The append-only growth table is a claim about the tree, not a preference.
 * These are the structural guards that keep it true: no delete site may appear
 * for a collection the table exempts from the pinned-count assertion, every
 * exempt collection must actually have a create site, and the table and the
 * live manifest must agree in both directions.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readdirSync, readFileSync, statSync } from "node:fs"
import { dirname, join, relative } from "node:path"
import { fileURLToPath } from "node:url"
import {
  APPEND_ONLY,
  DELETE_ALLOW,
  deleteOffenders,
  growthClass,
} from "../../tools/lib/append-only.mjs"
import { parseManifestMarkdown } from "../../tools/content-manifest-lib.mjs"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
// The CURRENT manifest, not a historical one. A re-baseline mints the next
// depth and this constant must follow it, or the manifest the probe actually
// asserts against sits outside the growth cross-check - which is the whole
// point of the check. `newestManifest()` below fails the gate if it lags.
const MANIFEST = "docs/phase-a-depth5-2026-08-25.md"
const MANIFEST_RE = /^phase-a-depth(\d+)-\d{4}-\d{2}-\d{2}\.md$/
const SCAN_DIRS = ["host/tools", "host/pb_hooks"]
const SKIP_DIRS = new Set(["vendor", "node_modules"])

function sourceFiles() {
  const out = []
  for (const rel of SCAN_DIRS) {
    walk(join(root, rel), out)
  }
  return out
}

function walk(dir, out) {
  let entries
  try {
    entries = readdirSync(dir)
  } catch {
    return
  }
  for (const entry of entries) {
    const full = join(dir, entry)
    if (statSync(full).isDirectory()) {
      if (!SKIP_DIRS.has(entry)) walk(full, out)
      continue
    }
    if (/\.(mjs|js)$/.test(entry)) out.push(full)
  }
}

describe("append-only table", () => {
  it("flags a delete anywhere in a file that names an append-only collection (error)", () => {
    // The shape that a line-scoped census misses: bind the collection to a
    // variable first and the delete call never names it. This is a working
    // notice_log purge tool.
    const purge = [
      'const log = pb.collection("notice_log")',
      "for (const row of await log.getFullList()) {",
      "  await log.delete(row.id)",
      "}",
    ].join("\n")
    assert.deepEqual(
      deleteOffenders([{ path: "host/tools/purge-notices.mjs", text: purge }]),
      ["host/tools/purge-notices.mjs deletes and names notice_log"]
    )
    // The hook-side idiom, which never names a collection on the delete line.
    const hook = [
      'var col = app.findCollectionByNameOrId("captions")',
      "app.delete(existingRec)",
    ].join("\n")
    assert.equal(deleteOffenders([{ path: "host/pb_hooks/x.pb.js", text: hook }]).length, 1)
  })

  it("does not count a delete that only appears in prose (edge)", () => {
    const doc = [
      "/**",
      " * notice_log is append-only: no log.delete(id) anywhere.",
      " */",
      "// artworks: app.delete(rec) is the shape we forbid",
      'pb.collection("notice_log").create({})',
    ].join("\n")
    assert.deepEqual(deleteOffenders([{ path: "host/tools/doc.mjs", text: doc }]), [])
    const trailing = [
      'const log = pb.collection("captions") // see http://example/x',
      "await log.delete(id)",
    ].join("\n")
    assert.equal(deleteOffenders([{ path: "host/tools/t.mjs", text: trailing }]).length, 1)
  })

  it("passes a file that deletes nothing and a file that names nothing (expected)", () => {
    assert.deepEqual(
      deleteOffenders([
        { path: "host/tools/a.mjs", text: 'pb.collection("notice_log").create({})' },
        { path: "host/tools/b.mjs", text: 'pb.collection("tasks").delete(id)' },
      ]),
      []
    )
  })

  it("honours a cited allowlist entry and nothing else (edge)", () => {
    const files = [{ path: "host/tools/c.mjs", text: 'x("artworks"); rec.delete(id)' }]
    assert.equal(deleteOffenders(files).length, 1)
    assert.deepEqual(
      deleteOffenders(files, { "host/tools/c.mjs": "deletes tasks, not artworks" }),
      []
    )
    assert.equal(deleteOffenders(files, { "host/tools/other.mjs": "unrelated" }).length, 1)
  })

  it("names no file under host/tools/ or host/pb_hooks/ that both deletes and names an append-only collection (structural)", () => {
    const files = sourceFiles().map((file) => ({
      path: relative(root, file).replace(/\\/g, "/"),
      text: readFileSync(file, "utf8"),
    }))
    assert.ok(files.length > 0)
    assert.deepEqual(
      deleteOffenders(files),
      [],
      "a file that deletes and names an append-only collection"
    )
  })

  it("carries no allowlist entry that has stopped applying (structural)", () => {
    for (const [path, reason] of Object.entries(DELETE_ALLOW)) {
      assert.equal(typeof reason, "string")
      assert.ok(reason.length > 10, path + " needs a cited reason")
      const text = readFileSync(join(root, path), "utf8")
      assert.equal(
        deleteOffenders([{ path, text }]).length,
        1,
        path + " is allowlisted but no longer deletes near an append-only name"
      )
    }
  })

  it("names only collections that are actually written (structural)", () => {
    const text = sourceFiles()
      .map((f) => readFileSync(f, "utf8"))
      .join("\n")
    for (const name of Object.keys(APPEND_ONLY)) {
      const re = new RegExp(
        'collection\\(\\s*["\']' + name + '["\']\\s*\\)\\s*\\.\\s*create\\s*\\('
      )
      assert.ok(re.test(text), name + " has no create site; it should stay pinned")
    }
  })

  it("carries a cited reason for every exemption (structural)", () => {
    for (const [name, reason] of Object.entries(APPEND_ONLY)) {
      assert.equal(typeof reason, "string")
      assert.match(reason, /\.mjs:\d+/, name + " reason must cite a file:line create site")
      assert.equal(growthClass(name), "append-only")
    }
  })

  it("gates the newest manifest on disk, not a superseded one (structural)", () => {
    // The filename is not the definition; the format is. `phase-a-depth1` is a
    // dated `data.db` copy record with no Collections table, and it is not a
    // content manifest. Anything that carries the table must parse.
    const found = readdirSync(join(root, "docs"))
      .map((name) => ({ name, m: MANIFEST_RE.exec(name) }))
      .filter((e) => e.m)
      .map((e) => ({ rel: "docs/" + e.name, depth: Number(e.m[1]) }))
      .filter((e) => /## Collections/.test(readFileSync(join(root, e.rel), "utf8")))
    assert.ok(found.length > 1, "expected several dated manifests")
    const newest = found.sort((a, b) => b.depth - a.depth)[0]
    assert.equal(
      MANIFEST,
      newest.rel,
      "MANIFEST must name the current manifest; a re-baseline moves it"
    )
    // A script that defaults to a manifest defaults to the current one. The
    // rehearsal's fallback is the only such default in the tree, and it went
    // stale silently twice before this assertion existed.
    const rehearsal = readFileSync(join(root, "host/tools/restore-rehearsal.ps1"), "utf8")
    assert.ok(
      rehearsal.includes(newest.rel.replace("docs/", "docs\\")),
      "host/tools/restore-rehearsal.ps1 default manifest must be " + newest.rel
    )
    // Every superseded manifest must still parse. A three-column legacy file
    // (no Growth cell) reads as all-pinned, the strict direction, so marking
    // one superseded can never silence its own historical assertions.
    for (const entry of found) {
      const parsed = parseManifestMarkdown(readFileSync(join(root, entry.rel), "utf8"))
      assert.equal(parsed.depth, entry.depth, entry.rel + " heading depth")
      assert.ok(parsed.collections.length > 0, entry.rel + " has rows")
      for (const c of parsed.collections) {
        assert.ok(
          c.growth === "pinned" || c.growth === growthClass(c.name),
          entry.rel + " row " + c.name + " growth " + c.growth
        )
      }
    }
  })

  it("agrees with the current manifest in both directions (structural)", () => {
    const parsed = parseManifestMarkdown(readFileSync(join(root, MANIFEST), "utf8"))
    const declared = new Set(
      parsed.collections.filter((c) => c.growth === "append-only").map((c) => c.name)
    )
    assert.deepEqual(
      [...declared].sort(),
      Object.keys(APPEND_ONLY).sort(),
      MANIFEST + " append-only rows must match host/tools/lib/append-only.mjs"
    )
    for (const c of parsed.collections) {
      assert.equal(c.growth, growthClass(c.name), MANIFEST + " row " + c.name)
    }
  })
})
