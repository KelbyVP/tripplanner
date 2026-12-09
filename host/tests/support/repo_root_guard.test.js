/**
 * A test finds the repo root through the shared helper, never on its own.
 *
 * WHY THIS EXISTS
 * ---------------
 * host/tests/support/repo-root.js walks up from its own location until it sees
 * CMakeLists.txt and docs/keel.md together. A test that instead counts `..`
 * segments from its own file (`join(here, "..", "..", "..")`) is right only
 * while that file stays at the depth it was written for. The Keel refile moved
 * test files between directories, and a fixed `..` count then lands one level
 * off with no error until a path built on it is missing.
 *
 * So there is one supported way: import { repoRoot } from the helper. This
 * check fails on any *.test.js under host/tests or kit/tests that works out a
 * directory from its own file location (fileURLToPath(import.meta.url),
 * import.meta.dirname, or __dirname) without importing the helper. If a test
 * needs its own directory for something else, import the helper too and say
 * why on that line.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readdirSync, readFileSync, statSync } from "node:fs"
import { join, relative } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const TEST_DIRS = ["host/tests", "kit/tests"]
const HELPER = "support/repo-root.js"

const OWN_LOCATION = /fileURLToPath\(\s*import\.meta\.url\s*\)|import\.meta\.dirname|\b__dirname\b/

function testFiles(dir, out = []) {
  for (const name of readdirSync(dir)) {
    const full = join(dir, name)
    if (statSync(full).isDirectory()) {
      testFiles(full, out)
    } else if (name.endsWith(".test.js")) {
      out.push(full)
    }
  }
  return out
}

/** Test files that derive a directory from where they sit, without the helper. */
export function ownRootTests(scanRoot) {
  const bad = []
  for (const rel of TEST_DIRS) {
    const dir = join(scanRoot, rel)
    let files
    try {
      files = testFiles(dir)
    } catch {
      continue
    }
    for (const f of files) {
      const text = readFileSync(f, "utf8")
      if (OWN_LOCATION.test(text) && !text.includes(HELPER)) {
        bad.push(relative(scanRoot, f).split("\\").join("/"))
      }
    }
  }
  return bad.sort()
}

describe("tests use the shared repo-root helper", () => {
  it("no test works out the repo root from its own location (error)", () => {
    const bad = ownRootTests(root)
    assert.deepEqual(
      bad,
      [],
      "these tests compute a directory from their own file location; use " +
        'import { repoRoot } from "host/tests/support/repo-root.js" instead: ' +
        bad.join(", ")
    )
  })
})
