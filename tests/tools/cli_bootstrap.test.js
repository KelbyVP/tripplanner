/**
 * CLI PocketBase login lives in one module. Source defaults do not name the
 * production host.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readdirSync, readFileSync, statSync } from "node:fs"
import { dirname, join, relative } from "node:path"
import { fileURLToPath } from "node:url"
import { adminEnv } from "../../tools/artwork-cli-bootstrap.mjs"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const toolsDir = join(root, "tools")
const BOOTSTRAP = "tools/artwork-cli-bootstrap.mjs"
const HOST = /100\.102\.12\.105/
const AUTH_COPIES = [
  "tools/deliver-notices.mjs",
  "tools/register-push-token.mjs",
  "tools/seed-artwork-client.mjs",
  "tools/seed-escape-artwork.mjs",
  "tools/seed-escape-deadlines.mjs",
  "tools/seed-escape-packing.mjs",
  "tools/seed-escape-timeline.mjs",
]

function walkScripts(dir) {
  const out = []
  for (const name of readdirSync(dir)) {
    const full = join(dir, name)
    if (statSync(full).isDirectory()) out.push(...walkScripts(full))
    else if (/\.(mjs|cjs)$/.test(name)) out.push(full)
  }
  return out
}

function relPosix(full) {
  return relative(root, full).replaceAll("\\", "/")
}

describe("one module holds PocketBase authentication", () => {
  const scripts = walkScripts(toolsDir)

  it("only artwork-cli-bootstrap constructs PocketBase and authenticates (expected)", () => {
    assert.ok(scripts.length > AUTH_COPIES.length, "scan found no CLI scripts")
    let bootstrapHits = 0
    for (const full of scripts) {
      const rel = relPosix(full)
      const src = readFileSync(full, "utf8")
      if (rel === BOOTSTRAP) {
        assert.match(src, /new PocketBase/)
        assert.match(src, /authWithPassword/)
        bootstrapHits++
        continue
      }
      assert.doesNotMatch(
        src,
        /new PocketBase/,
        rel + " must not construct PocketBase"
      )
      assert.doesNotMatch(
        src,
        /authWithPassword/,
        rel + " must not authenticate itself"
      )
    }
    assert.equal(bootstrapHits, 1)
  })

  it("the seven older CLIs call connectAdmin (expected)", () => {
    for (const rel of AUTH_COPIES) {
      const src = readFileSync(join(root, rel), "utf8")
      assert.match(
        src,
        /artwork-cli-bootstrap\.mjs/,
        rel + " must import the bootstrap module"
      )
      assert.match(src, /connectAdmin\s*\(/, rel + " must call connectAdmin")
    }
  })

  it("adminEnv fails closed when TP_URL is missing (error)", () => {
    const missing = adminEnv({})
    assert.equal(missing.ok, false)
    assert.match(missing.error, /TP_URL required/)
    const noCreds = adminEnv({ TP_URL: "http://127.0.0.1:9" })
    assert.equal(noCreds.ok, false)
    assert.match(noCreds.error, /TP_ADMIN/)
  })
})

describe("CLI source defaults omit the production host", () => {
  it("tools scripts and the deliver-task script do not name 100.102.12.105 (expected)", () => {
    const files = walkScripts(toolsDir).concat(
      join(toolsDir, "register-deliver-task.ps1")
    )
    let checked = 0
    for (const full of files) {
      const src = readFileSync(full, "utf8")
      checked++
      assert.doesNotMatch(
        src,
        HOST,
        relPosix(full) + " must not name the production host"
      )
    }
    assert.ok(checked > AUTH_COPIES.length, "host scan found no files")
  })

  it("the seven copies have no host fallback (error)", () => {
    for (const rel of AUTH_COPIES) {
      const src = readFileSync(join(root, rel), "utf8")
      assert.doesNotMatch(src, HOST, rel)
      assert.doesNotMatch(src, /\|\|\s*["']https?:\/\//, rel)
    }
  })
})
