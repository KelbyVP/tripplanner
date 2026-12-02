/**
 * The production hook deploy list must reach every file the descriptor and
 * AFTER_WRITE graphs touch.
 *
 * A dangling AFTER_WRITE name, or a pipeline module that never arrived, makes
 * PocketBase refuse to boot on SERVER-2019. Half a hook set bricks :8091, and
 * nothing in the repo notices, because the copy list is hand-written. This
 * file holds it to the tree instead.
 *
 * The parsers live in host/tools/lib/ops-deploy-list.mjs so the coverage floor
 * measures them and so the regression cases below can drive the walk against
 * tests/fixtures/ops-walk instead of host/pb_hooks.
 *
 * Read-only. It never contacts production and never runs the script.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { existsSync, readFileSync, readdirSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"
import {
  arrayBlock,
  moduleRefs,
  quotedNames,
  requireClosure,
  stripJsComments,
  stripPsComments,
} from "../../tools/lib/ops-deploy-list.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")
const opsPath = join(root, "host/tools/ops-occasions-artwork.ps1")
const fixtureDir = join(root, "host/tests/fixtures/ops-walk")

const catalog = require(join(hooksDir, "catalog.js"))
const descriptors = require(join(hooksDir, "pipeline/descriptors.js"))

const src = readFileSync(opsPath, "utf8")
// PowerShell comments are stripped before any name is read: a line disabled
// with `#` is a file the deploy no longer copies, whatever it still quotes.
const psSrc = stripPsComments(src)

const shipped = quotedNames(arrayBlock(psSrc, "files"))
const retired = quotedNames(arrayBlock(psSrc, "retired"))

/** Every pipeline module, from the tree, not from a second hand-kept list. */
function pipelineModules() {
  return readdirSync(join(hooksDir, "pipeline"))
    .filter((n) => n.endsWith(".js"))
    .sort()
    .map((n) => "pipeline/" + n)
}

/**
 * Every wired half on disk. A `.pb.js` is by definition a file PocketBase
 * loads and runs, so every one of them is a root of the deploy graph.
 *
 * Read from the tree, never hand-listed: a root set that omits a wired half
 * makes this whole test read as covered while covering nothing. That is how
 * reminders_eval.pb.js - rewritten by the author-admission fix - stayed absent
 * from the deploy list with the closure walk green beside it.
 */
function wiredHalves() {
  return readdirSync(hooksDir)
    .filter((n) => n.endsWith(".pb.js"))
    .sort()
}

/**
 * A `.pb.js` deliberately kept out of the deploy, name -> cited reason.
 *
 * Empty on purpose. An entry here excuses a wired half from the walk, so each
 * one must name a file that is still on disk; the assertion below fails on an
 * entry that no longer matches, so the list cannot rot into a blanket excuse.
 */
const EXEMPT_WIRED = {}

/** The roots of the deploy graph: every wired half, plus the shared kernel. */
function walkRoots() {
  return [
    ...wiredHalves().filter((n) => !(n in EXEMPT_WIRED)),
    // Not `.pb.js`, but loaded by the kernel on every scoped write.
    "shared/after_write_lib.js",
    "shared/scope_lib.js",
    "catalog.js",
    "collection_rules.js",
  ]
}

describe("the production deploy list reaches the whole hook graph", () => {
  it("ships every file reachable from a wired half (expected)", () => {
    const { reached, missing } = requireClosure(walkRoots(), hooksDir)
    assert.deepEqual(missing, [], "a hook requires a file that is not in the tree")
    const notShipped = reached.filter((n) => !shipped.includes(n))
    assert.deepEqual(
      notShipped,
      [],
      "reachable by require but never copied to production: " + notShipped.join(", ")
    )
  })

  it("roots the walk at every .pb.js on disk (expected)", () => {
    const halves = wiredHalves()
    assert.ok(halves.length > 0, "no wired half found under pb_hooks")
    const roots = walkRoots()
    for (const n of halves) {
      if (n in EXEMPT_WIRED) continue
      assert.ok(roots.includes(n), n + " is a wired half but not a root of the walk")
    }
  })

  it("ships every wired half itself, not only what it requires (expected)", () => {
    // reminders_eval.pb.js was rewritten by the author-admission fix and named
    // by no ops script. A destination running the new kernel beside the old
    // evaluator deletes a cutover task and then fails its re-create.
    for (const n of wiredHalves()) {
      if (n in EXEMPT_WIRED) continue
      assert.ok(shipped.includes(n), n + " is a wired half that is never deployed")
    }
  })

  it("keeps no exemption for a file that left the tree (error)", () => {
    for (const [name, reason] of Object.entries(EXEMPT_WIRED)) {
      assert.equal(
        existsSync(join(hooksDir, name)),
        true,
        name + " is exempted from the deploy walk but is not in the tree"
      )
      assert.ok(
        typeof reason === "string" && reason.length > 0,
        name + " is exempted with no cited reason"
      )
      assert.equal(
        shipped.includes(name),
        false,
        name + " is both exempted and shipped"
      )
    }
  })

  it("names the wired half and every pipeline module (expected)", () => {
    assert.ok(shipped.length > 0, "could not parse $files out of the ops script")
    assert.ok(shipped.includes("derive.pb.js"), "the wired half is not deployed")
    for (const mod of pipelineModules()) {
      assert.ok(shipped.includes(mod), mod + " is missing from the deploy list")
    }
  })

  it("names every module the descriptors reach (expected)", () => {
    for (const d of descriptors.ENQUEUE) {
      assert.ok(shipped.includes(d.packModule), d.packModule + " is missing")
      assert.ok(shipped.includes(d.promptModule), d.promptModule + " is missing")
    }
    // contract.js reads the autodate names from collection_rules.js.
    assert.ok(shipped.includes("collection_rules.js"))
    assert.ok(shipped.includes("catalog.js"))
  })

  it("names every file an AFTER_WRITE check body could live in (expected)", () => {
    assert.ok(Object.keys(catalog.AFTER_WRITE).length > 0)
    for (const home of ["shared/scope_lib.js", "shared/after_write_lib.js"]) {
      assert.ok(shipped.includes(home), home + " is missing from the deploy list")
    }
  })

  it("ships the kernel and its dispatch module together (expected)", () => {
    // gap S3 split the routing engine out of scope_lib.js. Half of that pair
    // on the destination bricks :8091 on the first scoped write, which is a
    // deploy failure with no test behind it unless it is asserted here.
    for (const name of ["denorm.pb.js", "dispatch/after_write.js"]) {
      assert.ok(shipped.includes(name), name + " is missing from the deploy list")
    }
    assert.match(
      src,
      /"pipeline",\s*"dispatch"/,
      "the deploy must create pb_hooks/dispatch on the destination"
    )
  })

  it("ships every module under a pb_hooks subdirectory (expected)", () => {
    // A hand-kept list cannot see a new subdirectory. Read them from the tree.
    for (const sub of ["pipeline", "dispatch", "shared", "routes", "packing", "reminders", "assets", "entry", "cash", "intown"]) {
      const names = readdirSync(join(hooksDir, sub)).filter((n) => n.endsWith(".js"))
      assert.ok(names.length > 0, sub + " holds no module")
      for (const n of names) {
        assert.ok(shipped.includes(sub + "/" + n), sub + "/" + n + " is not deployed")
      }
    }
  })

  it("every listed file is on disk (expected)", () => {
    for (const name of shipped) {
      assert.equal(
        existsSync(join(hooksDir, name.replace(/\//g, "/"))),
        true,
        name + " is listed but not in the tree"
      )
    }
  })

  it("removes the retired per-subject hooks instead of leaving them live (edge)", () => {
    assert.deepEqual(retired.sort(), [
      "days_artwork.pb.js",
      "days_artwork_lib.js",
      "days_caption.pb.js",
      "days_caption_lib.js",
      "occasions_artwork.pb.js",
      "occasions_artwork_lib.js",
      "occasions_caption.pb.js",
      // The evaluator body, renamed to reminders_eval_io.js: as a .pb.js its
      // module.exports raised ReferenceError at boot (2026-08-25).
      "reminders_eval.pb.js",
    ])
    for (const name of retired) {
      assert.equal(existsSync(join(hooksDir, name)), false, name + " is still in the tree")
      assert.equal(shipped.includes(name), false, name + " is both shipped and retired")
    }
  })

  it("touches no production path other than the hooks directory (error)", () => {
    assert.match(src, /Get-TripPlannerPbDir/)
    assert.match(src, /"pb_hooks"/)
    assert.doesNotMatch(src, /pb_data/)
    assert.doesNotMatch(src, /8091/)
    assert.doesNotMatch(src, /8090/)
    assert.doesNotMatch(src, /100\.102\.12\.105/)
  })
})

describe("the deploy walk reads the require shapes an author may write", () => {
  it("reaches a library loaded through an arrow-expression shim (expected)", () => {
    // `const hookRequire = (name) => require(__hooks + "/" + name)` is not a
    // `function NAME(` declaration. A walk that keys on recognized callee names
    // reported arrow.pb.js as a leaf, so its lib was never demanded of $files,
    // the deploy shipped a wired half without its load-time dependency, and
    // PocketBase refused to boot on the next restart.
    const { reached, missing } = requireClosure(["arrow.pb.js"], fixtureDir)
    assert.deepEqual(missing, [])
    assert.ok(reached.includes("arrow_lib.js"), "arrow shim read as a leaf: " + reached.join(", "))
  })

  it("reaches libraries loaded through function-expression shims (expected)", () => {
    // `var hookRequire = function (name)` and `module.exports.load = function`
    // fail the same declaration regex.
    const { reached, missing } = requireClosure(["assigned.pb.js"], fixtureDir)
    assert.deepEqual(missing, [])
    for (const n of ["assigned_lib.js", "arrow_lib.js"]) {
      assert.ok(reached.includes(n), n + " not reached: " + reached.join(", "))
    }
  })

  it("still fails on a literal require of a file that is not on disk (error)", () => {
    const { missing } = requireClosure(["dangling.pb.js"], fixtureDir)
    assert.deepEqual(missing, ["absent_lib.js"])
  })

  it("does not turn a quoted name that is no file into a failure (edge)", () => {
    // The walk over-approximates on purpose: a spurious match may only demand
    // an extra file in $files, never invent a missing one.
    const { reached, missing } = requireClosure(["mention.pb.js"], fixtureDir)
    assert.deepEqual(missing, [])
    assert.deepEqual(reached, ["mention.pb.js"])
  })

  it("collects a quoted .js name from any call site, not a known callee (edge)", () => {
    const body = stripJsComments(
      'const load = (n) => require(__hooks + "/" + n)\nload("shared/scope_lib.js")\n'
    )
    const refs = moduleRefs(body)
    assert.ok(
      [...refs.required, ...refs.mentioned].includes("shared/scope_lib.js"),
      "shim call site not seen"
    )
  })

  it("ignores a require inside a comment (edge)", () => {
    const body = stripJsComments('// require("ghost_lib.js")\n/* require("g2.js") */\n')
    const refs = moduleRefs(body)
    assert.deepEqual([...refs.required, ...refs.mentioned], [])
  })
})

describe("the deploy list parser reads PowerShell as PowerShell", () => {
  it("does not count a commented-out file as shipped (error)", () => {
    // Disabling one Copy-Item during an ops debug is routine. PowerShell skips
    // the line; a parser that reads the quoted name anyway keeps the guard
    // green while the destination loses reminders_util.js and :8091 refuses to
    // boot on the two evaluator halves that require it.
    const disabled = src.replace('  "reminders_util.js",', '  # "reminders_util.js",')
    assert.notEqual(disabled, src, "the fixture edit matched no line in the ops script")
    const names = quotedNames(arrayBlock(stripPsComments(disabled), "files"))
    assert.equal(
      names.includes("reminders_util.js"),
      false,
      "a commented-out entry still reads as shipped"
    )
    assert.ok(names.includes("shared/scope_lib.js"), "the strip ate live entries too")
  })

  it("does not read a filename out of a prose comment (edge)", () => {
    const text = '$files = @(\n  # ships "ghost_lib.js" one day\n  "real_lib.js"\n)\n'
    assert.deepEqual(quotedNames(arrayBlock(stripPsComments(text), "files")), ["real_lib.js"])
  })

  it("returns nothing for an array that is not in the script (edge)", () => {
    assert.equal(arrayBlock(psSrc, "nosucharray"), "")
    assert.deepEqual(quotedNames(arrayBlock(psSrc, "nosucharray")), [])
  })

  it("returns nothing for an unterminated array (error)", () => {
    assert.equal(arrayBlock('$files = @(\n  "a.js",\n', "files"), "")
  })
})
