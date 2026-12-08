/**
 * Kelby's rule: no hard time limits. The TripPlannerPublishCopy task used a
 * 10-minute ExecutionTimeLimit, publish-release gave up on the task's result
 * after 60s (so a slow but successful copy reported exit 2), and the direct
 * share copy was killed after 20s. Each one is now a setting that defaults to
 * no limit. The task check also refuses a relative -File and any program
 * other than conhost --headless powershell / powershell, and the register
 * script reads the task back after registering.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { spawnSync } from "node:child_process"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const stage = join(root, "app/tools/publish-stage.ps1")
const register = join(root, "app/tools/register-publish-copy-task.ps1")
const publishRelease = join(root, "app/tools/publish-release.ps1")
const q = (p) => p.replace(/'/g, "''")
const SYS = (process.env.SystemRoot || "C:\\Windows") + "\\System32"
const PSX = SYS + "\\WindowsPowerShell\\v1.0\\powershell.exe"
const CONHOST = SYS + "\\conhost.exe"

function runPs(scriptText) {
  const dir = mkdtempSync(join(tmpdir(), "tp-copylim-"))
  const file = join(dir, "driver.ps1")
  try {
    writeFileSync(file, scriptText, "ascii")
    const r = spawnSync("powershell.exe", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", file], { encoding: "utf8" })
    return { status: r.status, out: (r.stdout || "") + (r.stderr || "") }
  } finally {
    rmSync(dir, { recursive: true, force: true })
  }
}

function fakeRepo() {
  const fake = mkdtempSync(join(tmpdir(), "tp-reporoot-"))
  mkdirSync(join(fake, "app", "tools"), { recursive: true })
  writeFileSync(join(fake, "app", "tools", "publish-copy.ps1"), "# stub\n", "ascii")
  return fake
}

function printOnly(fake, extra = "") {
  const r = runPs("& '" + q(register) + "' -RepoRoot '" + q(fake) + "' -PrintOnly " + extra)
  assert.equal(r.status, 0, r.out)
  return JSON.parse(r.out.split(/\r?\n/).find((l) => l.startsWith("{")))
}

describe("publish copy: no hard time limits", { skip: process.platform !== "win32" }, () => {
  it("the task has no execution time limit by default, and the limit is a setting", () => {
    const fake = fakeRepo()
    try {
      assert.equal(printOnly(fake).executionTimeLimit, "PT0S")
      assert.equal(printOnly(fake, "-ExecutionTimeLimit PT30M").executionTimeLimit, "PT30M")
      const bad = runPs("& '" + q(register) + "' -RepoRoot '" + q(fake) + "' -PrintOnly -ExecutionTimeLimit nonsense")
      assert.notEqual(bad.status, 0, bad.out)
    } finally {
      rmSync(fake, { recursive: true, force: true })
    }
  })

  it("registers, reads the task back, and the registered task has no time limit", () => {
    const fake = fakeRepo()
    const name = "TpCopyTaskTest-" + Math.random().toString(36).slice(2, 8)
    try {
      const r = runPs("& '" + q(register) + "' -RepoRoot '" + q(fake) + "' -TaskName '" + name + "'\n" +
        "$t = Get-ScheduledTask -TaskName '" + name + "'\n" +
        "Write-Output ('LIMIT=' + $t.Settings.ExecutionTimeLimit)\n" +
        "Write-Output ('TRIGGERS=' + @($t.Triggers | Where-Object { $_ }).Count)\n")
      assert.equal(r.status, 0, r.out)
      assert.match(r.out, /read back OK/)
      assert.match(r.out, /LIMIT=PT0S/)
      assert.match(r.out, /TRIGGERS=0/)
    } finally {
      runPs("Unregister-ScheduledTask -TaskName '" + name + "' -Confirm:$false -ErrorAction SilentlyContinue")
      rmSync(fake, { recursive: true, force: true })
    }
  })

  it("the register script refuses a relative repo root", () => {
    const r = runPs("& '" + q(register) + "' -RepoRoot 'relative\\checkout' -PrintOnly")
    assert.notEqual(r.status, 0, r.out)
    assert.match(r.out, /absolute/i)
  })

  it("the share copy has no time cap: a slow copy that keeps moving finishes, a silent one is stalled", () => {
    const pre = ". '" + q(stage) + "'\r\n" +
      "$moving = { param($Share, $Joined, $Progress) for ($i = 0; $i -lt 10; $i++) { [IO.File]::WriteAllText($Progress, [string]$i); Start-Sleep -Seconds 1 }; 'copied' }\r\n" +
      "$silent = { param($Share, $Joined, $Progress) Start-Sleep -Seconds 600; 'copied' }\r\n" +
      "$failed = { param($Share, $Joined, $Progress) throw 'access denied' }\r\n"
    const r = runPs(pre +
      "Write-Output ('moving=' + (Copy-ReleaseShare -Share 'C:\\missing' -Sources @('C:\\a.apk') -StallSec 4 -Action $moving))\r\n" +
      "Write-Output ('silent=' + (Copy-ReleaseShare -Share 'C:\\missing' -Sources @('C:\\a.apk') -StallSec 4 -Action $silent))\r\n" +
      "Write-Output ('failed=' + (Copy-ReleaseShare -Share 'C:\\missing' -Sources @('C:\\a.apk') -StallSec 4 -Action $failed))\r\n")
    assert.equal(r.status, 0, r.out)
    assert.match(r.out, /moving=copied/)
    assert.match(r.out, /silent=stalled/)
    assert.match(r.out, /failed=denied/)
    const src = readFileSync(join(root, "app/tools/release-share.ps1"), "utf8")
    assert.doesNotMatch(src, /TimeoutSec/)
  })

  it("a failed schtasks /Run is reported, not waited on, and a deleted task ends the wait", () => {
    const fake = fakeRepo()
    try {
      const mine = join(fake, "app", "tools", "publish-copy.ps1")
      const res = join(fake, "_work", "publish-copy-result.txt")
      const line = "Task To Run: " + CONHOST + " --headless " + PSX + " -NoProfile -NonInteractive -WindowStyle Hidden -ExecutionPolicy Bypass -File \"" + mine + "\""
      const ps =
        ". '" + q(stage) + "'\n" +
        "$q = { @('Folder: \\', '" + q(line) + "') }\n" +
        "$ran = 0\n" +
        "$a = Invoke-CopyTaskFallback -RepoRoot '" + q(fake) + "' -ResultFile '" + q(res) + "' -PollMs 200 -Query $q -Run { 1 } -GetState { @{ State = 'Ready'; LastRunTime = (Get-Date).AddHours(-1) } }\n" +
        "Write-Output ('runfail=' + $a)\n" +
        "$b = Invoke-CopyTaskFallback -RepoRoot '" + q(fake) + "' -ResultFile '" + q(res) + "' -PollMs 200 -Query $q -Run { 0 } -GetState { $null }\n" +
        "Write-Output ('gone=' + $b)\n" +
        "$c = Invoke-CopyTaskFallback -RepoRoot '" + q(fake) + "' -ResultFile '" + q(res) + "' -PollMs 200 -Query { @('Task To Run: powershell.exe -File x.ps1') } -Run { throw 'must not run' } -GetState { $null }\n" +
        "Write-Output ('notours=' + $c)\n" +
        "$d = Invoke-CopyTaskFallback -RepoRoot '" + q(fake) + "' -ResultFile '" + q(res) + "' -PollMs 200 -Query $q -Run { New-Item -ItemType Directory -Force (Split-Path '" + q(res) + "') | Out-Null; [IO.File]::WriteAllText('" + q(res) + "', 'COPY-OK version=1'); 0 } -GetState { @{ State = 'Running'; LastRunTime = Get-Date } }\n" +
        "Write-Output ('ok=' + $d)\n"
      const r = runPs(ps)
      assert.equal(r.status, 0, r.out)
      assert.match(r.out, /runfail=task-run-failed-exit-1/)
      assert.match(r.out, /gone=task-missing/)
      assert.match(r.out, /notours=task-not-ours/)
      assert.match(r.out, /ok=copied/)
      const release = readFileSync(publishRelease, "utf8")
      assert.match(release, /Invoke-CopyTaskFallback/)
      assert.match(release, /\$code = \$LASTEXITCODE/)
    } finally {
      rmSync(fake, { recursive: true, force: true })
    }
  })

  it("the read-back covers the account, the battery settings and enabled", () => {
    const fake = fakeRepo()
    try {
      const t = printOnly(fake)
      assert.equal(t.disallowStartIfOnBatteries, "False")
      assert.equal(t.stopIfGoingOnBatteries, "False")
      assert.equal(t.enabled, "True")
      assert.equal(t.userId.toLowerCase(), (process.env.USERNAME || "").toLowerCase())
    } finally {
      rmSync(fake, { recursive: true, force: true })
    }
  })

  it("the task result wait has no give-up by default: a slow success is a success", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-copyres-"))
    try {
      const res = join(dir, "publish-copy-result.txt")
      const ps =
        ". '" + q(stage) + "'\n" +
        "$res = '" + q(res) + "'\n" +
        "$start = Get-Date\n" +
        "$writer = Start-Job -ScriptBlock { param($p) Start-Sleep -Seconds 3; [IO.File]::WriteAllText($p, 'COPY-OK') } -ArgumentList $res\n" +
        "$got = Wait-CopyTaskResult -ResultFile $res -StartedAt $start -PollMs 200 -GetState { @{ State = 'Running'; LastRunTime = $start } }\n" +
        "Receive-Job $writer -Wait | Out-Null\n" +
        "Write-Output ('slow=' + $got)\n" +
        "Remove-Item $res\n" +
        "$done = Wait-CopyTaskResult -ResultFile $res -StartedAt $start -PollMs 200 -GetState { @{ State = 'Ready'; LastRunTime = $start.AddSeconds(1) } }\n" +
        "Write-Output ('finished=' + $done)\n" +
        "$stale = Wait-CopyTaskResult -ResultFile $res -StartedAt $start -PollMs 200 -LimitSec 1 -GetState { @{ State = 'Ready'; LastRunTime = $start.AddHours(-1) } }\n" +
        "Write-Output ('capped=' + $stale)\n"
      const r = runPs(ps)
      assert.equal(r.status, 0, r.out)
      assert.match(r.out, /slow=copied/)
      assert.match(r.out, /finished=no-result/)
      assert.match(r.out, /capped=timeout/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("publish-release has no time cap on the copy; stall detection and the task wait are settings", () => {
    const text = readFileSync(publishRelease, "utf8")
    assert.doesNotMatch(text, /AddSeconds\(60\)/)
    assert.doesNotMatch(text, /TimeoutSec/)
    assert.match(text, /\[int\]\$ShareStallSec = \d+/)
    assert.match(text, /\[int\]\$TaskResultWaitSec = 0/)
    assert.match(text, /-StallSec \$ShareStallSec/)
    assert.match(text, /Invoke-CopyTaskFallback [^\n]*-LimitSec \$TaskResultWaitSec/)
  })

  it("the task check allows only the full System32 program, known switches, and -File last", () => {
    const fake = fakeRepo()
    try {
      const mine = join(fake, "app", "tools", "publish-copy.ps1")
      const rel = "app\\tools\\publish-copy.ps1"
      const F = "-File \"" + mine + "\""
      const H = CONHOST + " --headless " + PSX
      const checks = [
        ["Task To Run: " + H + " -NoProfile -NonInteractive -WindowStyle Hidden -ExecutionPolicy Bypass " + F, true],
        [PSX + " -NoProfile " + F, true],
        [PSX + " " + F, true],
        [PSX.toUpperCase() + " -noprofile -executionpolicy bypass " + F, true],
        // Code Verifier's bypasses
        [PSX + " -Command Start-Process calc.exe " + F, false],
        ["powershell.exe -Command Start-Process calc.exe " + F, false],
        [PSX + " -EncodedCommand ZQBjAGgAbwA= " + F, false],
        [PSX + " -enc ZQBjAGgAbwA= " + F, false],
        ["C:\\Users\\kelby\\x\\powershell.exe " + F, false],
        ["C:\\Users\\kelby\\x\\conhost.exe --headless " + PSX + " " + F, false],
        [CONHOST + " --headless C:\\Users\\kelby\\x\\powershell.exe " + F, false],
        // bare names are no longer enough
        ["powershell.exe -NoProfile " + F, false],
        ["conhost.exe --headless powershell.exe " + F, false],
        [CONHOST + " --headless powershell.exe " + F, false],
        // -File must be last, with only its path after it
        [PSX + " " + F + " -Command calc", false],
        [PSX + " " + F + " extra", false],
        [PSX + " -File", false],
        // unknown switches and bad values
        [PSX + " -NoExit " + F, false],
        [PSX + " -WindowStyle Normal " + F, false],
        [PSX + " -ExecutionPolicy Unrestricted " + F, false],
        [PSX + " -NoProfile -NoProfile " + F, false],
        [PSX + " -Version 2 " + F, false],
        // relative, other program, operators, env vars, quotes
        [H + " -File " + rel, false],
        [PSX + " -File .\\" + rel, false],
        ["cmd /c X & " + PSX + " " + F, false],
        ["cmd.exe /c " + PSX + " " + F, false],
        ["wscript.exe " + F, false],
        [PSX + " " + F + " | evil.exe", false],
        [PSX + " " + F + "; evil.exe", false],
        [CONHOST + " cmd.exe " + F, false],
        [PSX + " -File \"C:\\x\\a.ps1\" " + F, false],
        ["%SystemRoot%\\System32\\WindowsPowerShell\\v1.0\\powershell.exe " + F, false],
        [PSX + " -File \"" + mine, false],
        [PSX + " -No\"Profile " + F, false],
      ]
      const lines = ["$ErrorActionPreference = 'Stop'", ". '" + q(stage) + "'", "Set-Location '" + q(fake) + "'"]
      checks.forEach(([cmd, want], i) => {
        lines.push("$g = Test-ScheduledCopyCommand -RepoRoot '" + q(fake) + "' -TaskToRun '" + q(cmd) + "'")
        lines.push("Write-Output ('C" + i + "=' + $g + '/" + (want ? "True" : "False") + "')")
      })
      const r = runPs(lines.join("\n"))
      assert.equal(r.status, 0, r.out)
      checks.forEach((_, i) => {
        const m = r.out.match(new RegExp("C" + i + "=(\\w+)/(\\w+)"))
        assert.ok(m, r.out)
        assert.equal(m[1], m[2], "case " + i + ": " + checks[i][0])
      })
    } finally {
      rmSync(fake, { recursive: true, force: true })
    }
  })
})