/**
 * tools/verify-ui.ps1 used to print FAIL and then exit 0. Windows PowerShell
 * 5.1 does not stop a powershell.exe -File script when a function or a
 * dot-sourced file calls `exit 1`; the statement returns, later steps still
 * run, and the orchestrator printed PASS. Write-Fail must throw, the success
 * path must be gated on $script:UiFailed, and a live -File probe of the
 * shipped function must exit nonzero.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, writeFileSync, mkdtempSync, rmSync } from "node:fs"
import { spawnSync } from "node:child_process"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const verifyUi = readFileSync(join(root, "tools/verify-ui.ps1"), "utf8")
const dotted = [
  "tools/gates/ui-static.ps1",
  "tools/gates/ui-content.ps1",
  "tools/toolchain.ps1",
  "tools/build.ps1",
  "tools/coverage.ps1",
]

function writeFailBody(src) {
  const start = src.indexOf("function Write-Fail")
  assert.ok(start >= 0, "Write-Fail is missing")
  const open = src.indexOf("{", start)
  let depth = 0
  for (let i = open; i < src.length; i++) {
    if (src[i] === "{") depth++
    else if (src[i] === "}") {
      depth--
      if (depth === 0) return src.slice(start, i + 1)
    }
  }
  throw new Error("Write-Fail has no closing brace")
}

describe("verify-ui fails closed on FAIL", () => {
  it("Write-Fail sets the flag and throws, because exit would not stop -File (error)", () => {
    const body = writeFailBody(verifyUi)
    assert.match(body, /\$script:UiFailed\s*=\s*\$true/)
    assert.match(body, /throw\s+"VERIFY-UI FAIL"/)
    assert.equal(/\bexit\b/.test(body), false, "Write-Fail still calls exit")
  })

  it("exit 0 is gated on the fail flag (error)", () => {
    const guard = verifyUi.lastIndexOf("if ($script:UiFailed)")
    const exit0 = verifyUi.lastIndexOf("exit 0")
    assert.ok(guard >= 0, "missing $script:UiFailed guard")
    assert.ok(exit0 > guard, "exit 0 is not after the UiFailed guard")
  })

  it("dot-sourced helpers do not call exit; they go through Write-Fail (error)", () => {
    for (const rel of dotted) {
      const text = readFileSync(join(root, rel), "utf8")
      const stripped = text.replace(/#[^\n]*/g, "")
      // cmd.exe here-strings may still contain `exit /b`. Those are not
      // PowerShell exit, and they must not run in the orchestrator.
      const psExits = stripped
        .split(/\r?\n/)
        .map((line) => line.trim())
        .filter((line) => /^exit\b/.test(line) && !/^exit\s+\/b\b/.test(line))
      assert.deepEqual(psExits, [], rel + " still has a PowerShell exit:\n" + psExits.join("\n"))
    }
  })

  it("the unreferenced-asset scan also reads app/cmake, where clip_vision is wired (expected)", () => {
    const src = readFileSync(join(root, "tools/gates/ui-content.ps1"), "utf8")
    assert.match(src, /\$assetRefText/)
    assert.match(src, /app\\cmake/)
    const cmake = readFileSync(join(root, "app/cmake/TpOnnxRuntime.cmake"), "utf8")
    assert.match(cmake, /assets\/models\/clip_vision_int8\.onnx/)
  })

  it("a dotted Write-Fail stops the -File orchestrator with a nonzero exit (error)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-ui-fail-"))
    try {
      const body = writeFailBody(verifyUi)
      writeFileSync(
        join(dir, "parent.ps1"),
        [
          "$ErrorActionPreference = 'Stop'",
          "$script:UiFailed = $false",
          "function Remove-TempFiles {}",
          body,
          "try {",
          "  . (Join-Path $PSScriptRoot 'child.ps1')",
          "  Write-Host 'PARENT-CONTINUED'",
          "  if ($script:UiFailed) { exit 1 }",
          "  exit 0",
          "} catch {",
          "  if ($script:UiFailed -or [string]$_.Exception.Message -eq 'VERIFY-UI FAIL') { exit 1 }",
          "  throw",
          "}",
          "",
        ].join("\r\n"),
        "ascii"
      )
      writeFileSync(
        join(dir, "child.ps1"),
        "Write-Fail 'probe'\r\nWrite-Host 'CHILD-CONTINUED'\r\n",
        "ascii"
      )
      const r = spawnSync(
        "C:\\Windows\\System32\\WindowsPowerShell\\v1.0\\powershell.exe",
        ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", join(dir, "parent.ps1")],
        { encoding: "utf8" }
      )
      const out = String(r.stdout || "") + String(r.stderr || "")
      assert.equal(r.status, 1, "exit " + r.status + " output: " + out)
      assert.match(out, /FAIL probe/)
      assert.doesNotMatch(out, /PARENT-CONTINUED/)
      assert.doesNotMatch(out, /CHILD-CONTINUED/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})
