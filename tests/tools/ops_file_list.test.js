/**
 * The production hook deploy list must reach every file the descriptor and
 * AFTER_WRITE graphs touch.
 *
 * A dangling AFTER_WRITE name, or a pipeline module that never arrived, makes
 * PocketBase refuse to boot on SERVER-2019. Half a hook set bricks :8091, and
 * nothing in the repo notices, because the copy list is hand-written. This
 * file holds it to the tree instead.
 *
 * Read-only. It never contacts production and never runs the script.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { existsSync, readFileSync, readdirSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")
const opsPath = join(root, "tools/ops-occasions-artwork.ps1")

const catalog = require(join(hooksDir, "catalog.js"))
const descriptors = require(join(hooksDir, "pipeline/descriptors.js"))

const src = readFileSync(opsPath, "utf8")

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

const shipped = quoted(arrayBlock(src, "files"))
const retired = quoted(arrayBlock(src, "retired"))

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

/** Balanced-parenthesis argument text of every `name(...)` call in `body`. */
function callArgs(body, name) {
  const out = []
  const re = new RegExp("\\b" + name + "\\s*\\(", "g")
  let m
  while ((m = re.exec(body))) {
    const open = m.index + m[0].length - 1
    let depth = 0
    for (let i = open; i < body.length; i++) {
      if (body[i] === "(") depth++
      else if (body[i] === ")") {
        depth--
        if (depth === 0) {
          out.push(body.slice(open + 1, i))
          break
        }
      }
    }
  }
  return out
}

/**
 * Locally declared functions that call `require` - the JSVM/Node shims hooks
 * use, such as reminders_eval.pb.js's `hookRequire`.
 *
 * Without this the walk sees `require(__hooks + "/" + name)`, finds no literal
 * in it, and reports a file that pulls in five libraries as a leaf.
 */
function requireWrappers(body) {
  const names = new Set()
  for (const m of body.matchAll(/function\s+([A-Za-z_$][\w$]*)\s*\(/g)) {
    const open = body.indexOf("{", m.index + m[0].length)
    if (open < 0) continue
    let depth = 0
    for (let i = open; i < body.length; i++) {
      if (body[i] === "{") depth++
      else if (body[i] === "}") {
        depth--
        if (depth === 0) {
          if (body.slice(open, i).includes("require(")) names.add(m[1])
          break
        }
      }
    }
  }
  return names
}

/** Every module path named by a require, or by a require wrapper's call site. */
function moduleRefs(body) {
  const refs = []
  for (const callee of ["require", ...requireWrappers(body)]) {
    for (const arg of callArgs(body, callee)) {
      for (const q of arg.matchAll(/[`"']([^`"']*\.js)[`"']/g)) refs.push(q[1])
    }
  }
  return refs
}

/** Normalize a require target to a path under pb_hooks. */
function resolveRef(ref, dir) {
  let rel = ref
  if (rel.startsWith("${__hooks}/")) rel = rel.slice("${__hooks}/".length)
  else if (rel.startsWith("/")) rel = rel.slice(1) // `__hooks + "/name.js"`
  else rel = dir ? dir + "/" + rel : rel
  const out = []
  for (const part of rel.split("/")) {
    if (part === "." || part === "") continue
    if (part === "..") out.pop()
    else out.push(part)
  }
  const path = out.join("/")
  // A bare name inside a subdirectory resolves at the hooks root when the
  // sibling does not exist - the same fallback the JSVM makes via __hooks.
  if (dir && !existsSync(join(hooksDir, path))) {
    const bare = ref.replace(/^\.\//, "")
    if (!bare.includes("/") && existsSync(join(hooksDir, bare))) return bare
  }
  return path
}

/**
 * Every hook file reachable by `require` from a wired half, transitively.
 *
 * Hand-listing the companions is what made this list go stale: caption_lib.js
 * pulls packing_climate_pack.js for its climate bands, and a copy that stopped
 * at the obvious files would fail only later, at the first caption write. The
 * graph is read from the tree so the list cannot fall behind it.
 */
function requireClosure(seeds) {
  const seen = new Set()
  const queue = [...seeds]
  const missing = []
  while (queue.length) {
    const name = queue.shift()
    if (seen.has(name)) continue
    seen.add(name)
    const file = join(hooksDir, name)
    if (!existsSync(file)) {
      missing.push(name)
      continue
    }
    const dir = name.includes("/") ? name.slice(0, name.lastIndexOf("/")) : ""
    const body = readFileSync(file, "utf8")
      .replace(/\/\*[\s\S]*?\*\//g, "")
      .replace(/\/\/.*/g, "")
    for (const ref of moduleRefs(body)) queue.push(resolveRef(ref, dir))
  }
  return { reached: [...seen].sort(), missing }
}

/** The roots of the deploy graph: every wired half, plus the shared kernel. */
function walkRoots() {
  return [
    ...wiredHalves().filter((n) => !(n in EXEMPT_WIRED)),
    // Not `.pb.js`, but loaded by the kernel on every scoped write.
    "after_write_lib.js",
    "scope_lib.js",
    "catalog.js",
    "collection_rules.js",
  ]
}

describe("the production deploy list reaches the whole hook graph", () => {
  it("ships every file reachable from a wired half (expected)", () => {
    const { reached, missing } = requireClosure(walkRoots())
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
    for (const home of ["scope_lib.js", "after_write_lib.js"]) {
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
    for (const sub of ["pipeline", "dispatch"]) {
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
    ])
    for (const name of retired) {
      assert.equal(existsSync(join(hooksDir, name)), false, name + " is still in the tree")
      assert.equal(shipped.includes(name), false, name + " is both shipped and retired")
    }
  })

  it("touches no production path other than the hooks directory (error)", () => {
    assert.match(src, /\$dst = "Z:\\Dad\\Coding\\TripPlanner\\pb\\pb_hooks"/)
    assert.doesNotMatch(src, /pb_data/)
    assert.doesNotMatch(src, /8091/)
    assert.doesNotMatch(src, /8090/)
    assert.doesNotMatch(src, /100\.102\.12\.105/)
  })
})
