/**
 * EXPORT_OF and mandatory --scope. TDD step 2.6, gaps C17a and C17b.
 *
 * The three export tools read `artworks`, `captions` and `walks` as
 * `_superusers` - which sees every scope - and wrote the result into
 * `client/assets/`. No read carried a scope filter and no manifest recorded
 * one, so a second scope would have merged into one bundle with nothing to
 * say it had. Invariant I6 says no derived artifact crosses a scope boundary;
 * until now nothing enforced it on this path.
 *
 * Two halves are gated here. The TABLE must stay total, in both directions, so
 * a new tool cannot be added unclassified and a name cannot rot after a
 * rename. And every `required` tool must actually parse `--scope` and actually
 * narrow its reads - a table entry that no code reads is the shape this repo
 * keeps re-finding.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync, existsSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import {
  EXPORT_OF,
  SCOPE_CLASSES,
  scopeClassOf,
  requireScope,
  parseScopeArg,
  andScope,
} from "../../tools/lib/export-of.mjs"

const root = repoRoot()
const toolsDir = join(root, "host/tools")

/**
 * A main guard, in any spelling this repo actually uses.
 *
 * The first cut of this sweep named three (`isCliMain`, `runCli(`,
 * `runTwinIfMain(`, plus a literal `process.argv[1]`) and so answered NO for
 * `generate-escape-captions.mjs`, `sync-vendored.mjs` and
 * `sync-comfy-client.mjs`, which guard on `isMainModule()` / `isEntry()`.
 */
const MAIN_GUARD =
  /isCliMain|runCli\(|runTwinIfMain\(|process\.argv\[1\]|isMainModule|isEntry\(/

/**
 * Does this file open a live connection?
 *
 * `host/tools/lib/pb-connect.mjs` is the ONE bootstrap (TDD step 2.5), so
 * reaching a scope-bearing row means importing `connectAdmin` or
 * `connectWorker` - directly, or through `artwork-cli-bootstrap.mjs`, which
 * re-exports them and is itself classified. That is a structural test for the
 * thing EXPORT_OF is about, where a main-guard spelling is only a proxy for it.
 */
const OPENS_CONNECTION = /\bconnect(Admin|Worker)\b/

/**
 * Top-level .mjs under host/tools/ that EXPORT_OF must classify: every CLI
 * entry point, and every file that can reach a live row.
 *
 * The union matters. Keyed on the main guard alone, this sweep missed
 * `seed-escape-timeline.mjs`, `seed-escape-deadlines.mjs`, `seed-local-trip.mjs`
 * and `register-push-token.mjs` - four tools that connect as `_superusers` and
 * WRITE scope-bearing rows - because each runs its body at the top level with
 * no guard at all. `docs/tdd-01-architecture.md` exit item 11 reads an unlisted
 * tool as `never`, so all four were classified "cannot reach a scope-bearing
 * row" by their own absence, which is the opposite of what they do.
 */
function classifiedTools() {
  const out = []
  for (const name of readdirSync(toolsDir)) {
    if (!name.endsWith(".mjs")) continue
    const src = readFileSync(join(toolsDir, name), "utf8")
    if (MAIN_GUARD.test(src) || OPENS_CONNECTION.test(src)) out.push(name)
  }
  return out.sort()
}

describe("EXPORT_OF is total in both directions", () => {
  it("classifies every CLI entry point under host/tools (expected)", () => {
    const missing = classifiedTools().filter((n) => !EXPORT_OF[n])
    assert.deepEqual(missing, [], "add these to EXPORT_OF with a class and a reason")
  })

  it("classifies every tool that opens a connection (expected)", () => {
    // The substance of the union above, asserted on its own so a regression
    // to a guard-only sweep fails here and not only in aggregate.
    const connectors = classifiedTools().filter((n) =>
      OPENS_CONNECTION.test(readFileSync(join(toolsDir, n), "utf8"))
    )
    assert.ok(connectors.length >= 15, "found " + connectors.length + " connectors")
    assert.deepEqual(connectors.filter((n) => !EXPORT_OF[n]), [])
  })

  it("answers no for a pure library that neither guards nor connects (error)", () => {
    // The sweep must be able to say NO, or the totality check asserts nothing.
    const src = readFileSync(join(toolsDir, "walk-geo-lib.mjs"), "utf8")
    assert.equal(MAIN_GUARD.test(src) || OPENS_CONNECTION.test(src), false)
    assert.equal(classifiedTools().includes("walk-geo-lib.mjs"), false)
  })

  it("names no tool that is not on disk (error)", () => {
    const gone = Object.keys(EXPORT_OF).filter(
      (n) => !existsSync(join(toolsDir, n))
    )
    assert.deepEqual(gone, [], "EXPORT_OF names files that no longer exist")
  })

  it("gives every entry a legal class and a reason (expected)", () => {
    const bad = []
    for (const [name, row] of Object.entries(EXPORT_OF)) {
      if (!SCOPE_CLASSES.includes(row.scope)) bad.push(name + " class " + row.scope)
      if (!row.why || row.why.length < 12) bad.push(name + " has no reason")
    }
    assert.deepEqual(bad, [])
  })

  it("finds entry points at all (error)", () => {
    // An empty sweep would pass while classifying nothing.
    assert.ok(classifiedTools().length >= 20)
  })

  it("classifies the three bundle exporters as required (expected)", () => {
    assert.equal(scopeClassOf("export-artwork-bundle.mjs"), "required")
    assert.equal(scopeClassOf("export-caption-bundle.mjs"), "required")
    assert.equal(scopeClassOf("export-walk-bundle.mjs"), "required")
  })

  it("answers an empty class for a tool it does not name (boundary)", () => {
    assert.equal(scopeClassOf("not-a-tool.mjs"), "")
  })
})

describe("every required tool takes --scope and narrows its reads", () => {
  const required = Object.keys(EXPORT_OF).filter(
    (n) => EXPORT_OF[n].scope === "required"
  )

  /**
   * Does this tool reach `requireScope`, itself or through a module it
   * imports?
   *
   * One level of local import is followed, and the followed file is READ - the
   * check is on what that module actually does, never on the name the tool
   * imported. `artwork-worker.mjs` is why: its scope decision lives in
   * `artwork-auto-export.mjs`, beside the export it guards, because a decision
   * inside a CLI entry point is a decision no coverage run measures (the C9
   * lesson, one level out). A grep of the entry point alone would have called
   * that tool unscoped.
   */
  function reachesRequireScope(name) {
    const src = readFileSync(join(toolsDir, name), "utf8")
    if (/requireScope\s*\(/.test(src)) return true
    const imports = src.match(/from\s+"\.\/[^"]+"/g) || []
    for (const spec of imports) {
      const rel = spec.slice(spec.indexOf('"') + 3, spec.length - 1)
      const full = join(toolsDir, rel)
      if (!existsSync(full)) continue
      if (/requireScope\s*\(/.test(readFileSync(full, "utf8"))) return true
    }
    return false
  }

  it("each required tool reaches requireScope (expected)", () => {
    const offenders = required.filter((name) => !reachesRequireScope(name))
    assert.deepEqual(offenders, [])
  })

  it("finds nothing for a tool that never mentions a scope (error)", () => {
    // The sweep must be able to answer NO, or it asserts nothing above.
    assert.equal(reachesRequireScope("sync-entry-pack.mjs"), false)
  })

  it("no export lib reads a scope-bearing collection unfiltered (expected)", () => {
    // The substance of C17a. A getFullList over artworks/captions/walks whose
    // filter never mentions `scope` is a read across every scope on the
    // instance, which is what the superuser login makes possible.
    const libs = [
      "export-artwork-bundle-lib.mjs",
      "export-caption-bundle-lib.mjs",
      "export-walk-bundle-lib.mjs",
      "asset-export-lib.mjs",
    ]
    const offenders = []
    for (const lib of libs) {
      const src = readFileSync(join(toolsDir, lib), "utf8")
      const calls = src.match(/getFullList\s*\(([^)]*)\)/g) || []
      for (const call of calls) {
        if (!/scope/.test(call)) offenders.push(lib + ": " + call.slice(0, 60))
      }
    }
    assert.deepEqual(offenders, [])
  })
})

describe("requireScope", () => {
  it("returns the scope a required tool was given (expected)", () => {
    assert.deepEqual(
      requireScope(["--scope=scopeA"], "export-artwork-bundle.mjs"),
      { ok: true, scope: "scopeA" }
    )
  })

  it("refuses a required tool that was given none (error)", () => {
    const got = requireScope(["--dry-run"], "export-walk-bundle.mjs")
    assert.equal(got.ok, false)
    assert.match(got.error, /export-walk-bundle\.mjs requires --scope/)
    assert.match(got.error, /I6/)
  })

  it("refuses a tool whose class does not take one (boundary)", () => {
    const got = requireScope(["--scope=scopeA"], "sync-entry-pack.mjs")
    assert.equal(got.ok, false)
    assert.match(got.error, /does not take --scope/)
  })
})

describe("parseScopeArg", () => {
  it("reads both spellings (expected)", () => {
    assert.equal(parseScopeArg(["--scope=scopeA"]), "scopeA")
    assert.equal(parseScopeArg(["--scope", "scopeA"]), "scopeA")
  })

  it("ignores an empty or flag-shaped value (error)", () => {
    assert.equal(parseScopeArg(["--scope="]), "")
    assert.equal(parseScopeArg(["--scope", "--dry-run"]), "")
    assert.equal(parseScopeArg(["--scope"]), "")
  })

  it("takes the first usable value and no default (edge)", () => {
    assert.equal(parseScopeArg(["--scope=", "--scope=scopeB"]), "scopeB")
    assert.equal(parseScopeArg([]), "")
    assert.equal(parseScopeArg(undefined), "")
  })
})

describe("andScope", () => {
  it("appends the clause to an existing filter (expected)", () => {
    assert.equal(
      andScope('status = "approved"', "scopeA"),
      '(status = "approved") && scope = "scopeA"'
    )
  })

  it("parenthesises so an || cannot widen past the scope (error)", () => {
    // The whole reason it is not a string concat: `a || b && scope = x` binds
    // the scope to `b` alone and lets every `a` row through.
    assert.equal(
      andScope('status = "published" || status = "approved"', "scopeA"),
      '(status = "published" || status = "approved") && scope = "scopeA"'
    )
  })

  it("is the whole filter when there was none (edge)", () => {
    assert.equal(andScope("", "scopeA"), 'scope = "scopeA"')
    assert.equal(andScope(undefined, "scopeA"), 'scope = "scopeA"')
  })

  it("escapes a quote in the scope id (boundary)", () => {
    assert.equal(andScope("", 'a"b'), 'scope = "a\\"b"')
  })

  it("refuses an empty scope rather than reading every scope (error)", () => {
    assert.throws(() => andScope("status = 1", ""), /andScope needs a scope id/)
    assert.throws(() => andScope("status = 1", undefined), /andScope needs a scope id/)
  })
})
