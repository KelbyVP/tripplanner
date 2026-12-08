/**
 * A host/tools script that derives a repo root must derive the REPO root.
 *
 * WHY THIS EXISTS
 * ---------------
 * The Keel refile moved these scripts from `tools/` to `host/tools/` and left
 * `$Root = Resolve-Path (Join-Path $PSScriptRoot "..")` where it stood. One
 * `..` out of `tools/` was the repo root; one `..` out of `host/tools/` is
 * `host/`. Every path built on it then pointed a directory too deep -
 * `host\host\pocketbase.exe`, `host\docs\phase-a-depth5-2026-08-25.md` - and
 * `host/tools/run-local.ps1`, the documented way to run a pipeline tool against
 * a local instance, died on its first line with
 *
 *   FAIL  pocketbase.exe missing at ...\host\host\pocketbase.exe
 *
 * Nothing caught it, because no gate runs these three scripts: run-local is a
 * person's entry point, the rehearsal reads a restored production copy, and
 * verify-prod talks to :8091. A move that leaves a consumer pointing at the old
 * path is only finished when the pointer moves too, so the pointer is what this
 * checks.
 *
 * Read-only. It parses the scripts rather than running them, and it asserts
 * against the repo root this test file itself resolves, so a future move of
 * these scripts fails here rather than at 3am on a restore.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync, existsSync } from "node:fs"
import { join, resolve, dirname } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const toolsDir = join(root, "host/tools")

/** `$Root = Resolve-Path (Join-Path $PSScriptRoot "<literal>")`, if present. */
const ROOT_RE =
  /\$Root\s*=\s*Resolve-Path\s*\(\s*Join-Path\s+\$PSScriptRoot\s+"([^"]+)"\s*\)/

/** Every host/tools script that derives a root from its own location. */
function scriptsDerivingRoot() {
  const out = []
  for (const entry of readdirSync(toolsDir)) {
    if (!entry.endsWith(".ps1")) continue
    const full = join(toolsDir, entry)
    const m = ROOT_RE.exec(readFileSync(full, "utf8"))
    if (!m) continue
    out.push({ name: entry, literal: m[1] })
  }
  return out
}

/** Where that literal actually lands, given the script's own directory. */
function resolvedRoot(literal) {
  return resolve(toolsDir, literal.split("\\").join("/"))
}

const scripts = scriptsDerivingRoot()

describe("host/tools scripts resolve the repository root", () => {
  it("finds the scripts that derive one (expected)", () => {
    assert.ok(
      scripts.length >= 3,
      "no host/tools script parses as deriving a root - has the idiom changed?"
    )
  })

  it("each one lands on the repository root, not on host/ (expected)", () => {
    const wrong = scripts
      .filter((s) => resolvedRoot(s.literal) !== root)
      .map((s) => `${s.name} -> ${resolvedRoot(s.literal)}`)
      .sort()
    assert.deepEqual(
      wrong,
      [],
      "these resolve somewhere that is not the repo root: " + wrong.join(", ")
    )
  })

  it("every path each one builds on $Root exists (error)", () => {
    // The literals these scripts join onto $Root are real tree paths - the
    // PocketBase exe, the migrations and hooks directories, a content
    // manifest. `_local` is the one exception: it is a scratch directory the
    // script creates, so its absence is not evidence of a wrong root.
    const created = new Set(["_local", "host\\pocketbase.exe", "host/pocketbase.exe"])
    const missing = []
    for (const s of scripts) {
      const base = resolvedRoot(s.literal)
      const text = readFileSync(join(toolsDir, s.name), "utf8")
      for (const m of text.matchAll(/Join-Path\s+\$Root\s+"([^"]+)"/g)) {
        const literal = m[1]
        if (created.has(literal)) continue
        const full = join(base, literal.split("\\").join("/"))
        if (!existsSync(full)) missing.push(`${s.name}: ${literal} -> ${full}`)
      }
    }
    assert.deepEqual(missing, [], "built on $Root but not on disk: " + missing.join("; "))
  })

  it("the repo root this test resolved is the real one (boundary)", () => {
    // Guards the guard: an assertion against a wrong root would pass anything.
    assert.ok(existsSync(join(root, "tools/verify.ps1")))
    assert.ok(existsSync(join(root, "host/pb_migrations")))
    assert.equal(dirname(toolsDir), join(root, "host"))
  })
})
