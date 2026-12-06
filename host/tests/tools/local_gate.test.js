/**
 * The push and the phone publish run the same local gate.
 *
 * WHY THIS EXISTS
 * ---------------
 * GitHub Actions is manual because hosted Windows minutes hit billing. Nothing
 * then ran the suite before a push or before publish-release.ps1 built an APK.
 * A hook that calls `bash` is the wrong fix on the house PC: WSL bash is the
 * first bash on PATH.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { spawnSync } from "node:child_process"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { structuralTests } from "../../../tools/local-gate.mjs"

const root = repoRoot()

function text(rel) {
  return readFileSync(join(root, rel), "utf8")
}

function ascii(rel) {
  const bytes = readFileSync(join(root, rel))
  const bad = []
  for (let i = 0; i < bytes.length; i++) if (bytes[i] > 127) bad.push(i)
  assert.deepEqual(bad, [], rel + " has non-ASCII bytes")
}

describe("local pre-push gate", () => {
  it("the hook uses System32 PowerShell or node, never bash (error)", () => {
    const hook = text(".githooks/pre-push")
    assert.equal(/\bbash\b/.test(hook), false, "hook calls bash")
    assert.equal(/\bbash\b/.test("exec bash -lc ./tools/verify.ps1"), true)
    assert.match(hook, /SYSTEMROOT/)
    assert.match(hook, /System32\/WindowsPowerShell\/v1\.0\/powershell\.exe/)
    assert.match(hook, /local-gate\.ps1/)
    assert.match(hook, /local-gate\.mjs/)
    assert.match(hook, /--with-skips/)
  })

  it("the enable command sets core.hooksPath (expected)", () => {
    const src = text("tools/enable-githooks.mjs")
    assert.match(src, /core\.hooksPath/)
    assert.match(src, /\.githooks/)
    const r = spawnSync(process.execPath, ["tools/enable-githooks.mjs"], {
      cwd: root,
      encoding: "utf8",
    })
    assert.equal(r.status, 0, (r.stdout || "") + (r.stderr || ""))
    const cfg = spawnSync("git", ["config", "--get", "core.hooksPath"], {
      cwd: root,
      encoding: "utf8",
    })
    assert.equal(cfg.stdout.trim(), ".githooks")
  })

  it("publish-release runs the gate before the Android build (error)", () => {
    const src = text("app/tools/publish-release.ps1")
    const gateAt = src.indexOf("tools\\local-gate.ps1")
    const buildAt = src.indexOf("build-android.ps1")
    assert.ok(gateAt >= 0 && buildAt >= 0 && gateAt < buildAt, "publish builds before the local gate")
    assert.match(src, /System32\\WindowsPowerShell\\v1\.0\\powershell\.exe/)
    ascii("app/tools/publish-release.ps1")
  })

  it("the Windows gate runs both suites and names the skip (expected)", () => {
    const src = text("tools/local-gate.ps1")
    ascii("tools/local-gate.ps1")
    assert.match(src, /tools\\verify\.ps1/)
    assert.match(src, /tools\\verify-ui\.ps1/)
    assert.match(src, /SKIP tools\/verify-ui\.ps1/)
    assert.match(src, /System32\\WindowsPowerShell\\v1\.0\\powershell\.exe/)
    const mjs = text("tools/local-gate.mjs")
    assert.match(mjs, /SKIP tools\/verify\.ps1/)
    assert.match(mjs, /SKIP tools\/verify-ui\.ps1/)
    for (const rel of [
      "host/tests/docs/state_truth.test.js",
      "host/tests/docs/phase4_capture.test.js",
      "host/tests/tools/test_list.test.js",
      "host/tests/tools/local_gate.test.js",
      "host/tests/reminders/fcm_copy.test.js",
      "host/tests/schema/date_home.test.js",
    ]) {
      assert.ok(structuralTests.includes(rel), rel + " is not in the structural list")
    }
  })

  it("AGENTS.md names the enable command and keeps no second ledger (error)", () => {
    const src = text("AGENTS.md")
    assert.match(src, /node tools\/enable-githooks\.mjs/)
    assert.match(src, /CLAUDE\.md/)
    assert.match(src, /\.cursor\/house\.json/)
    assert.match(src, /publish-release\.ps1/)
    assert.equal(/\bHEAD\s+`?[0-9a-f]{7,40}`?/i.test(src), false)
    assert.equal(/^\|\s*\d+\s*\|/m.test(src), false)
    assert.equal(/\d+(?:\.\d+)?%\s+branch/i.test(src), false)
  })
})
