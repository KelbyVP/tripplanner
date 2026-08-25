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
    for (const m of body.matchAll(/require\(\s*[`"']([^`"']+\.js)[`"']\s*\)/g)) {
      const ref = m[1]
      if (ref.startsWith("${__hooks}/")) {
        queue.push(ref.slice("${__hooks}/".length))
        continue
      }
      const parts = (dir ? dir + "/" + ref : ref).split("/")
      const out = []
      for (const part of parts) {
        if (part === "." || part === "") continue
        if (part === "..") out.pop()
        else out.push(part)
      }
      queue.push(out.join("/"))
    }
  }
  return { reached: [...seen].sort(), missing }
}

describe("the production deploy list reaches the whole hook graph", () => {
  it("ships every file reachable from a wired half (expected)", () => {
    const { reached, missing } = requireClosure([
      "derive.pb.js",
      "artwork.pb.js",
      "caption.pb.js",
      // The access kernel is a wired half too. It was not seeded here before,
      // so a destination could keep an old denorm.pb.js against a new
      // scope_lib.js and raise on the first scoped write.
      "denorm.pb.js",
      "after_write_lib.js",
      "scope_lib.js",
      "catalog.js",
      "collection_rules.js",
    ])
    assert.deepEqual(missing, [], "a hook requires a file that is not in the tree")
    const notShipped = reached.filter((n) => !shipped.includes(n))
    assert.deepEqual(
      notShipped,
      [],
      "reachable by require but never copied to production: " + notShipped.join(", ")
    )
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
