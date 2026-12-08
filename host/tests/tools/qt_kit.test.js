/**
 * verify-ui, toolchain, and local-gate must resolve one Qt kit the same way.
 *
 * WHY THIS EXISTS
 * ---------------
 * tools/verify-ui.ps1 defaulted to C:\Qt\6.11.1\msvc2022_64. tools/local-gate.ps1
 * listed D:\SDKs\Qt first but did not pass -QtPrefix, and tools/toolchain.ps1
 * kept a valid C:\Qt param without looking at D:\SDKs. On the house PC both
 * kits exist, the build tree's qt.conf was written for D:\SDKs, and the
 * qt-runtime step printed FAIL then (before the fail-closed fix) continued
 * and exited 0. One shared list and a resolver, plus this test, keep the
 * three scripts on the same kit.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, writeFileSync, mkdtempSync, rmSync } from "node:fs"
import { spawnSync } from "node:child_process"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const houseKit = "D:\\SDKs\\Qt\\6.11.1\\msvc2022_64"
const ciKit = "C:\\Qt\\6.11.1\\msvc2022_64"
const callers = [
  "tools/local-gate.ps1",
  "tools/verify-ui.ps1",
  "tools/toolchain.ps1",
]

function text(rel) {
  return readFileSync(join(root, rel), "utf8")
}

function dotsQtKit(src) {
  return /Join-Path\s+\$PSScriptRoot\s+"qt-kit\.ps1"/.test(src)
}

describe("one Qt kit for the Windows gate", () => {
  it("qt-kit.ps1 prefers the house kit, then C:\\Qt (error)", () => {
    const src = text("tools/qt-kit.ps1")
    const m = src.match(/\$TpQtKitCandidates\s*=\s*@\(([\s\S]*?)\)/)
    assert.ok(m, "qt-kit.ps1 has no $TpQtKitCandidates list")
    const kits = [...m[1].matchAll(/"([^"]+)"/g)].map((x) => x[1])
    assert.deepEqual(kits, [houseKit, ciKit])
    assert.match(src, /function\s+Test-TpQtConfig\b/)
    assert.match(src, /function\s+Resolve-TpQtPrefix\b/)
  })

  it("local-gate, verify-ui, and toolchain all resolve through qt-kit.ps1 (error)", () => {
    for (const rel of callers) {
      const src = text(rel)
      assert.ok(dotsQtKit(src), rel + " does not dot-source qt-kit.ps1")
      assert.doesNotMatch(
        src,
        /\$QtPrefix\s*=\s*"C:\\Qt\\6\.11\.1\\msvc2022_64"/,
        rel + " hard-codes a C:\\Qt default that skips the resolver"
      )
    }
  })

  it("local-gate passes the resolved kit as -QtPrefix (error)", () => {
    const src = text("tools/local-gate.ps1")
    assert.match(src, /\$qtPrefix\s*=\s*Resolve-TpQtPrefix/)
    assert.match(src, /tools\\verify-ui\.ps1[\s\S]{0,80}-QtPrefix/)
  })

  it("toolchain searches the shared candidate list, house kit first (error)", () => {
    const src = text("tools/toolchain.ps1")
    assert.match(src, /foreach\s+\(\$cand in \$TpQtKitCandidates\)/)
    const privateList = src.match(/foreach\s+\(\$cand in @\(([\s\S]*?)\)\)/)
    if (privateList) {
      const kits = [...privateList[1].matchAll(/"([^"]*msvc2022_64[^"]*)"/g)].map((x) => x[1])
      assert.deepEqual(kits, [], "toolchain.ps1 still has a private msvc2022_64 list")
    }
  })

  it("Resolve-TpQtPrefix prefers D:\\SDKs when that kit exists (expected)", { skip: process.platform !== "win32" }, () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-qt-kit-"))
    try {
      writeFileSync(
        join(dir, "probe.ps1"),
        [
          ". (Join-Path '" + join(root, "tools").replace(/'/g, "''") + "' 'qt-kit.ps1')",
          "$got = Resolve-TpQtPrefix",
          "Write-Output ('prefix=' + $got)",
          "Write-Output ('house=' + (Test-TpQtConfig '" + houseKit + "'))",
          "Write-Output ('ci=' + (Test-TpQtConfig '" + ciKit + "'))",
          "Write-Output ('forced-ci=' + (Resolve-TpQtPrefix -Preferred '" + ciKit + "'))",
          "",
        ].join("\r\n"),
        "ascii"
      )
      const r = spawnSync(
        "C:\\Windows\\System32\\WindowsPowerShell\\v1.0\\powershell.exe",
        ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", join(dir, "probe.ps1")],
        { encoding: "utf8" }
      )
      const out = String(r.stdout || "") + String(r.stderr || "")
      assert.equal(r.status, 0, out)
      const house = /house=True/i.test(out)
      const ci = /ci=True/i.test(out)
      const prefix = (out.match(/prefix=(.*)/) || [, ""])[1].trim()
      if (house) {
        assert.equal(prefix, houseKit)
      } else if (ci) {
        assert.equal(prefix, ciKit)
      } else {
        assert.equal(prefix, "")
      }
      if (ci) {
        assert.match(out, new RegExp("forced-ci=" + ciKit.replace(/\\/g, "\\\\")))
      }
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})
