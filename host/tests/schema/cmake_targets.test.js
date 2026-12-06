/**
 * Two CMake targets of one name is a configure error. kit and client both
 * defined TripPlannerSync, so the second add_library never configured.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()

function cmakeFiles(dir, out) {
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    if (entry.name === "node_modules" || entry.name === "_work" || entry.name === ".git") continue
    const abs = join(dir, entry.name)
    if (entry.isDirectory()) cmakeFiles(abs, out)
    else if (entry.name === "CMakeLists.txt") out.push(abs)
  }
  return out
}

function targetNames(text) {
  const live = text.replace(/#[^\n]*/g, "")
  const names = []
  const re = /(?:qt_add_library|add_library|qt_add_executable|add_executable)\s*\(\s*([A-Za-z_][A-Za-z0-9_]*)/g
  let m
  while ((m = re.exec(live))) names.push(m[1])
  return names
}

describe("cmake target names", () => {
  it("are unique across the tree", () => {
    const seen = new Map()
    const dupes = []
    for (const file of cmakeFiles(root, [])) {
      const rel = file.slice(root.length + 1).replaceAll("\\", "/")
      for (const name of targetNames(readFileSync(file, "utf8"))) {
        if (seen.has(name)) dupes.push(`${name} in ${seen.get(name)} and ${rel}`)
        else seen.set(name, rel)
      }
    }
    assert.deepEqual(dupes, [])
  })
})
