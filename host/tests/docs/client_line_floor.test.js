/**
 * The client gate keeps its line floor and stays ASCII.
 *
 * WHY THIS EXISTS
 * ---------------
 * CLAUDE.md and the header of tools/verify-ui.ps1 both say the client line
 * floor is 99, and that the default in the file must not be lowered to turn a
 * red gate green. The server script's floor is already checked. This file's
 * default was not.
 *
 * The same header says the script is ASCII only. Windows PowerShell 5.1 reads
 * a BOM-less file as ANSI, so one non-ASCII byte breaks parsing. The server
 * gate script already has that check. This client gate script did not.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const rel = "tools/verify-ui.ps1"

describe("client gate floor", () => {
  it("keeps the line-coverage default at 99", () => {
    const src = readFileSync(join(root, rel), "utf8")
    assert.match(src, /\[double\]\$MinLineCoverage\s*=\s*99\b/)
  })

  it("stays ASCII so Windows PowerShell 5.1 can parse it", () => {
    const buf = readFileSync(join(root, rel))
    const bad = []
    for (let i = 0; i < buf.length; i++) {
      if (buf[i] > 127) bad.push(i)
    }
    assert.deepEqual(bad, [])
  })
})
