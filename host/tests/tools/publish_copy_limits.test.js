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

describe("publish copy: no hard time limits", () => {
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

  it("the share copy waits for a slow copy by default and still honours an explicit limit", () => {
    const pre = ". '" + q(stage) + "'\r\n$action = { param($Share, $Joined) Start-Sleep -Seconds 3; 'copied' }\r\n"
    const slow = runPs(pre + "Write-Output ('got=' + (Copy-ReleaseShare -Share 'C:\\missing' -Sources @('C:\\a.apk') -Action $action))\r\n")
    assert.equal(slow.status, 0, slow.out)
    assert.match(slow.out, /got=copied/)
    const capped = runPs(pre + "Write-Output ('got=' + (Copy-ReleaseShare -Share 'C:\\missing' -Sources @('C:\\a.apk') -TimeoutSec 1 -Action $action))\r\n")
    assert.match(capped.out, /got=timeout/)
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

  it("publish-release has no 60s give-up or 20s copy limit; both are settings defaulting to 0", () => {
    const text = readFileSync(publishRelease, "utf8")
    assert.doesNotMatch(text, /AddSeconds\(60\)/)
    assert.doesNotMatch(text, /-TimeoutSec 20/)
    assert.match(text, /\[int\]\$ShareCopyTimeoutSec = 0/)
    assert.match(text, /\[int\]\$TaskResultWaitSec = 0/)
    assert.match(text, /-TimeoutSec \$ShareCopyTimeoutSec/)
    assert.match(text, /Wait-CopyTaskResult [^\n]*-LimitSec \$TaskResultWaitSec/)
  })

  it("the task check refuses a relative -File, another program, and shell operators", () => {
    const fake = fakeRepo()
    try {
      const mine = join(fake, "app", "tools", "publish-copy.ps1")
      const rel = "app\\tools\\publish-copy.ps1"
      const checks = [
        ["Task To Run: C:\\Windows\\System32\\conhost.exe --headless powershell.exe -NoProfile -WindowStyle Hidden -File \"" + mine + "\"", true],
        ["powershell.exe -NoProfile -File \"" + mine + "\"", true],
        ["conhost.exe --headless powershell.exe -File " + rel, false],
        ["powershell.exe -File .\\" + rel, false],
        ["cmd /c X & powershell -File \"" + mine + "\"", false],
        ["cmd.exe /c powershell.exe -File \"" + mine + "\"", false],
        ["wscript.exe -File \"" + mine + "\"", false],
        ["powershell.exe -File \"" + mine + "\" | evil.exe", false],
        ["powershell.exe -File \"" + mine + "\"; evil.exe", false],
        ["conhost.exe cmd.exe -File \"" + mine + "\"", false],
        ["powershell.exe -File \"C:\\x\\a.ps1\" -File \"" + mine + "\"", false],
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