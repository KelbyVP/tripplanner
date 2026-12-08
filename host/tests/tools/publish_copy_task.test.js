/**
 * TripPlannerPublishCopy is the interactive task publish-release.ps1 runs when
 * the build session cannot write the updates share. It used to run a script
 * in %TEMP% (tp-copy-0626.ps1) that called publish-copy.ps1. Temp was cleaned,
 * the task kept pointing at a missing file, and every publish since stopped at
 * "Artifacts staged". The task now runs the repo's publish-copy.ps1 directly,
 * from a script in the repo, hidden, and publish-release refuses a task that
 * points anywhere else.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { spawnSync } from "node:child_process"
import { repoRoot } from "../support/repo-root.js"
import { winFullPath } from "../support/win-path.js"

const root = repoRoot()
const stage = join(root, "app/tools/publish-stage.ps1")
const register = join(root, "app/tools/register-publish-copy-task.ps1")
const publishRelease = join(root, "app/tools/publish-release.ps1")
const publishStage = join(root, "app/tools/publish-stage.ps1")
const q = (p) => p.replace(/'/g, "''")
const SYS = (process.env.SystemRoot || "C:\\Windows") + "\\System32"
const PSX = SYS + "\\WindowsPowerShell\\v1.0\\powershell.exe"
const CONHOST = SYS + "\\conhost.exe"

function runPs(scriptText) {
  const dir = mkdtempSync(join(tmpdir(), "tp-copytask2-"))
  const file = join(dir, "driver.ps1")
  try {
    writeFileSync(file, scriptText, "ascii")
    const r = spawnSync("powershell.exe", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", file], { encoding: "utf8" })
    return { status: r.status, out: (r.stdout || "") + (r.stderr || "") }
  } finally {
    rmSync(dir, { recursive: true, force: true })
  }
}

describe("publish copy task", { skip: process.platform !== "win32" }, () => {
  it("registers the repo's publish-copy.ps1, hidden, on demand only", () => {
    const fake = mkdtempSync(join(tmpdir(), "tp-reporoot-"))
    try {
      mkdirSync(join(fake, "app", "tools"), { recursive: true })
      writeFileSync(join(fake, "app", "tools", "publish-copy.ps1"), "# stub\n", "ascii")
      const r = runPs("& '" + q(register) + "' -RepoRoot '" + q(fake) + "' -PrintOnly")
      assert.equal(r.status, 0, r.out)
      const line = r.out.split(/\r?\n/).find((l) => l.startsWith("{"))
      assert.ok(line, r.out)
      const t = JSON.parse(line)
      assert.equal(t.taskName, "TripPlannerPublishCopy")
      assert.match(t.execute, /conhost\.exe$/i)
      assert.ok(t.arguments.toLowerCase().startsWith(("--headless " + PSX + " ").toLowerCase()), t.arguments)
      assert.equal(t.execute.toLowerCase(), CONHOST.toLowerCase())
      assert.equal(t.disallowStartIfOnBatteries, "False")
      assert.equal(t.stopIfGoingOnBatteries, "False")
      assert.equal(t.enabled, "True")
      assert.ok(t.userId, "no account in the read-back shape")
      assert.match(t.arguments, /-WindowStyle Hidden/)
      assert.match(t.arguments, /-NonInteractive/)
      const want = join(fake, "app", "tools", "publish-copy.ps1")
      const fileArg = /-File "([^"]+)"/.exec(t.arguments)
      assert.ok(fileArg, t.arguments)
      // Node realpathSync keeps RUNNER~1 when that is the path it was given.
      // PowerShell GetFullPath expands both sides to the long name.
      assert.equal(winFullPath(fileArg[1]).toLowerCase(), winFullPath(want).toLowerCase())
      assert.equal(winFullPath(t.workingDirectory).toLowerCase(), winFullPath(fake).toLowerCase())
      assert.equal(t.triggers, 0)
      assert.equal(t.logonType, "Interactive")
      assert.equal(t.runLevel, "Limited")
    } finally {
      rmSync(fake, { recursive: true, force: true })
    }
  })

  it("defaults to the checkout it lives in, not a script in %TEMP%", () => {
    const r = runPs("& '" + q(register) + "' -PrintOnly")
    assert.equal(r.status, 0, r.out)
    const t = JSON.parse(r.out.split(/\r?\n/).find((l) => l.startsWith("{")))
    const want = join(root, "app", "tools", "publish-copy.ps1")
    assert.ok(t.arguments.toLowerCase().includes(('-File "' + want + '"').toLowerCase()), t.arguments)
    assert.doesNotMatch(t.arguments, /tp-copy-0626/)
  })

  it("refuses to print or register when publish-copy.ps1 is missing", () => {
    const fake = mkdtempSync(join(tmpdir(), "tp-reporoot-"))
    try {
      const r = runPs("& '" + q(register) + "' -RepoRoot '" + q(fake) + "' -PrintOnly")
      assert.notEqual(r.status, 0, r.out)
      assert.match(r.out, /missing/i)
    } finally {
      rmSync(fake, { recursive: true, force: true })
    }
  })

  it("publish-release only runs a task that points at this checkout's publish-copy.ps1", () => {
    const fake = mkdtempSync(join(tmpdir(), "tp-reporoot-"))
    const other = mkdtempSync(join(tmpdir(), "tp-other-"))
    try {
      mkdirSync(join(fake, "app", "tools"), { recursive: true })
      mkdirSync(join(other, "app", "tools"), { recursive: true })
      const mine = join(fake, "app", "tools", "publish-copy.ps1")
      const theirs = join(other, "app", "tools", "publish-copy.ps1")
      writeFileSync(mine, "# stub\n", "ascii")
      writeFileSync(theirs, "# stub\n", "ascii")
      const caller = join(fake, "tp-copy-0626.ps1")
      writeFileSync(caller, "& '" + mine + "'\n", "ascii")
      const gone = join(fake, "gone", "publish-copy.ps1")
      const ps = [
        "$ErrorActionPreference = 'Stop'",
        ". '" + q(stage) + "'",
        "$root = '" + q(fake) + "'",
        "if (-not (Test-ScheduledCopyCommand -RepoRoot $root -TaskToRun ('Task To Run: " + CONHOST + " --headless " + PSX + " -NoProfile -WindowStyle Hidden -File \"" + q(mine) + "\"'))) { throw 'direct repo copy should run' }",
        "if (Test-ScheduledCopyCommand -RepoRoot $root -TaskToRun ('" + PSX + " -File \"" + q(theirs) + "\"')) { throw 'another checkout must not run' }",
        "if (Test-ScheduledCopyCommand -RepoRoot $root -TaskToRun ('" + PSX + " -File " + q(caller) + "')) { throw 'temp indirection must not run' }",
        "if (Test-ScheduledCopyCommand -RepoRoot $root -TaskToRun ('" + PSX + " -File " + q(gone) + "')) { throw 'missing file must not run' }",
        "Write-Output 'ROOTCHECK_OK'",
      ].join("\n")
      const r = runPs(ps)
      assert.equal(r.status, 0, r.out)
      assert.match(r.out, /ROOTCHECK_OK/)
      const release = readFileSync(publishRelease, "utf8")
      assert.match(release, /Invoke-CopyTaskFallback -RepoRoot \$repoRoot/)
      assert.match(readFileSync(join(root, "app/tools/release-share.ps1"), "utf8"), /Test-ScheduledCopyCommand -RepoRoot \$RepoRoot -TaskToRun \(\[string\]\$taskLine\[0\]\)/)
      assert.match(release, /register-publish-copy-task\.ps1/)
    } finally {
      rmSync(fake, { recursive: true, force: true })
      rmSync(other, { recursive: true, force: true })
    }
  })
})
