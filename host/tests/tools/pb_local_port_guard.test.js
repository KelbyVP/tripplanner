// Guard: a gate run must never stop another run's test PocketBase.
//
// Until this guard, host/tools/pb-local.ps1 had Clear-LocalPocketBasePort,
// which stopped whatever listened on the port, and tools/verify.ps1 defaulted
// to the fixed port 18091. When a push hook's gate and a publish's gate ran at
// once, the second start killed the first run's PocketBase, and the first run's
// live tests failed with "ClientResponseError 0".
//
// Now each gate run takes a free port (verify.ps1 -Port 0) under a machine-wide
// start lock, and a requested port that is busy is refused, not cleared.
import { test } from "node:test"
import assert from "node:assert/strict"
import { spawnSync } from "node:child_process"
import { existsSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import net from "node:net"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const pbLocal = join(root, "host", "tools", "pb-local.ps1")
const verify = join(root, "tools", "verify.ps1")

function runPs(scriptText, args) {
  const dir = mkdtempSync(join(tmpdir(), "tp-portguard-"))
  const file = join(dir, "driver.ps1")
  try {
    writeFileSync(file, scriptText, "ascii")
    const r = spawnSync(
      (process.env.SystemRoot + "\\System32\\WindowsPowerShell\\v1.0\\powershell.exe"),
      ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", file, ...(args || [])],
      { encoding: "utf8", timeout: 120000 }
    )
    return { status: r.status, out: (r.stdout || "") + (r.stderr || "") }
  } finally {
    rmSync(dir, { recursive: true, force: true })
  }
}

function psQuote(s) {
  return "'" + String(s).replace(/'/g, "''") + "'"
}

test("the PocketBase helper has no kill-the-port code", () => {
  const src = readFileSync(pbLocal, "utf8")
  assert.doesNotMatch(src, /Clear-LocalPocketBasePort/, "pb-local.ps1 clears a port again")
  const owner = src.match(/function Get-LoopbackPortOwner[\s\S]*?\r?\n}\r?\n/)
  assert.ok(owner, "Get-LoopbackPortOwner missing")
  assert.doesNotMatch(owner[0], /Stop-Process/, "the port-owner lookup must be read-only")
})

test("the server gate does not default to a fixed port", () => {
  const src = readFileSync(verify, "utf8")
  const m = src.match(/^\s*\[int\]\$Port\s*=\s*(\d+)\s*,/m)
  assert.ok(m, "tools/verify.ps1 has no [int]$Port default")
  assert.equal(m[1], "0", `tools/verify.ps1 defaults to fixed port ${m[1]}; use 0 (a free port per run)`)
})

function pocketBaseExe() {
  const candidates = [join(root, "_work", "pb-cache", "pocketbase.exe")]
  const common = spawnSync("git", ["rev-parse", "--path-format=absolute", "--git-common-dir"], { cwd: root, encoding: "utf8" })
  if (common.status === 0) candidates.push(join(common.stdout.trim(), "..", "_work", "pb-cache", "pocketbase.exe"))
  return candidates.find((c) => existsSync(c)) || candidates[0]
}

test("a busy requested port is refused and its listener keeps running (error)", () => {
  // The listener is a real PocketBase, the way another gate run's server is.
  // With a fake listener the old helper killed the fake first, and then its
  // own superuser upsert failed on the fake exe before serving, so a check on
  // "did the start throw" could not tell the two helpers apart.
  const r = runPs(
    "param([string]$Lib,[string]$Exe,[string]$Mig,[string]$Hooks)\r\n" +
      ". $Lib\r\n" +
      "$tmp = Join-Path $env:TEMP ('tp-portguard-' + [guid]::NewGuid().ToString('N'))\r\n" +
      "$held = $null; $b = $null\r\n" +
      "try {\r\n" +
      "  foreach ($n in 'held','b') { New-Item -ItemType Directory -Path (Join-Path $tmp $n) | Out-Null }\r\n" +
      "  $probe = [System.Net.Sockets.TcpListener]::new([System.Net.IPAddress]::Loopback, 0)\r\n" +

      "  $probe.Start()\r\n" +

      "  $free = ([System.Net.IPEndPoint]$probe.LocalEndpoint).Port\r\n" +

      "  $probe.Stop()\r\n" +

      "  $held = Start-LocalPocketBase -PbExe $Exe -DataDir (Join-Path $tmp 'held') -MigDir $Mig -HookDir $Hooks -Port $free -AdminEmail 'a@b.test' -AdminPassword 'password-123' -LogFile (Join-Path $tmp 'h.log') -ErrFile (Join-Path $tmp 'he.log')\r\n" +
      "  try {\r\n" +
      "    $b = Start-LocalPocketBase -PbExe $Exe -DataDir (Join-Path $tmp 'b') -MigDir $Mig -HookDir $Hooks -Port $held.Port -AdminEmail 'a@b.test' -AdminPassword 'password-123' -LogFile (Join-Path $tmp 'b.log') -ErrFile (Join-Path $tmp 'be.log')\r\n" +
      "    Write-Output 'SECOND STARTED'\r\n" +
      "  } catch {\r\n" +
      "    Write-Output ('SECOND THREW ' + $_.Exception.Message)\r\n" +
      "  }\r\n" +
      "  $alive = -not $held.Process.HasExited\r\n" +
      "  Write-Output ('FIRST ' + $(if ($alive) { 'ALIVE' } else { 'KILLED' }))\r\n" +
      "  if ($alive) {\r\n" +
      "    $h = Invoke-WebRequest -Uri ($held.BaseUrl + '/api/health') -UseBasicParsing -TimeoutSec 5\r\n" +
      "    Write-Output ('FIRST HEALTH ' + $h.StatusCode)\r\n" +
      "  }\r\n" +
      "} catch {\r\n" +
      "  Write-Output ('SETUP THREW ' + $_.Exception.Message)\r\n" +
      "} finally {\r\n" +
      "  if ($b) { Stop-LocalPocketBase $b }\r\n" +
      "  if ($held) { Stop-LocalPocketBase $held }\r\n" +
      "  Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue\r\n" +
      "}\r\n",
    [pbLocal, pocketBaseExe(), join(root, "host", "pb_migrations"), join(root, "host", "pb_hooks")]
  )
  assert.equal(r.status, 0, r.out)
  assert.doesNotMatch(r.out, /SETUP THREW/, r.out)
  assert.match(r.out, /FIRST ALIVE/, "the second start stopped the first run's PocketBase: " + r.out)
  assert.match(r.out, /FIRST HEALTH 200/, r.out)
  assert.match(r.out, /SECOND THREW port \d+ is already in use/, r.out)
})

test("two starts with -Port 0 get different ports and both stay healthy (expected)", () => {
  const pbExe = pocketBaseExe()
  const mig = join(root, "host", "pb_migrations")
  const hooks = join(root, "host", "pb_hooks")
  const r = runPs(
    "param([string]$Lib,[string]$Exe,[string]$Mig,[string]$Hooks)\r\n" +
      ". $Lib\r\n" +
      "$tmp = Join-Path $env:TEMP ('tp-portguard-' + [guid]::NewGuid().ToString('N'))\r\n" +
      "$a = $null; $b = $null\r\n" +
      "try {\r\n" +
      "  foreach ($n in 'a','b') { New-Item -ItemType Directory -Path (Join-Path $tmp $n) | Out-Null }\r\n" +
      "  $a = Start-LocalPocketBase -PbExe $Exe -DataDir (Join-Path $tmp 'a') -MigDir $Mig -HookDir $Hooks -AdminEmail 'a@b.test' -AdminPassword 'password-123' -LogFile (Join-Path $tmp 'a.log') -ErrFile (Join-Path $tmp 'ae.log')\r\n" +
      "  $b = Start-LocalPocketBase -PbExe $Exe -DataDir (Join-Path $tmp 'b') -MigDir $Mig -HookDir $Hooks -Port 0 -AdminEmail 'a@b.test' -AdminPassword 'password-123' -LogFile (Join-Path $tmp 'b.log') -ErrFile (Join-Path $tmp 'be.log')\r\n" +
      "  Write-Output ('PORTS ' + $a.Port + ' ' + $b.Port)\r\n" +
      "  foreach ($i in @($a, $b)) {\r\n" +
      "    $h = Invoke-WebRequest -Uri ($i.BaseUrl + '/api/health') -UseBasicParsing -TimeoutSec 5\r\n" +
      "    Write-Output ('HEALTH ' + $i.Port + ' ' + $h.StatusCode)\r\n" +
      "  }\r\n" +
      "} catch {\r\n" +
      "  Write-Output ('THREW ' + $_.Exception.Message)\r\n" +
      "} finally {\r\n" +
      "  if ($a) { Stop-LocalPocketBase $a }\r\n" +
      "  if ($b) { Stop-LocalPocketBase $b }\r\n" +
      "  Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue\r\n" +
      "}\r\n",
    [pbLocal, pbExe, mig, hooks]
  )
  assert.equal(r.status, 0, r.out)
  assert.doesNotMatch(r.out, /THREW/, r.out)
  const m = r.out.match(/PORTS (\d+) (\d+)/)
  assert.ok(m, r.out)
  assert.notEqual(m[1], m[2], "both starts took the same port: " + r.out)
  assert.equal((r.out.match(/HEALTH \d+ 200/g) || []).length, 2, r.out)
})

test("the server gate keeps its scratch files in a folder of its own", () => {
  const src = readFileSync(verify, "utf8")
  assert.doesNotMatch(
    src,
    /^\$TmpRoot = Join-Path \$Root "_verify"\s*$/m,
    "tools/verify.ps1 puts every run's scratch files straight in _verify; a second gate run deletes them"
  )
  assert.match(src, /^\$TmpRoot = Join-Path \$VerifyRoot \("run_"/m, "tools/verify.ps1 has no per-run scratch folder")
})

test("the Node server gate does not default to a fixed port", async () => {
  const src = readFileSync(join(root, "host", "tools", "verify-server.mjs"), "utf8")
  assert.doesNotMatch(
    src,
    /process\.env\.TP_VERIFY_PORT\s*\|\|\s*\d+/,
    "host/tools/verify-server.mjs falls back to a fixed port; use getFreeLoopbackPort()"
  )
  assert.match(src, /await getFreeLoopbackPort\(\)/, "host/tools/verify-server.mjs does not pick a free port")
  const { getFreeLoopbackPort } = await import("../../tools/verify-server.mjs")
  const a = await getFreeLoopbackPort()
  const b = await getFreeLoopbackPort()
  assert.ok(Number.isInteger(a) && a > 0 && a < 65536, `bad port ${a}`)
  for (const port of [a, b]) {
    await new Promise((resolve, reject) => {
      const s = net.createServer()
      s.once("error", reject)
      s.listen(port, "127.0.0.1", () => s.close(resolve))
    })
  }
})
