/**
 * A *.pb.js that fails to LOAD does not stop the boot - so the boot must be
 * read, not merely survived.
 *
 * WHAT WAS MEASURED (2026-08-25, real pocketbase.exe 0.39.5)
 * ---------------------------------------------------------
 * A scratch hooks dir holding the whole real pb_hooks plus one extra file
 * `bad.pb.js` containing `cronAddd('x','* * * * *',function(){})` boots
 * through Start-LocalPocketBase - the same function tools/verify.ps1 uses -
 * and /api/health answers 200. The only trace is one line in the redirected
 * stdout log:
 *
 *   failed to execute bad.pb.js:
 *    - ReferenceError: cronAddd is not defined
 *
 * and host/tools/pb-local.ps1 read that log ONLY on the early-exit path, so on a
 * healthy boot it was discarded. Every downstream check then ran against an
 * instance whose hook registrations were silently missing.
 *
 * WHY THE STATIC GUARD IS NOT ENOUGH
 * ----------------------------------
 * tests/schema/hook_entry_shape.test.js bans two tokens (`module.exports`,
 * `exports.`). It catches the one instance that shipped on the 2026-08-25
 * deploy - reminders_eval.pb.js - and nothing else in the class: a typo'd
 * registration global, goja-rejected syntax, a top-level throw, or
 * `Object.assign(exports, ...)` all raise at boot and all pass that guard,
 * pass every Node test (which never executes a .pb.js as an entry script),
 * and pass the gate's live boot. On :8091 the damage is identical to the
 * defect the guard was written for: the registrations are gone, the cron
 * never fires, and nothing anywhere reports it.
 *
 * The gate already boots the real hooks. This file holds it to READING that
 * boot: Get-HookLoadErrors scans the redirected log and error files for
 * PocketBase 0.39's per-hook load-error prefix, and Start-LocalPocketBase
 * throws on any hit AFTER the health wait has succeeded. That closes the
 * whole class, including every exports-shape evasion, and would have caught
 * the original reminders_eval.pb.js defect with no static guard at all.
 *
 * Seams covered: log text -> Get-HookLoadErrors (expected, edge, error), and
 * live pocketbase boot -> Start-LocalPocketBase (error - the reproduction).
 *
 * PowerShell is not loadable from node:test, so each case writes a tiny
 * driver .ps1 into a temp dir and runs it with -File, the shape
 * tests/tools/verify_prod.test.js already uses. The drivers live OUTSIDE
 * host/tools/, so host/tools/local_instance.test.js's spin-up sweep is unaffected.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { spawnSync } from "node:child_process"
import { cpSync, mkdirSync, mkdtempSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const pbLocal = join(root, "host/tools", "pb-local.ps1")
const pbExe = join(root, "host", "pocketbase.exe")
const migDir = join(root, "host", "pb_migrations")
const hooksDir = join(root, "host", "pb_hooks")

/** The gate runs on 18091 and run-local.ps1 on its own; this is neither. */
const REPRO_PORT = 18097

function runPs(scriptText, args) {
  const dir = mkdtempSync(join(tmpdir(), "tp-psdrv-"))
  const file = join(dir, "driver.ps1")
  try {
    writeFileSync(file, scriptText, "ascii")
    const r = spawnSync(
      "powershell.exe",
      ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", file, ...(args || [])],
      { encoding: "utf8" }
    )
    return { status: r.status, out: (r.stdout || "") + (r.stderr || "") }
  } finally {
    rmSync(dir, { recursive: true, force: true })
  }
}

/** Dot-source pb-local.ps1 and print whatever Get-HookLoadErrors returns. */
function hookErrorsFor(logText, errText) {
  const dir = mkdtempSync(join(tmpdir(), "tp-logs-"))
  const log = join(dir, "pocketbase.log")
  const err = join(dir, "pocketbase.err")
  try {
    if (logText !== null) writeFileSync(log, logText, "ascii")
    if (errText !== null) writeFileSync(err, errText, "ascii")
    const r = runPs(
      "param([string]$Lib,[string]$Log,[string]$Err)\r\n" +
        ". $Lib\r\n" +
        "$found = Get-HookLoadErrors -LogFile $Log -ErrFile $Err\r\n" +
        "foreach ($f in $found) { Write-Output ('HIT ' + $f) }\r\n" +
        "Write-Output ('COUNT ' + @($found).Count)\r\n",
      [pbLocal, log, err]
    )
    assert.equal(r.status, 0, "driver failed: " + r.out)
    return r.out
  } finally {
    rmSync(dir, { recursive: true, force: true })
  }
}

const CLEAN_LOG =
  "2026/08/25 04:33:19 Server started at http://127.0.0.1:18091\r\n" +
  "> REST API:  http://127.0.0.1:18091/api/\r\n" +
  "> Dashboard: http://127.0.0.1:18091/_/\r\n"

describe("a hook that fails to load fails the boot", { skip: process.platform !== "win32" }, () => {
  it("names every failing hook file across stdout and stderr (expected)", () => {
    const out = hookErrorsFor(
      "failed to execute reminders_eval.pb.js:\r\n" +
        " - ReferenceError: module is not defined at pb.js:361:1(2)\r\n" +
        CLEAN_LOG,
      "failed to execute walk.pb.js:\r\n - SyntaxError: unexpected token\r\n"
    )
    assert.match(out, /HIT [^\r\n]*reminders_eval\.pb\.js/)
    assert.match(out, /HIT [^\r\n]*walk\.pb\.js/)
    assert.match(out, /COUNT 2/)
  })

  it("a clean boot log yields nothing (expected)", () => {
    const out = hookErrorsFor(CLEAN_LOG, "")
    assert.match(out, /COUNT 0/)
    assert.doesNotMatch(out, /HIT /)
  })

  it("absent log files yield nothing rather than throwing (edge)", () => {
    const out = hookErrorsFor(null, null)
    assert.match(out, /COUNT 0/)
  })

  it("keeps the whole error line, not just the prefix (boundary)", () => {
    // The operator has to know WHICH file and WHY without going to the log,
    // because the gate deletes _verify\ on success and the caller reports
    // only the thrown message.
    const out = hookErrorsFor(
      "failed to execute reminders.pb.js:\r\n - ReferenceError: cronAddd is not defined\r\n",
      ""
    )
    assert.match(out, /reminders\.pb\.js/)
    assert.match(out, /cronAddd is not defined/)
  })

  it("a healthy boot whose hook failed to load still throws (error)", () => {
    // THE REPRODUCTION. Real exe, real migrations, the real pb_hooks tree
    // plus one file that raises at load. PocketBase serves anyway and
    // /api/health returns 200, so nothing but the log distinguishes this
    // instance from a good one.
    const tmp = mkdtempSync(join(tmpdir(), "tp-badhook-"))
    const hooks = join(tmp, "pb_hooks")
    const data = join(tmp, "pb_data")
    try {
      cpSync(hooksDir, hooks, { recursive: true })
      writeFileSync(
        join(hooks, "zz_bad.pb.js"),
        "cronAddd('x','* * * * *',function(){})\r\n",
        "ascii"
      )
      mkdirSync(data, { recursive: true })
      const r = runPs(
        "param([string]$Lib,[string]$Exe,[string]$Data,[string]$Mig,[string]$Hooks,[int]$Port,[string]$Tmp)\r\n" +
          ". $Lib\r\n" +
          "$inst = $null\r\n" +
          "try {\r\n" +
          "  $inst = Start-LocalPocketBase -PbExe $Exe -DataDir $Data -MigDir $Mig -HookDir $Hooks -Port $Port -AdminEmail 'repro@tripplanner.test' -AdminPassword 'repro-password-123' -LogFile (Join-Path $Tmp 'pb.log') -ErrFile (Join-Path $Tmp 'pb.err')\r\n" +
          "  Write-Output 'BOOTED-WITHOUT-COMPLAINT'\r\n" +
          "} catch {\r\n" +
          "  Write-Output ('THREW ' + $_.Exception.Message)\r\n" +
          "} finally {\r\n" +
          "  if ($inst) { Stop-LocalPocketBase $inst }\r\n" +
          "}\r\n" +
          "$held = @(Get-NetTCPConnection -LocalPort $Port -ErrorAction SilentlyContinue)\r\n" +
          "Write-Output ('PORT ' + $(if ($held.Count -gt 0) { 'HELD' } else { 'FREE' }))\r\n",
        [pbLocal, pbExe, data, migDir, hooks, String(REPRO_PORT), tmp]
      )
      assert.equal(r.status, 0, "driver failed: " + r.out)
      assert.doesNotMatch(
        r.out,
        /BOOTED-WITHOUT-COMPLAINT/,
        "the boot was accepted while zz_bad.pb.js registered nothing: " + r.out
      )
      assert.match(r.out, /THREW/, r.out)
      assert.match(r.out, /zz_bad\.pb\.js/, r.out)
      // An instance that failed the check must not be left listening: the
      // next caller's port-clearing kill is not a substitute for the
      // failing caller cleaning up after itself.
      assert.match(r.out, /PORT FREE/, "the rejected instance is still listening: " + r.out)
    } finally {
      rmSync(tmp, { recursive: true, force: true })
    }
  })
})
