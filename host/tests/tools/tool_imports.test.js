/**
 * Production tools do not import the test tree. Shared trip data lives in
 * kit/data/trips, and the reference-trip seed engine lives in host/tools.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readdirSync, readFileSync, statSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const tools = join(root, "host/tools")

function filesUnder(dir) {
  const out = []
  for (const name of readdirSync(dir)) {
    const abs = join(dir, name)
    if (statSync(abs).isDirectory()) out.push(...filesUnder(abs))
    else if (/\.(mjs|js|cjs)$/.test(name)) out.push(abs)
  }
  return out
}

function code(text) {
  return text.replace(/\/\*[\s\S]*?\*\//g, "").replace(/(^|[^:])\/\/[^\n]*/g, "$1")
}

describe("tools do not import the test tree", () => {
  it("no host/tools module imports host/tests (expected)", () => {
    const offenders = []
    const re = /(?:from|import|require)\s*\(?\s*["'][^"']*tests\//
    for (const abs of filesUnder(tools)) {
      const src = code(readFileSync(abs, "utf8"))
      if (re.test(src)) offenders.push(abs.slice(root.length + 1))
    }
    assert.deepEqual(offenders, [])
  })

  it("the reference trip data is the kit copy (expected)", () => {
    const data = readFileSync(join(root, "kit/data/trips/reference-trip-data.js"), "utf8")
    assert.match(data, /export const DAY_DEFS/)
    assert.match(data, /export const ESCAPE_RESERVATION/)
    const tool = readFileSync(join(tools, "seed-escape-helpers.mjs"), "utf8")
    assert.match(tool, /kit\/data\/trips\/reference-trip-data\.js/)
  })
})
