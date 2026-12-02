/**
 * Ticket 52. verify-ui.ps1 dot-sources the gate, toolchain, build, and
 * coverage scripts. The walk-pack checker no longer carries its self-test.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

describe("verify-ui module split", () => {
  it("dot-sources the content gate, toolchain, build, and coverage (expected)", () => {
    const orchestrator = read("tools/verify-ui.ps1")
    for (const rel of [
      "gates\\ui-static.ps1",
      "gates\\ui-content.ps1",
      "toolchain.ps1",
      "build.ps1",
      "coverage.ps1",
    ]) {
      assert.ok(
        orchestrator.includes(`. (Join-Path $PSScriptRoot "${rel}")`),
        "verify-ui.ps1 does not dot-source " + rel
      )
    }
  })

  it("reads caption length limits from the voice pack (expected)", () => {
    const content = read("tools/gates/ui-content.ps1")
    assert.match(content, /caption_voice\\packs\\2026\.08\.1\.json/)
    assert.match(content, /\$captionVoice\.min_words/)
    assert.match(content, /\$captionVoice\.max_words/)
    assert.match(content, /\$captionVoice\.max_chars/)
    assert.doesNotMatch(content, /over 28 chars/)
    assert.doesNotMatch(content, /-lt 4 -or \$words\.Count -gt 6/)
  })

  it("moved Invoke-SelfTest out of the walk pack checker (expected)", () => {
    const checker = read("client/tools/walk_pack_check.ps1")
    const selfTest = read("client/tools/tst_walk_pack_check.ps1")
    assert.equal(checker.includes("function Invoke-SelfTest"), false)
    assert.equal(checker.includes("[switch]$SelfTest"), false)
    assert.equal(selfTest.includes("function Invoke-SelfTest"), true)
    assert.match(selfTest, /walk_pack_check\.ps1/)
    assert.doesNotMatch(checker, /require\(|node:/)
    assert.doesNotMatch(selfTest, /require\(|node:/)
  })
})
