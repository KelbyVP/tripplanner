/**
 * The gate must measure every production hook and tool. A file joins that
 * set by existing in the tree, not by being named in an editor-maintained list.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readdirSync, readFileSync, statSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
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

function productionHooks() {
  return filesIn(join(root, "pb/pb_hooks"), ".js").map((n) => "pb/pb_hooks/" + n)
}

function productionToolsMjs() {
  return filesIn(join(root, "tools"), ".mjs").map((n) => "tools/" + n)
}

function nestedMeasuredTools() {
  return [
    "tools/artwork-providers/index.mjs",
    "tools/artwork-providers/fake.mjs",
    "tools/artwork-providers/sdxl-comfyui.mjs",
    "tools/caption-providers/index.mjs",
    "tools/caption-providers/fake.mjs",
    "tools/caption-providers/ollama-local.mjs",
    "tools/vendor/comfy-client.cjs",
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
  const re = /"((?:pb\/pb_hooks|tools)\/[^"]+\.(?:js|mjs|cjs))"/g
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

function globbedTools(block) {
  return /Get-ChildItem[\s\S]{0,400}(?:\$PSScriptRoot|tools)[\s\S]{0,400}\*\.mjs/i.test(
    block
  )
}

function globbedToolsRecursive(block) {
  return globbedTools(block) && /-Recurse\b/.test(block)
}

function globbedToolsCjs(block) {
  return /Get-ChildItem[\s\S]{0,400}(?:\$PSScriptRoot|tools)[\s\S]{0,400}\*\.cjs/i.test(
    block
  )
}

function isMeasured(rel, includesBlock, excludes) {
  if (excludes.has(rel)) return true
  if (quotedFiles(includesBlock).includes(rel)) return true
  if (rel.startsWith("pb/pb_hooks/") && rel.endsWith(".js") && globbedHooks(includesBlock)) {
    return true
  }
  if (!rel.startsWith("tools/")) return false
  const nested = rel.slice("tools/".length).includes("/")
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

  it("every production pb/pb_hooks/*.js file appears in the measured set (expected)", () => {
    const hooks = productionHooks()
    assert.ok(hooks.length >= 1, "pb/pb_hooks holds no .js files")
    const missing = missingFrom(hooks, includesBlock, excludes)
    assert.equal(
      missing.length,
      0,
      missing.length + " hook files missing from the measured set:\n" + missing.join("\n")
    )
  })

  it("every production tools/*.mjs file appears in the measured set (expected)", () => {
    const tools = productionToolsMjs()
    assert.ok(tools.length >= 1, "tools/ holds no .mjs files")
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
    assert.equal(globbedHooks(includesBlock), true, "hooks are not globbed from pb/pb_hooks")
    assert.equal(globbedTools(includesBlock), true, "tools are not globbed from tools/")
    assert.match(includesBlock, /\*\.cjs/)
    assert.doesNotMatch(includesBlock, /"pb\/pb_hooks\/[A-Za-z0-9_.-]+\.js"/)
    assert.doesNotMatch(includesBlock, /"tools\/[A-Za-z0-9_./-]+\.mjs"/)
  })

  it("keeps nested provider and vendor files in the measured set (edge)", () => {
    for (const f of nestedMeasuredTools()) {
      assert.equal(existsSync(join(root, f)), true, f + " is missing from the tree")
      assert.equal(isMeasured(f, includesBlock, excludes), true, f + " dropped from the measured set")
    }
  })

  it("does not require HTTP fetch wrappers when they sit on the exclude list (edge)", () => {
    const wrappers = [
      "tools/artwork-providers/comfy-http.mjs",
      "tools/caption-providers/ollama-http.mjs",
      "tools/comfy-lifecycle.mjs",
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
    assert.equal(posix("pb\\pb_hooks\\catalog.js"), "pb/pb_hooks/catalog.js")
  })

  it("names a missing production file instead of skipping it (error)", () => {
    const fakeBlock = '"pb/pb_hooks/catalog.js"'
    const missing = missingFrom(
      ["pb/pb_hooks/catalog.js", "pb/pb_hooks/scope_lib.js"],
      fakeBlock,
      new Set()
    )
    assert.deepEqual(missing, ["pb/pb_hooks/scope_lib.js"])
  })

  it("leaves the coverage floor defaults at 99 line / 95 branch (expected)", () => {
    assert.match(src, /\[double\]\$MinLineCoverage\s*=\s*99\b/)
    assert.match(src, /\[double\]\$MinBranchCoverage\s*=\s*95\b/)
  })
})
