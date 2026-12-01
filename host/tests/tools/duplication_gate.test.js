/**
 * The duplication gate must exist in tools/verify.ps1 and must not be
 * quietly droppable. Definition-of-done item 9.
 *
 * WHY THIS EXISTS
 * ---------------
 * tests/tools/twin_parity.test.js compares EXPORT NAMES between the artwork
 * and caption twins. A copy hidden behind a rename - parseWorkerFlags against
 * parseCaptionWorkerFlags - never enters the name intersection, so parity
 * cannot see it. jscpd does body-level similarity detection, which is exactly
 * that blind spot. A gate step held only in prose is the same failure this
 * branch has spent its whole life closing, so the step is asserted here:
 *
 *   the flags        --min-lines 20 --threshold 0, the numbers the DoD names
 *   the scope        the source trees the server gate owns
 *   fail closed      a nonzero jscpd exit ends the run, a missing binary too
 *   no rot           every ignore glob must still match a file on disk
 *
 * Read-only. It parses the script rather than running it.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync, statSync } from "node:fs"
import { dirname, join, relative } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const verifyPath = join(root, "tools/verify.ps1")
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

/** Comment lines inside a PowerShell array block, joined. */
function comments(block) {
  return block
    .split(/\r?\n/)
    .map((l) => l.trim())
    .filter((l) => l.startsWith("#"))
    .join(" ")
}

/** Minimal glob to regex: ** crosses separators, * does not. */
function globToRe(glob) {
  let out = ""
  for (let i = 0; i < glob.length; i++) {
    const c = glob[i]
    if (c === "*") {
      if (glob[i + 1] === "*") {
        out += ".*"
        i++
        if (glob[i + 1] === "/") i++
      } else {
        out += "[^/]*"
      }
      continue
    }
    if (c === "?") {
      out += "[^/]"
      continue
    }
    out += c.replace(/[.+^${}()|[\]\\]/g, "\\$&")
  }
  return new RegExp("^" + out + "$")
}

function walk(dir, out) {
  for (const entry of readdirSync(dir)) {
    if (entry === "node_modules" || entry === ".git") continue
    const full = join(dir, entry)
    if (statSync(full).isDirectory()) {
      walk(full, out)
      continue
    }
    out.push(relative(root, full).split("\\").join("/"))
  }
  return out
}

const treeFiles = walk(join(root, "host", "pb_hooks"), walk(join(root, "host", "tools"), []))

const scanPaths = quoted(arrayBlock(src, "jscpdPaths"))
const ignoreBlock = arrayBlock(src, "jscpdIgnore")
const ignores = quoted(ignoreBlock)

describe("the gate refuses duplicated bodies", () => {
  it("runs jscpd at --min-lines 20 --threshold 0 (expected)", () => {
    assert.match(src, /\$jscpdMinLines\s*=\s*20\b/, "min-lines is not 20")
    assert.match(src, /\$jscpdThreshold\s*=\s*0\b/, "threshold is not 0")
    assert.match(src, /"--min-lines"\s*,\s*"\$jscpdMinLines"/)
    assert.match(src, /"--threshold"\s*,\s*"\$jscpdThreshold"/)
  })

  it("scans the source trees the server gate owns (expected)", () => {
    assert.deepEqual(
      [...scanPaths].sort(),
      ["host/pb_hooks", "host/tools"],
      "unexpected jscpd scan scope: " + scanPaths.join(", ")
    )
  })

  it("pins jscpd as a devDependency so the step is reproducible (expected)", () => {
    const pkg = JSON.parse(readFileSync(join(root, "package.json"), "utf8"))
    assert.ok(
      pkg.devDependencies && pkg.devDependencies.jscpd,
      "jscpd is not pinned in package.json devDependencies"
    )
  })

  it("fails closed on a nonzero jscpd exit and on a missing binary (error)", () => {
    const step = src.slice(src.indexOf("$jscpdPaths"))
    assert.match(
      step,
      /\$dupProc\.ExitCode\s*-ne\s*0[\s\S]{0,600}Write-Fail/,
      "a nonzero jscpd exit does not reach Write-Fail"
    )
    assert.match(
      step,
      /Test-Path \$jscpdExe[\s\S]{0,300}Write-Fail/,
      "a missing jscpd binary does not reach Write-Fail"
    )
    assert.doesNotMatch(
      step,
      /ErrorAction SilentlyContinue[^\r\n]*jscpd/i,
      "the duplication step must not swallow its own errors"
    )
  })

  it("never raises the threshold above zero to pass (boundary)", () => {
    assert.doesNotMatch(
      src,
      /--threshold"\s*,\s*"[1-9]/,
      "the threshold is hard-coded above zero somewhere"
    )
    assert.doesNotMatch(src, /\$jscpdThreshold\s*=\s*[1-9]/)
  })

  it("cites a reason for every ignore and keeps none that has rotted (edge)", () => {
    assert.ok(ignoreBlock.length > 0, "could not parse $jscpdIgnore")
    assert.ok(
      comments(ignoreBlock).length > 80,
      "the ignore list needs a stated reason per entry, not a bare glob"
    )
    for (const glob of ignores) {
      const re = globToRe(glob)
      const hits = treeFiles.filter((f) => re.test(f))
      assert.ok(
        hits.length > 0,
        "ignore glob matches nothing on disk (delete it): " + glob
      )
    }
  })

  it("keeps the ignore list narrow enough to still see the twins (boundary)", () => {
    const twins = [
      "host/tools/artwork-worker-lib.mjs",
      "host/tools/caption-worker-lib.mjs",
      "host/tools/artwork-review-lib.mjs",
      "host/tools/caption-review-lib.mjs",
      "host/pb_hooks/assets/artwork_prompt_lib.js",
      "host/pb_hooks/assets/caption_lib.js",
    ]
    for (const f of twins) {
      assert.ok(treeFiles.includes(f), f + " is missing from the tree")
      for (const glob of ignores) {
        assert.equal(
          globToRe(glob).test(f),
          false,
          "ignore glob " + glob + " hides the twin " + f
        )
      }
    }
  })

  it("reports the clone count on the PASS line (expected)", () => {
    assert.match(src, /PASS[^\r\n]*clones/, "the summary line does not report clones")
  })

  it("stays ASCII, like the rest of the file (boundary)", () => {
    const bad = []
    src.split(/\r?\n/).forEach((line, i) => {
      if (/[^\x00-\x7F]/.test(line)) bad.push(i + 1 + ": " + line)
    })
    assert.deepEqual(bad, [], "non-ASCII in tools/verify.ps1:\n" + bad.join("\n"))
  })
})
