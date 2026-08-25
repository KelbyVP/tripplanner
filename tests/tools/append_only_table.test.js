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
import { APPEND_ONLY, growthClass } from "../../tools/lib/append-only.mjs"
import { parseManifestMarkdown } from "../../tools/content-manifest-lib.mjs"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const MANIFEST = "docs/phase-a-depth3-2026-08-23.md"
const SCAN_DIRS = ["tools", "pb/pb_hooks"]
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
  it("names no collection that has a delete call site under tools/ or pb/pb_hooks/ (structural)", () => {
    const names = Object.keys(APPEND_ONLY)
    assert.ok(names.length > 0)
    const offenders = []
    for (const file of sourceFiles()) {
      const lines = readFileSync(file, "utf8").split(/\r?\n/)
      lines.forEach((line, i) => {
        if (!/\.delete\s*\(/.test(line)) return
        for (const name of names) {
          if (line.includes(name)) {
            offenders.push(
              relative(root, file).replace(/\\/g, "/") + ":" + (i + 1) + " " + line.trim()
            )
          }
        }
      })
    }
    assert.deepEqual(offenders, [], "delete site for an append-only collection")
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

  it("agrees with the depth-3 manifest in both directions (structural)", () => {
    const parsed = parseManifestMarkdown(readFileSync(join(root, MANIFEST), "utf8"))
    const declared = new Set(
      parsed.collections.filter((c) => c.growth === "append-only").map((c) => c.name)
    )
    assert.deepEqual(
      [...declared].sort(),
      Object.keys(APPEND_ONLY).sort(),
      MANIFEST + " append-only rows must match tools/lib/append-only.mjs"
    )
    for (const c of parsed.collections) {
      assert.equal(c.growth, growthClass(c.name), MANIFEST + " row " + c.name)
    }
    assert.match(parsed.cutoff, /^\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3}Z$/)
  })
})
