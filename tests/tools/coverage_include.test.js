/**
 * Phase 0 step 0.9 / C14 / D-8.
 *
 * Every production file is matched by the gate include globs or sits in
 * tools/coverage-exempt.json with a non-empty reason. No exemption is
 * stale. Every test file under tests/ appears in $testFiles.
 *
 * This test walks the tree. It does not compare a generator to its own
 * input.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readdirSync, readFileSync, statSync } from "node:fs"
import { dirname, join, matchesGlob } from "node:path"
import { fileURLToPath } from "node:url"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const verifyPath = join(root, "tools/verify.ps1")
const exemptPath = join(root, "tools/coverage-exempt.json")

function walkFiles(dir, pred, acc) {
  const out = acc || []
  for (const name of readdirSync(dir)) {
    const full = join(dir, name)
    if (statSync(full).isDirectory()) walkFiles(full, pred, out)
    else if (pred(name, full)) out.push(full)
  }
  return out
}

function relPosix(full) {
  return full.slice(root.length + 1).replaceAll("\\", "/")
}

function parsePsStringArray(src, name) {
  const re = new RegExp("\\$" + name + "\\s*=\\s*@\\(([\\s\\S]*?)\\n\\s*\\)")
  const m = src.match(re)
  if (!m) throw new Error("could not parse $" + name)
  return [...m[1].matchAll(/"([^"]+)"/g)].map((x) => x[1])
}

function globHit(rel, pattern) {
  return rel === pattern || matchesGlob(rel, pattern)
}

function isMatched(rel, includes, excludes) {
  if (!includes.some((g) => globHit(rel, g))) return false
  if (excludes.some((g) => globHit(rel, g))) return false
  return true
}

function isProductionRel(rel) {
  if (rel.startsWith("pb/pb_hooks/") && rel.endsWith(".js")) return true
  if (rel.startsWith("tools/") && (rel.endsWith(".mjs") || rel.endsWith(".cjs"))) {
    return true
  }
  return false
}

function loadExempt(path) {
  if (!existsSync(path)) return { missing: true, entries: [] }
  const raw = JSON.parse(readFileSync(path, "utf8"))
  assert.equal(raw && typeof raw, "object", "coverage-exempt.json must be an object")
  assert.equal(Array.isArray(raw), false, "coverage-exempt.json must not be an array")
  const entries = []
  for (const [file, body] of Object.entries(raw)) {
    entries.push({ file, body })
  }
  return { missing: false, entries }
}

function exemptionProblem(file, body) {
  if (!isProductionRel(file)) return "not a production hook or tool file"
  if (!existsSync(join(root, file))) return "path does not exist"
  if (!body || typeof body !== "object" || Array.isArray(body)) {
    return "entry must be an object"
  }
  const reason = typeof body.reason === "string" ? body.reason.trim() : ""
  if (!reason) return "reason is empty"
  if (typeof body.line !== "number" || Number.isNaN(body.line) || body.line < 0) {
    return "line floor is missing"
  }
  if (typeof body.branch !== "number" || Number.isNaN(body.branch) || body.branch < 0) {
    return "branch floor is missing"
  }
  return null
}

const productionOnDisk = [
  ...walkFiles(join(root, "pb/pb_hooks"), (name) => name.endsWith(".js")),
  ...walkFiles(
    join(root, "tools"),
    (name) => name.endsWith(".mjs") || name.endsWith(".cjs")
  ),
].map(relPosix)

const testsOnDisk = walkFiles(join(root, "tests"), (name) =>
  name.endsWith(".test.js")
).map(relPosix)

describe("coverage include list and exemption file (pure)", () => {
  it("a glob include matches a nested tool and a hook (expected)", () => {
    const includes = ["pb/pb_hooks/**/*.js", "tools/**/*.{mjs,cjs}"]
    assert.equal(isMatched("pb/pb_hooks/packing_lib.js", includes, []), true)
    assert.equal(isMatched("tools/artwork-providers/fake.mjs", includes, []), true)
    assert.equal(isMatched("tools/vendor/comfy-client.cjs", includes, []), true)
  })

  it("an exclude removes a matched file (edge)", () => {
    const includes = ["tools/**/*.{mjs,cjs}"]
    const excludes = ["tools/artwork-providers/comfy-http.mjs"]
    assert.equal(
      isMatched("tools/artwork-providers/comfy-http.mjs", includes, excludes),
      false
    )
    assert.equal(isMatched("tools/artwork-providers/fake.mjs", includes, excludes), true)
  })

  it("a narrow tools/*.mjs glob drops providers and the vendor cjs (edge)", () => {
    const includes = ["pb/pb_hooks/**/*.js", "tools/*.mjs"]
    assert.equal(isMatched("tools/deliver-notices.mjs", includes, []), true)
    assert.equal(isMatched("tools/artwork-providers/fake.mjs", includes, []), false)
    assert.equal(isMatched("tools/vendor/comfy-client.cjs", includes, []), false)
  })

  it("an exemption with no reason or no path is stale (error)", () => {
    assert.equal(
      exemptionProblem("pb/pb_hooks/missing_lib.js", { reason: "x", line: 0, branch: 0 }),
      "path does not exist"
    )
    assert.equal(
      exemptionProblem("docs/product-spec.md", { reason: "x", line: 0, branch: 0 }),
      "not a production hook or tool file"
    )
    assert.equal(
      exemptionProblem("pb/pb_hooks/catalog.js", { reason: "   ", line: 10, branch: 10 }),
      "reason is empty"
    )
    assert.equal(
      exemptionProblem("pb/pb_hooks/catalog.js", { reason: "held", line: 10 }),
      "branch floor is missing"
    )
  })

  it("every production file is matched or exempted with a non-empty reason (expected)", () => {
    const src = readFileSync(verifyPath, "utf8")
    const includes = parsePsStringArray(src, "coverageIncludes")
    const excludes = parsePsStringArray(src, "coverageExcludes")
    const exempt = loadExempt(exemptPath)
    assert.equal(exempt.missing, false, "tools/coverage-exempt.json is missing")
    assert.ok(includes.length > 0, "could not read $coverageIncludes")

    const exemptByFile = new Map(exempt.entries.map((e) => [e.file, e.body]))
    const forgotten = []
    for (const rel of productionOnDisk) {
      const matched = isMatched(rel, includes, excludes)
      const body = exemptByFile.get(rel)
      if (matched) continue
      if (!body) {
        forgotten.push(rel + " (unmatched, not exempted)")
        continue
      }
      const problem = exemptionProblem(rel, body)
      if (problem) forgotten.push(rel + " (" + problem + ")")
    }
    assert.deepEqual(forgotten, [], forgotten.join("\n"))
  })

  it("no exemption is stale (expected)", () => {
    const exempt = loadExempt(exemptPath)
    assert.equal(exempt.missing, false, "tools/coverage-exempt.json is missing")
    const stale = []
    for (const { file, body } of exempt.entries) {
      const problem = exemptionProblem(file, body)
      if (problem) stale.push(file + " (" + problem + ")")
    }
    assert.deepEqual(stale, [], stale.join("\n"))
  })

  it("verify.ps1 floor defaults stay 99 line and 95 branch (expected)", () => {
    const src = readFileSync(verifyPath, "utf8")
    assert.match(src, /\[double\]\$MinLineCoverage\s*=\s*99\b/)
    assert.match(src, /\[double\]\$MinBranchCoverage\s*=\s*95\b/)
  })

  it("every tests/**/*.test.js appears in $testFiles (expected)", () => {
    const src = readFileSync(verifyPath, "utf8")
    const listed = new Set(parsePsStringArray(src, "testFiles"))
    const missing = testsOnDisk.filter((rel) => !listed.has(rel))
    assert.deepEqual(missing, [], "unlisted tests:\n" + missing.join("\n"))
  })
})
