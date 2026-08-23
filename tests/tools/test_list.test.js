/**
 * The gate's explicit test list must equal the test files on disk. Both ways.
 *
 * WHY THIS EXISTS
 * ---------------
 * `tools/verify.ps1` does not glob `tests/**` on purpose: a test file has to be
 * named before it gates anything. The cost of that decision is that a new test
 * file is invisible until someone remembers the list - and on 2026-08-22 eight
 * of them were, including every `tests/pipeline/` file that proves the
 * derivation engine works. The gate reported PASS the whole time, over work it
 * was not running.
 *
 * That is the same shape as the defect the engine exists to fix: a rule kept in
 * prose, with nothing structural behind it. So the list is checked in BOTH
 * directions:
 *
 *   on disk but not listed   the gate is green over untested code
 *   listed but not on disk   the gate dies on a path that no longer exists
 *
 * Read-only. It parses the script rather than running it.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync, statSync } from "node:fs"
import { dirname, join, relative } from "node:path"
import { fileURLToPath } from "node:url"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const verifyPath = join(root, "tools/verify.ps1")
const testsDir = join(root, "tests")

const src = readFileSync(verifyPath, "utf8")

/** Body of `$name = @( ... )`, counting nested parentheses. */
function arrayBlock(text, name) {
  const re = new RegExp("\\$" + name + "\\s*=\\s*@\\(")
  const m = re.exec(text)
  if (!m) return ""
  const open = m.index + m[0].length - 1
  let depth = 0
  for (let i = open; i < text.length; i++) {
    if (text[i] === "(") depth++
    else if (text[i] === ")") {
      depth--
      if (depth === 0) return text.slice(open + 1, i)
    }
  }
  return ""
}

function quoted(block) {
  return [...block.matchAll(/"([^"]+)"/g)].map((m) => m[1])
}

/** Every `*.test.js` under tests/, as a forward-slash path from the repo root. */
function testFilesOnDisk(dir) {
  const out = []
  for (const entry of readdirSync(dir)) {
    const full = join(dir, entry)
    if (statSync(full).isDirectory()) {
      out.push(...testFilesOnDisk(full))
      continue
    }
    if (entry.endsWith(".test.js")) {
      out.push(relative(root, full).split("\\").join("/"))
    }
  }
  return out
}

/**
 * Test files deliberately not gated yet, each with the reason it is red and
 * the work that closes it. An entry here is a promise that something is known
 * broken, so it must name a file that exists and one that the gate does not
 * already run - a stale citation fails below rather than rotting quietly.
 */
const NOT_YET_GATED = {
  "tests/tools/twin_parity.test.js":
    "Red on the asset-level half of I3, which is open (tdd-01-architecture 5, " +
    "I3 row; Wave 6). reclaimExpired / leaseExpiry / canLease and the review " +
    "and export CLI helpers are still held twice, once per twin, and six " +
    "caption tools still hand-copy the hook loader. Gate it when that lands.",
}

const listed = quoted(arrayBlock(src, "testFiles"))
const onDisk = testFilesOnDisk(testsDir)
const exempt = Object.keys(NOT_YET_GATED)

describe("the gate runs exactly the test files that exist", () => {
  it("parses a non-trivial list out of the script (expected)", () => {
    assert.ok(listed.length > 50, "could not parse $testFiles out of tools/verify.ps1")
    assert.ok(onDisk.length > 50, "could not walk tests/")
  })

  it("every test file on disk is named in the gate (expected)", () => {
    const unlisted = onDisk
      .filter((f) => !listed.includes(f) && !exempt.includes(f))
      .sort()
    assert.deepEqual(
      unlisted,
      [],
      "written but never run by the gate: " + unlisted.join(", ")
    )
  })

  it("each ungated file is still real, still ungated, and still cited (error)", () => {
    for (const f of exempt) {
      assert.ok(onDisk.includes(f), "ungated citation names no file on disk: " + f)
      assert.equal(
        listed.includes(f),
        false,
        f + " is gated now; delete its NOT_YET_GATED citation"
      )
      assert.ok(
        String(NOT_YET_GATED[f]).length > 40,
        f + " needs a reason, not a placeholder"
      )
    }
  })

  it("every file the gate names is on disk (error)", () => {
    const missing = listed.filter((f) => !onDisk.includes(f)).sort()
    assert.deepEqual(
      missing,
      [],
      "named in tools/verify.ps1 but not in the tree: " + missing.join(", ")
    )
  })

  it("names each file once (boundary)", () => {
    const seen = new Set()
    const duplicates = []
    for (const f of listed) {
      if (seen.has(f)) duplicates.push(f)
      seen.add(f)
    }
    assert.deepEqual(duplicates, [])
  })
})
