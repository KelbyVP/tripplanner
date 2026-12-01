/**
 * The client gate must refuse copied C++ bodies, and the server gate's
 * jscpd paths stay the hook and tool trees.
 *
 * tools/verify-ui.ps1 runs jscpd --format cpp --min-lines 20 --threshold 0
 * over kit, client, features, app, and the host channel sources. kit/vendor
 * is excluded because it is third-party source. A missing binary, a nonzero
 * exit, and an unreadable clone count all fail closed.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync, statSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const src = readFileSync(join(root, "tools/verify-ui.ps1"), "utf8")
const server = readFileSync(join(root, "tools/verify.ps1"), "utf8")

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

function comments(block) {
  return block
    .split(/\r?\n/)
    .filter((line) => line.trim().startsWith("#"))
    .join("\n")
}

function walk(dir, out = []) {
  for (const name of readdirSync(dir)) {
    const full = join(dir, name)
    if (statSync(full).isDirectory()) walk(full, out)
    else out.push(full)
  }
  return out
}

const step = src.slice(src.indexOf("$cppDupMinLines"))
const ignoreBlock = arrayBlock(src, "cppDupIgnore")

describe("the client gate refuses duplicated C++ bodies", () => {
  it("runs jscpd --format cpp at --min-lines 20 --threshold 0 (expected)", () => {
    assert.match(src, /\$cppDupMinLines\s*=\s*20\b/)
    assert.match(src, /\$cppDupThreshold\s*=\s*0\b/)
    assert.match(step, /"--format"\s*,\s*"cpp"/)
    assert.match(step, /"--min-lines"\s*,\s*"\$cppDupMinLines"/)
    assert.match(step, /"--threshold"\s*,\s*"\$cppDupThreshold"/)
  })

  it("scans the C++ trees and only the host channel sources (expected)", () => {
    assert.deepEqual(quoted(arrayBlock(src, "cppDupPaths")), [
      "kit",
      "client",
      "features",
      "app",
    ])
    assert.match(step, /\.Extension -in @\("\.h", "\.cpp"\)/)
    assert.match(step, /"host\/" \+ \$f\.Name/)
    assert.doesNotMatch(arrayBlock(src, "cppDupPaths"), /pb_hooks|host\/tests/)
  })

  it("leaves the server jscpd paths on hooks and tools (boundary)", () => {
    assert.deepEqual(quoted(arrayBlock(server, "jscpdPaths")), [
      "host/pb_hooks",
      "host/tools",
    ])
  })

  it("fails closed on a nonzero exit and on a missing binary (error)", () => {
    assert.match(step, /\$cppDupProc\.ExitCode\s*-ne\s*0[\s\S]{0,400}Write-Fail/)
    assert.match(step, /Test-Path \$cppDupExe[\s\S]{0,300}Write-Fail/)
    assert.match(step, /\$null -eq \$cppDupClones[\s\S]{0,300}Write-Fail/)
    assert.doesNotMatch(step, /\$cppDupThreshold\s*=\s*[1-9]/)
  })

  it("cites a reason for the vendor ignore and the tree is still there (edge)", () => {
    assert.ok(comments(ignoreBlock).length > 80, "the vendor ignore needs a reason")
    assert.deepEqual(quoted(ignoreBlock), ["**/kit/vendor/**"])
    const hits = walk(join(root, "kit", "vendor"))
    assert.ok(hits.length > 0, "kit/vendor is gone; the ignore has nothing to cite")
  })
})
