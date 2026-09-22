/**
 * The Server gate must obtain pocketbase.exe 0.39.5 on a clean runner.
 *
 * WHY THIS EXISTS
 * ---------------
 * `host/pocketbase.exe` is gitignored. `tools/verify.ps1` starts a local
 * PocketBase through `Start-LocalPocketBase`, which threw
 *
 *   pocketbase.exe missing at ...\host\pocketbase.exe - download 0.39.5 into pb\
 *
 * the moment `Test-Path` failed. A clean GitHub Actions checkout never has
 * the binary, so the Server step died there and Client was skipped.
 *
 * A clean runner is a supported state. The spin-up downloads the pinned
 * 0.39.5 windows_amd64 release into the path the gate passes, then asserts
 * the exe exists. A file already on disk is left alone.
 *
 * Read-only. PowerShell is not loadable from node:test, so this parses
 * `host/tools/pb-local.ps1` the same way `local_instance.test.js` does.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const PB_LOCAL = "host/tools/pb-local.ps1"
const VERIFY = "tools/verify.ps1"

function read(rel) {
  return readFileSync(join(root, rel), "utf8")
}

const src = read(PB_LOCAL)
const gate = read(VERIFY)

const PINNED_ZIP = "pocketbase_0.39.5_windows_amd64.zip"
const PINNED_URL =
  "https://github.com/pocketbase/pocketbase/releases/download/v0.39.5/" +
  PINNED_ZIP
const PINNED_SHA =
  "2da1b17debb29c969765cf60cbd466b32f4d425d551396354da6bf3997de2a02"

describe("the Server gate obtains pocketbase.exe 0.39.5", () => {
  it("downloads 0.39.5 before asserting the exe is present (expected)", () => {
    const ensureAt = src.indexOf("function Ensure-LocalPocketBase")
    const startAt = src.indexOf("function Start-LocalPocketBase")
    const startBody = src.slice(startAt)
    const callAt = startBody.indexOf("Ensure-LocalPocketBase -PbExe")
    const missingAt = startBody.indexOf("pocketbase.exe missing at")
    assert.ok(ensureAt >= 0, "pb-local.ps1 has no Ensure-LocalPocketBase")
    assert.ok(startAt >= 0, "pb-local.ps1 has no Start-LocalPocketBase")
    assert.ok(
      callAt >= 0,
      "Start-LocalPocketBase no longer calls Ensure-LocalPocketBase"
    )
    assert.ok(
      missingAt >= 0 && callAt < missingAt,
      "the download no longer precedes the missing-exe throw"
    )
  })

  it("pins the official 0.39.5 windows amd64 zip (expected)", () => {
    assert.match(src, new RegExp(PINNED_ZIP.replace(/\./g, "\\.")))
    assert.match(
      src,
      /github\.com\/pocketbase\/pocketbase\/releases\/download\/v0\.39\.5/
    )
    assert.ok(src.includes(PINNED_URL), "the pinned URL drifted")
  })

  it("refuses an unpinned or mismatched download (error)", () => {
    assert.match(src, /Get-FileHash/)
    assert.match(src, /sha256 mismatch/)
    assert.ok(src.includes(PINNED_SHA), "the official windows amd64 pin is gone")
  })

  it("leaves a present exe alone (edge)", () => {
    const bodyStart = src.indexOf("function Ensure-LocalPocketBase")
    const bodyEnd = src.indexOf("function Start-LocalPocketBase", bodyStart + 1)
    const body = src.slice(bodyStart, bodyEnd)
    assert.match(
      body,
      /if\s+\(Test-Path\s+\$PbExe\)\s*\{\s*return\s*\}/,
      "Ensure-LocalPocketBase no longer returns when the exe is already there"
    )
  })

  it("writes the exe at the path the gate passes and leaves no zip (boundary)", () => {
    assert.match(src, /\.part/)
    assert.match(src, /Expand-Archive/)
    assert.match(src, /Copy-Item[^\r\n]*\$PbExe/)
    const bodyStart = src.indexOf("function Ensure-LocalPocketBase")
    const bodyEnd = src.indexOf("function Start-LocalPocketBase", bodyStart + 1)
    const body = src.slice(bodyStart, bodyEnd)
    assert.match(
      body,
      /Remove-Item/,
      "the download work directory is never cleaned up"
    )
  })

  it("the gate still starts PocketBase through the one spin-up (expected)", () => {
    assert.match(gate, /Start-LocalPocketBase/)
    assert.doesNotMatch(
      gate,
      /pocketbase_0\.39\.5_windows_amd64/,
      "tools/verify.ps1 has grown a second download"
    )
  })
})
