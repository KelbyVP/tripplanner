/**
 * Every pb_hooks/*.pb.js is an ENTRY SCRIPT, not a module.
 *
 * PocketBase's JSVM executes each *.pb.js at boot as a plain script: no
 * `module`, no `exports`. A `.pb.js` that says `module.exports = ...` throws
 * ReferenceError at that line on the live instance while passing every Node
 * test, because Node's require() wraps the same file as CommonJS and hands it
 * a `module` object. That is exactly what reminders_eval.pb.js did on the
 * 2026-08-25 deploy: 361 lines ran, then the export line raised, and the boot
 * log carried an error no gate had ever seen.
 *
 * The rule this file holds in place is CLAUDE.md's shape rule: a `.pb.js`
 * registers callbacks and stays thin; anything a test needs to require lives
 * in a lib. So no `.pb.js` may reference `module.exports` or `exports.` at
 * all - in code, in a string, or in a comment: the cheapest reading is the one
 * that cannot rot into an evasion.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

/**
 * Every .pb.js under pb_hooks at ANY depth. PocketBase 0.39 loads only the
 * top level, but a nested one would be dead code wearing the wired suffix,
 * and the next reorganization that flattens it would ship the defect.
 */
function pbScriptsUnder(dir, prefix) {
  const out = []
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    const rel = prefix ? prefix + "/" + entry.name : entry.name
    if (entry.isDirectory()) {
      out.push(...pbScriptsUnder(join(dir, entry.name), rel))
    } else if (entry.name.endsWith(".pb.js")) {
      out.push(rel)
    }
  }
  return out.sort()
}

const BANNED = [
  { name: "module.exports", re: /\bmodule\.exports\b/ },
  { name: "exports.", re: /\bexports\s*\./ },
]

/**
 * The C9 budget (tdd-01-architecture 2.3, and the coverage note at 460).
 *
 * A `.pb.js` runs in the JSVM, so `--experimental-test-coverage` never sees it
 * and the gate's coverage number says nothing about it. That is tolerable only
 * while a `.pb.js` holds no decisions. It stopped being tolerable when
 * `artwork.pb.js` reached 172 executable lines and `caption.pb.js` 136: status
 * transitions, lease claims, provenance freezes and the whole create-request
 * hand-stamp block sat there, and the gate reported 99.6% line coverage over a
 * tree whose two busiest lifecycle rules were measured at zero.
 *
 * 40 EXECUTABLE lines - comments and blanks do not count, because comments are
 * not what coverage misstates. A body that does not fit registers a callback
 * that calls a lib, and the lib gets tested.
 */
const MAX_PB_EXECUTABLE_LINES = 40

/** Source minus block comments, line comments and blank lines. */
function executableLines(src) {
  return src
    .replace(/\/\*[\s\S]*?\*\//g, "")
    .replace(/(^|[^:])\/\/[^\n]*/g, "$1")
    .split("\n")
    .map((line) => line.trim())
    .filter((line) => line.length > 0)
}

describe("pb_hooks entry scripts carry no CommonJS export", () => {
  it("finds the wired halves at all (error)", () => {
    // An empty sweep would pass while covering nothing - the guard class
    // this repo keeps re-finding.
    const found = pbScriptsUnder(hooksDir, "")
    assert.ok(found.length >= 5, "expected wired halves under pb_hooks, found " + found.length)
  })

  it("no *.pb.js references module.exports or exports. (expected)", () => {
    const offenders = []
    for (const rel of pbScriptsUnder(hooksDir, "")) {
      const src = readFileSync(join(hooksDir, rel), "utf8")
      for (const b of BANNED) {
        if (b.re.test(src)) offenders.push(rel + " references " + b.name)
      }
    }
    assert.deepEqual(
      offenders,
      [],
      "a .pb.js is an entry script; PocketBase defines no `module`, so these throw at boot: " +
        offenders.join("; ")
    )
  })
})

describe("pb_hooks entry scripts hold no measurable logic (C9)", () => {
  it("no *.pb.js exceeds the executable-line budget (expected)", () => {
    const over = []
    for (const rel of pbScriptsUnder(hooksDir, "")) {
      const n = executableLines(readFileSync(join(hooksDir, rel), "utf8")).length
      if (n > MAX_PB_EXECUTABLE_LINES) over.push(rel + " " + n)
    }
    assert.deepEqual(
      over,
      [],
      "the JSVM hides these lines from coverage; move the body to a lib: " +
        over.join("; ")
    )
  })

  it("counts code and not prose (edge)", () => {
    const src = [
      "/* a block",
      "   comment */",
      "",
      "onRecordCreate((e) => {",
      "  // a line comment",
      "  e.next()",
      "})",
    ].join("\n")
    assert.deepEqual(executableLines(src), [
      "onRecordCreate((e) => {",
      "e.next()",
      "})",
    ])
  })

  it("does not mistake a URL for a line comment (boundary)", () => {
    assert.deepEqual(executableLines('var u = "http://x/y"'), [
      'var u = "http://x/y"',
    ])
  })
})
