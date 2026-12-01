/**
 * The gate must measure every production hook and tool. A file joins that
 * set by existing in the tree, not by being named in an editor-maintained list.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readdirSync, readFileSync, statSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const verifyPath = join(root, "tools/verify.ps1")

function posix(rel) {
  return rel.replace(/\\/g, "/")
}

function filesIn(dir, ext) {
  return readdirSync(dir)
    .filter((name) => name.endsWith(ext) && statSync(join(dir, name)).isFile())
    .map((name) => name)
    .sort()
}

/**
 * Every .js under host/pb_hooks, subdirectories included. A hook that moves into
 * pipeline/ or dispatch/ is still production code; a scan that stops at the top
 * level would let a split quietly drop it out of the measured set.
 */
function filesUnder(dir, ext, prefix) {
  const out = []
  for (const name of readdirSync(dir).sort()) {
    const full = join(dir, name)
    if (statSync(full).isDirectory()) {
      if (name === "node_modules") continue
      out.push(...filesUnder(full, ext, prefix + name + "/"))
    } else if (name.endsWith(ext)) {
      out.push(prefix + name)
    }
  }
  return out
}

function productionHooks() {
  return filesUnder(join(root, "host/pb_hooks"), ".js", "host/pb_hooks/")
}

function nestedMeasuredHooks() {
  return ["host/pb_hooks/dispatch/after_write.js", "host/pb_hooks/pipeline/enqueue.js"]
}

function productionToolsMjs() {
  return filesIn(join(root, "host/tools"), ".mjs").map((n) => "host/tools/" + n)
}

function nestedMeasuredTools() {
  return [
    "host/tools/artwork-providers/index.mjs",
    "host/tools/artwork-providers/fake.mjs",
    "host/tools/artwork-providers/sdxl-comfyui.mjs",
    "host/tools/caption-providers/index.mjs",
    "host/tools/caption-providers/fake.mjs",
    "host/tools/caption-providers/ollama-local.mjs",
    "host/tools/walk-providers/index.mjs",
    "host/tools/walk-providers/fake.mjs",
    "host/tools/walk-providers/geodesic.mjs",
    "host/tools/walk-providers/ollama-local.mjs",
  ]
}

/** Body of `$name = @( ... )`, counting nested parentheses. */
function arrayBlock(src, name) {
  const re = new RegExp("\\$" + name + "\\s*=\\s*@\\(")
  const m = re.exec(src)
  if (!m) return ""
  const open = m.index + m[0].length - 1
  let depth = 0
  for (let i = open; i < src.length; i++) {
    if (src[i] === "(") depth++
    else if (src[i] === ")") {
      depth--
      if (depth === 0) return src.slice(open + 1, i)
    }
  }
  return ""
}

function quotedFiles(block) {
  const out = []
  const re = /"((?:host\/pb_hooks|host\/tools)\/[^"]+\.(?:js|mjs|cjs))"/g
  let m
  while ((m = re.exec(block)) !== null) out.push(m[1])
  return out
}

function exactExcludes(src) {
  const block = arrayBlock(src, "coverageExcludes")
  const out = new Set()
  const re = /"([^"]+)"/g
  let m
  while ((m = re.exec(block)) !== null) {
    if (!m[1].includes("*")) out.add(m[1])
  }
  return out
}

function globbedHooks(block) {
  return /Get-ChildItem[\s\S]{0,400}(?:\$HookDir|pb[_\\/]hooks)[\s\S]{0,400}\*\.js/i.test(
    block
  )
}

/** The one Get-ChildItem statement that globs the hooks, on its own line. */
function hookGlobStatement(block) {
  const m = /Get-ChildItem[^\r\n]*(?:\$HookDir|pb[_\\/]hooks)[^\r\n]*/i.exec(block)
  return m ? m[0] : ""
}

function globbedHooksRecursive(block) {
  return globbedHooks(block) && /-Recurse\b/.test(hookGlobStatement(block))
}

function globbedTools(block) {
  return /Get-ChildItem[\s\S]{0,400}(?:\$HostTools|host\\tools|host\/tools)[\s\S]{0,400}\*\.mjs/i.test(
    block
  )
}

function globbedToolsRecursive(block) {
  return globbedTools(block) && /-Recurse\b/.test(block)
}

function globbedToolsCjs(block) {
  return /Get-ChildItem[\s\S]{0,400}(?:\$HostTools|host\\tools|host\/tools)[\s\S]{0,400}\*\.cjs/i.test(
    block
  )
}

function isMeasured(rel, includesBlock, excludes) {
  if (excludes.has(rel)) return true
  if (quotedFiles(includesBlock).includes(rel)) return true
  if (rel.startsWith("host/pb_hooks/") && rel.endsWith(".js") && globbedHooks(includesBlock)) {
    const nested = rel.slice("host/pb_hooks/".length).includes("/")
    return !nested || globbedHooksRecursive(includesBlock)
  }
  if (!rel.startsWith("host/tools/")) return false
  const nested = rel.slice("host/tools/".length).includes("/")
  if (rel.endsWith(".mjs")) {
    if (!globbedTools(includesBlock)) return false
    return !nested || globbedToolsRecursive(includesBlock)
  }
  if (rel.endsWith(".cjs")) {
    if (!globbedToolsCjs(includesBlock)) return false
    return !nested || globbedToolsRecursive(includesBlock)
  }
  return false
}

function missingFrom(files, includesBlock, excludes) {
  return files.filter((f) => !isMeasured(f, includesBlock, excludes))
}

describe("coverage include list matches the production tree", () => {
  const src = readFileSync(verifyPath, "utf8")
  const includesBlock = arrayBlock(src, "coverageIncludes")
  const excludes = exactExcludes(src)

  it("every production host/pb_hooks/*.js file appears in the measured set (expected)", () => {
    const hooks = productionHooks()
    assert.ok(hooks.length >= 1, "host/pb_hooks holds no .js files")
    const missing = missingFrom(hooks, includesBlock, excludes)
    assert.equal(
      missing.length,
      0,
      missing.length + " hook files missing from the measured set:\n" + missing.join("\n")
    )
  })

  it("every production host/tools/*.mjs file appears in the measured set (expected)", () => {
    const tools = productionToolsMjs()
    assert.ok(tools.length >= 1, "host/tools/ holds no .mjs files")
    const missing = missingFrom(tools, includesBlock, excludes)
    assert.equal(
      missing.length,
      0,
      missing.length + " tool files missing from the measured set:\n" + missing.join("\n")
    )
  })

  it("builds $coverageIncludes from the tree, not a hand-written file list (expected)", () => {
    assert.ok(includesBlock.length > 0, "could not parse $coverageIncludes")
    assert.match(includesBlock, /Get-ChildItem/)
    assert.equal(globbedHooks(includesBlock), true, "hooks are not globbed from host/pb_hooks")
    assert.equal(globbedTools(includesBlock), true, "tools are not globbed from host/tools/")
    assert.match(includesBlock, /\*\.cjs/)
    assert.doesNotMatch(includesBlock, /"pb\/pb_hooks\/[A-Za-z0-9_.-]+\.js"/)
    assert.doesNotMatch(includesBlock, /"host\/tools\/[A-Za-z0-9_./-]+\.mjs"/)
  })

  it("measures hooks that live in a pb_hooks subdirectory (edge)", () => {
    // The S3 split moved the AFTER_WRITE engine out of scope_lib.js and into
    // dispatch/. A top-level-only glob would have dropped those lines out of
    // the coverage denominator without failing anything - the split would have
    // raised the reported number by measuring less.
    for (const f of nestedMeasuredHooks()) {
      assert.equal(existsSync(join(root, f)), true, f + " is missing from the tree")
      assert.equal(isMeasured(f, includesBlock, excludes), true, f + " dropped from the measured set")
    }
    assert.equal(
      globbedHooksRecursive(includesBlock),
      true,
      "the pb_hooks glob does not recurse, so dispatch/ and pipeline/ are unmeasured"
    )
  })

  it("reads a non-recursive hooks glob as leaving subdirectories unmeasured (boundary)", () => {
    const flat = 'Get-ChildItem $HookDir -Filter "*.js" -File | ForEach-Object {'
    assert.equal(globbedHooks(flat), true)
    assert.equal(globbedHooksRecursive(flat), false)
    assert.equal(isMeasured("host/pb_hooks/catalog.js", flat, new Set()), true)
    assert.equal(isMeasured("host/pb_hooks/dispatch/after_write.js", flat, new Set()), false)
  })

  it("keeps nested provider and vendor files in the measured set (edge)", () => {
    for (const f of nestedMeasuredTools()) {
      assert.equal(existsSync(join(root, f)), true, f + " is missing from the tree")
      assert.equal(isMeasured(f, includesBlock, excludes), true, f + " dropped from the measured set")
    }
  })

  it("does not require HTTP fetch wrappers when they sit on the exclude list (edge)", () => {
    const wrappers = [
      "host/tools/artwork-providers/comfy-http.mjs",
      // Ollama's fetch wrapper was never caption's: the walk provider asks the
      // same daemon the same way, so it sits at the host/tools/ root now and both
      // providers import it.
      "host/tools/provider-ollama-http.mjs",
      "host/tools/comfy-lifecycle.mjs",
    ]
    for (const f of wrappers) {
      assert.equal(existsSync(join(root, f)), true, f)
      assert.ok(
        excludes.has(f) || isMeasured(f, includesBlock, excludes),
        f + " is neither measured nor excluded"
      )
    }
  })

  it("counts .pb.js as production and skips package.json (boundary)", () => {
    const hooks = productionHooks()
    assert.ok(
      hooks.some((f) => f.endsWith(".pb.js")),
      "the tree holds no .pb.js files; the scan is not doing its job"
    )
    assert.ok(!hooks.some((f) => f.endsWith("package.json")))
    assert.equal(posix("host\\pb_hooks\\catalog.js"), "host/pb_hooks/catalog.js")
  })

  it("names a missing production file instead of skipping it (error)", () => {
    const fakeBlock = '"host/pb_hooks/catalog.js"'
    const missing = missingFrom(
      ["host/pb_hooks/catalog.js", "host/pb_hooks/shared/scope_lib.js"],
      fakeBlock,
      new Set()
    )
    assert.deepEqual(missing, ["host/pb_hooks/shared/scope_lib.js"])
  })

  it("leaves the coverage floor defaults at 99 line / 94 branch (expected)", () => {
    assert.match(src, /\[double\]\$MinLineCoverage\s*=\s*99\b/)
    // 94, not the 95 CLAUDE.md names, because the branch NUMBER changed and the
    // standard did not. Defect D-20: node merged the per-test-file coverage
    // files in pid order and kept whichever shape of a function it read first,
    // so its branch column moved between 95.00 and 95.04 on an unchanged tree
    // and usually reported the coarsest shape measured. The gate now merges the
    // same raw data itself, finest shape wins, counts resolved by containment -
    // reproducible and stricter. The tree that scored 95.02 under node scores
    // 94.10 under it, every run - three consecutive runs of that tree are
    // quoted in the D-20 commit. (This comment read 94.03 when it landed, a
    // number measured before packing_validate.js was brought up to the floor in
    // the same commit; the three quoted PASS lines are the ones that count.)
    assert.match(src, /\[double\]\$MinBranchCoverage\s*=\s*94\b/)
  })

  it("keeps the reason for the branch floor beside it, so it cannot drift down quietly", () => {
    // The guard above is only a number. A lowering with no reason attached is
    // the move this test exists to stop, so the reason has to be in the file.
    assert.match(src, /D-20/)
    assert.match(src, /coverage-branches\.mjs/)
  })
})
