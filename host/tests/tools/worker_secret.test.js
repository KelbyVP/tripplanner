/**
 * register-asset-worker.ps1 used to write TP_WORKER_PASSWORD in clear text
 * into %LOCALAPPDATA%\TripPlanner\run-<worker>.ps1. The password now goes
 * into a DPAPI file (ProtectedData, CurrentUser scope) next to the runner,
 * and the runner decrypts it at run time. Nobody types it: the script reuses
 * a stored credential or makes a random one and has provision-asset-worker.ps1
 * set it on the PocketBase host, over a hidden child process's stdin. Old
 * plaintext runners are moved into <Root>\_work\worker-runner-backup and
 * DPAPI-encrypted there. Every test uses a temp -Root and -LocalDir and a fake
 * provisioner, so none touches the live checkout, the real runner or a server.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { spawnSync } from "node:child_process"
import { repoRoot } from "../support/repo-root.js"
import { winFullPath } from "../support/win-path.js"

const root = repoRoot()
const shared = join(root, "host/tools/register-asset-worker.ps1")
const provisioner = join(root, "host/tools/provision-asset-worker.ps1")
const q = (p) => p.replace(/'/g, "''")
const FAKE = "fixture-" + Math.random().toString(36).slice(2) + "-pw'q"

function runPs(text, env = {}, input = "") {
  const dir = mkdtempSync(join(tmpdir(), "tp-wsecret-drv-"))
  const file = join(dir, "driver.ps1")
  try {
    writeFileSync(file, text, "ascii")
    const base = { ...process.env }
    delete base.TP_WORKER_PASSWORD
    delete base.TP_WORKER_EMAIL
    const r = spawnSync("powershell.exe", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", file], {
      encoding: "utf8",
      input,
      env: { ...base, ...env },
    })
    return { status: r.status, out: (r.stdout || "") + (r.stderr || "") }
  } finally {
    rmSync(dir, { recursive: true, force: true })
  }
}

function fakeRoot() {
  const r = mkdtempSync(join(tmpdir(), "tp-wsecret-root-"))
  mkdirSync(join(r, "host", "tools"), { recursive: true })
  writeFileSync(join(r, "host", "tools", "artwork-worker.mjs"), "// stub\n")
  return r
}

const OLD = "old-fixture-" + Math.random().toString(36).slice(2)

function walk(d) {
  if (!existsSync(d)) return []
  return readdirSync(d, { withFileTypes: true }).flatMap((e) =>
    e.isDirectory() ? walk(join(d, e.name)) : [join(d, e.name)])
}

// No file under any of these folders holds the secret in plain text,
// in UTF-8/ASCII or UTF-16LE.
function assertNoPlaintext(dirs, secret) {
  const u16 = Buffer.from(secret, "utf16le")
  for (const d of dirs) {
    for (const f of walk(d)) {
      const buf = readFileSync(f)
      assert.ok(!buf.includes(Buffer.from(secret, "utf8")), f + " holds the secret in plain text")
      assert.ok(!buf.includes(u16), f + " holds the secret in UTF-16")
    }
  }
}

function decrypt(file) {
  const r = runPs(
    "Add-Type -AssemblyName System.Security\n" +
      "$b = [Convert]::FromBase64String([System.IO.File]::ReadAllText('" + q(file) + "').Trim())\n" +
      "[Console]::Out.Write([Convert]::ToBase64String([System.Security.Cryptography.ProtectedData]::Unprotect($b, $null, 'CurrentUser')))"
  )
  return Buffer.from(r.out.trim(), "base64").toString("utf8")
}

const ENV = { TP_URL: "http://127.0.0.1:1" }

// The fake provisioner: the same two stdin lines the real one gets (the
// script, base64, then the JSON request). It appends what it saw, plus its own
// command line, to log.jsonl in its own folder, and answers like the real one
// unless PROV_FAIL is set.
function fakeProvisioner() {
  const d = mkdtempSync(join(tmpdir(), "tp-wsecret-prov-"))
  const log = join(d, "log.jsonl")
  writeFileSync(
    join(d, "prov.ps1"),
    "$utf8 = New-Object System.Text.UTF8Encoding $false\n" +
      "$reader = New-Object System.IO.StreamReader([Console]::OpenStandardInput(), $utf8)\n" +
      "$script = $reader.ReadLine()\n" +
      "$req = $reader.ReadLine()\n" +
      "$o = [ordered]@{ script = $script; request = $req; cmdline = [Environment]::CommandLine }\n" +
      "[System.IO.File]::AppendAllText('" + q(log) + "', ($o | ConvertTo-Json -Compress) + [char]10, $utf8)\n" +
      "if ($env:PROV_FAIL) { [Console]::Out.WriteLine('FAIL users returned HTTP 403'); exit 1 }\n" +
      "$e = ($req | ConvertFrom-Json).email\n" +
      "[Console]::Out.WriteLine('PROVISIONED created ' + $e)\n" +
      "exit 0\n",
    "ascii"
  )
  return {
    dir: d,
    arg: "-ProvisionCommand @('powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-File','" + q(join(d, "prov.ps1")) + "')",
    calls() {
      if (!existsSync(log)) return []
      return readFileSync(log, "utf8").trim().split(/\r?\n/).filter(Boolean).map((l) => {
        const o = JSON.parse(l)
        return { ...o, req: JSON.parse(o.request) }
      })
    },
  }
}

let PROV = null

function register(fake, localDir, { env = {}, extra = "" } = {}) {
  return runPs(
    "& '" + q(shared) + "' -TaskName 'TpSecretTest' -WorkerScript 'host\\tools\\artwork-worker.mjs' " +
      "-RunnerName 'run-test-worker.ps1' -WorkerArgs @('--dry-run') -Root '" + q(fake) + "' -LocalDir '" +
      q(localDir) + "' -NoRegister " + PROV.arg + " " + extra + "\nexit $LASTEXITCODE",
    { ...ENV, ...env }
  )
}

function lastPassword() {
  const calls = PROV.calls()
  assert.ok(calls.length > 0, "the provisioner was never called")
  return calls[calls.length - 1].req.password
}

function withDirs(fn) {
  const fake = fakeRoot()
  const dir = mkdtempSync(join(tmpdir(), "tp-wsecret-"))
  PROV = fakeProvisioner()
  try { fn(fake, dir) } finally {
    rmSync(dir, { recursive: true, force: true })
    rmSync(fake, { recursive: true, force: true })
    rmSync(PROV.dir, { recursive: true, force: true })
    PROV = null
  }
}

describe("worker account without a prompt", { skip: process.platform !== "win32" }, () => {
  it("never prompts and takes no password from stdin or the environment", () => {
    for (const rel of [
      "host/tools/register-asset-worker.ps1",
      "host/tools/worker-provision.ps1",
      "host/tools/worker-files.ps1",
      "host/tools/worker-task.ps1",
    ]) {
      const src = readFileSync(join(root, rel), "utf8")
      assert.doesNotMatch(src, /Read-Host/, rel)
      assert.doesNotMatch(src, /PasswordStdin/, rel)
      assert.doesNotMatch(src, /Get-TpEnv "TP_WORKER_PASSWORD"/, rel)
    }
  })

  it("makes a random password, provisions it over stdin, and stores it with DPAPI", () => withDirs((fake, dir) => {
    const r = register(fake, dir, { env: { TP_WORKER_PASSWORD: FAKE } })
    assert.equal(r.status, 0, r.out)
    const calls = PROV.calls()
    assert.equal(calls.length, 1)
    const pw = calls[0].req.password
    assert.match(pw, /^[A-Za-z0-9_-]{43}$/, "32 random bytes, base64url")
    assert.notEqual(pw, FAKE, "took the password from the environment")
    assert.equal(calls[0].req.email, "asset-worker@tripplanner.local")
    assert.equal(calls[0].req.url, "http://127.0.0.1:1", "the server does not listen on loopback; the request carries TP_URL")
    assert.ok(!calls[0].cmdline.includes(pw), "password on the provisioner command line")
    assert.equal(Buffer.from(calls[0].script, "base64").toString("utf8"), readFileSync(provisioner, "utf8"))
    assert.ok(!r.out.includes(pw), "password printed")
    assert.match(r.out, /asset-worker@tripplanner\.local created/)
    assert.equal(decrypt(join(dir, "TpSecretTest.password.dpapi")), pw)
    assert.equal(readFileSync(join(dir, "TpSecretTest.email"), "utf8"), "asset-worker@tripplanner.local")
    assertNoPlaintext([dir, fake], pw)
  }))

  it("reuses a stored credential: no second provision, same password", () => withDirs((fake, dir) => {
    assert.equal(register(fake, dir).status, 0)
    const pw = lastPassword()
    const again = register(fake, dir)
    assert.equal(again.status, 0, again.out)
    assert.match(again.out, /Reusing the stored worker credential for asset-worker@tripplanner\.local/)
    assert.equal(PROV.calls().length, 1, "provisioned again")
    assert.equal(decrypt(join(dir, "TpSecretTest.password.dpapi")), pw)
  }))

  it("-Rotate, an unreadable file or another account provisions a new password", () => withDirs((fake, dir) => {
    assert.equal(register(fake, dir).status, 0)
    const first = lastPassword()
    assert.equal(register(fake, dir, { extra: "-Rotate" }).status, 0)
    const second = lastPassword()
    assert.notEqual(second, first)
    assert.equal(decrypt(join(dir, "TpSecretTest.password.dpapi")), second)
    writeFileSync(join(dir, "TpSecretTest.password.dpapi"), "not-dpapi")
    assert.equal(register(fake, dir).status, 0)
    assert.equal(PROV.calls().length, 3)
    const other = register(fake, dir, { extra: "-WorkerEmail 'other-worker@tripplanner.local'" })
    assert.equal(other.status, 0, other.out)
    const calls = PROV.calls()
    assert.equal(calls.length, 4)
    assert.equal(calls[3].req.email, "other-worker@tripplanner.local")
    assert.equal(readFileSync(join(dir, "TpSecretTest.email"), "utf8"), "other-worker@tripplanner.local")
  }))

  it("TP_WORKER_EMAIL names the account when no -WorkerEmail is given", () => withDirs((fake, dir) => {
    const r = register(fake, dir, { env: { TP_WORKER_EMAIL: "env-worker@tripplanner.test" } })
    assert.equal(r.status, 0, r.out)
    assert.equal(PROV.calls()[0].req.email, "env-worker@tripplanner.test")
  }))

  it("a failed provision stores nothing and prints no password", () => withDirs((fake, dir) => {
    const r = register(fake, dir, { env: { PROV_FAIL: "1" } })
    assert.equal(r.status, 1, r.out)
    assert.match(r.out, /FAIL could not provision the worker account .*HTTP 403.*nothing stored/)
    assert.ok(!r.out.includes(lastPassword()))
    assert.ok(!existsSync(join(dir, "TpSecretTest.password.dpapi")))
    assert.ok(!existsSync(join(dir, "run-test-worker.ps1")))
  }))

  it("the default provisioner is a hidden ssh to server2019 with the request on stdin", () => {
    const src = readFileSync(shared, "utf8")
    assert.match(src, /\$ProvisionHost = "server2019"/)
    assert.match(src, /worker-provision\.ps1/)
    const body = readFileSync(join(root, "host/tools/worker-provision.ps1"), "utf8")
    assert.match(body, /@\("ssh", "-o", "BatchMode=yes", \$ProvisionHost, "powershell", "-NoProfile", "-NonInteractive", "-EncodedCommand", "\{BOOTSTRAP\}"\)/)
    assert.match(body, /\$psi\.CreateNoWindow = \$true/)
    assert.match(body, /\$psi\.UseShellExecute = \$false/)
    assert.match(body, /\$stdin\.WriteLine\(\$scriptB64\)/)
    assert.match(body, /\$stdin\.WriteLine\(\$request\)/)
    assert.match(body, /UTF8Encoding \$false/)
    const prov = readFileSync(provisioner, "utf8")
    assert.match(prov, /pb-superuser\.secrets\.json/)
    assert.match(prov, /\$topo\.loopback/)
    assert.match(prov, /\$topo\.tripplanner_port/)
    assert.match(prov, /\[Console\]::In\.ReadLine\(\)/)
    assert.match(prov, /asset_workers/)
    assert.doesNotMatch(prov, /Write-(Host|Output)[^\n]*\$password/)
    assert.doesNotMatch(prov, /\.(delete|Delete)\b|"Delete"/)
  })
})

describe("worker password storage", { skip: process.platform !== "win32" }, () => {
  it("the runner holds no password and reads it from a DPAPI file", () => withDirs((fake, dir) => {
    const r = register(fake, dir)
    assert.equal(r.status, 0, r.out)
    const pw = lastPassword()
    for (const name of readdirSync(dir)) {
      const body = readFileSync(join(dir, name), "latin1")
      assert.ok(!body.includes(pw), name + " holds the password in clear text")
    }
    const runner = readFileSync(join(dir, "run-test-worker.ps1"), "utf8")
    assert.match(runner, /ProtectedData\]::Unprotect/)
    assert.match(runner, /TpSecretTest\.password\.dpapi/)
    assert.match(runner, /\$env:TP_WORKER_EMAIL = 'asset-worker@tripplanner\.local'/)
    const located = /Set-Location '([^']*)'/.exec(runner)
    assert.ok(located, "runner does not use -Root")
    assert.equal(winFullPath(located[1]).toLowerCase(), winFullPath(fake).toLowerCase())
    assert.ok(!runner.toLowerCase().includes(root.toLowerCase()), "runner points at the live checkout")
  }))

  it("the runner sets TP_WORKER_PASSWORD from the DPAPI file before node starts", () => withDirs((fake, dir) => {
    const r = register(fake, dir)
    assert.equal(r.status, 0, r.out)
    const runner = readFileSync(join(dir, "run-test-worker.ps1"), "utf8")
    const cut = runner.indexOf("Set-Location")
    assert.ok(cut > 0, runner)
    const probe = runner.slice(0, cut) + "\nif ($env:TP_WORKER_PASSWORD -ceq $env:WANT) { 'ENV_OK' } else { 'ENV_BAD' }\n"
    const res = runPs(probe, { WANT: lastPassword() })
    assert.match(res.out, /ENV_OK/, res.out)
  }))

  it("refuses to run while a plaintext TP_WORKER_PASSWORD variable exists", () => withDirs((fake, dir) => {
    const r = register(fake, dir, { env: { TP_WORKER_PASSWORD: "x" }, extra: "-PlaintextEnvScope Process" })
    assert.equal(r.status, 1, r.out)
    assert.match(r.out, /TP_WORKER_PASSWORD exists in plain text/)
    assert.ok(!existsSync(join(dir, "run-test-worker.ps1")))
    assert.equal(PROV.calls().length, 0)
    const src = readFileSync(shared, "utf8")
    assert.match(src, /\[string\]\$PlaintextEnvScope = "User"/)
  }))

  it("moves old plaintext runners into <Root>\\_work, encrypted, and leaves no plaintext behind", () => withDirs((fake, dir) => {
    writeFileSync(join(dir, "run-artwork-worker.ps1"), "$env:TP_WORKER_PASSWORD = '" + OLD + "'\r\n")
    writeFileSync(join(dir, "run-caption-worker.ps1.bak"), "$env:TP_WORKER_PASSWORD = \"" + OLD + "\"\r\n")
    writeFileSync(join(dir, "notes.txt"), "nothing secret\r\n")
    const r = register(fake, dir)
    assert.equal(r.status, 0, r.out)
    assert.ok(!r.out.includes(OLD), "old password printed")
    assert.ok(existsSync(join(dir, "notes.txt")))
    const bk = join(fake, "_work", "worker-runner-backup")
    const stamps = readdirSync(bk)
    assert.equal(stamps.length, 1)
    assert.deepEqual(readdirSync(join(bk, stamps[0])).sort(), ["run-artwork-worker.ps1.dpapi", "run-caption-worker.ps1.bak.dpapi"])
    assertNoPlaintext([dir, bk], OLD)
    assert.equal(decrypt(join(bk, stamps[0], "run-artwork-worker.ps1.dpapi")), "$env:TP_WORKER_PASSWORD = '" + OLD + "'\r\n")
  }))

  it("encrypts plaintext files already in the backup folder (backups from before encryption)", () => withDirs((fake, dir) => {
    const stamp = join(fake, "_work", "worker-runner-backup", "20261102-220933")
    mkdirSync(stamp, { recursive: true })
    writeFileSync(join(stamp, "run-artwork-worker.ps1"), "$env:TP_WORKER_PASSWORD = '" + OLD + "'\r\n")
    const r = register(fake, dir)
    assert.equal(r.status, 0, r.out)
    assert.ok(!r.out.includes(OLD), "old password printed")
    assert.deepEqual(readdirSync(stamp), ["run-artwork-worker.ps1.dpapi"])
    assertNoPlaintext([dir, join(fake, "_work", "worker-runner-backup")], OLD)
    assert.match(decrypt(join(stamp, "run-artwork-worker.ps1.dpapi")), /TP_WORKER_PASSWORD/)
  }))

  it("encrypts old runners only after the new DPAPI password file is written", () => {
    const src = readFileSync(shared, "utf8")
    const write = src.indexOf("[System.IO.File]::WriteAllText($credFile")
    const protect = src.indexOf("[void](Protect-PlaintextRunners)")
    assert.ok(write > 0 && protect > write, "Protect-PlaintextRunners must run after the password file is written")
    assert.doesNotMatch(src, /Move-PlaintextRunners/)
  })

  it("refuses a -BackupDir outside <Root>\\_work", () => withDirs((fake, dir) => {
    const outside = mkdtempSync(join(tmpdir(), "tp-wsecret-bk-"))
    try {
      for (const bd of [outside, join(fake, "notwork"), join(fake, "_work"), join(fake, "_work", "..", "x"), "rel\\bk"]) {
        const r = register(fake, dir, { extra: "-BackupDir '" + q(bd) + "'" })
        assert.equal(r.status, 1, bd + ": " + r.out)
        assert.match(r.out, /-BackupDir must be/)
        assert.ok(!existsSync(join(dir, "TpSecretTest.password.dpapi")), bd)
      }
      assert.equal(PROV.calls().length, 0)
      const ok = register(fake, dir, { extra: "-BackupDir '" + q(join(fake, "_work", "bk2")) + "'" })
      assert.equal(ok.status, 0, ok.out)
    } finally {
      rmSync(outside, { recursive: true, force: true })
    }
  }))

  it("a real registration reads back the action and the account", () => withDirs((fake, dir) => {
    const name = "TpSecretReg-" + Math.random().toString(36).slice(2, 8)
    try {
      const r = runPs(
        "& '" + q(shared) + "' -TaskName '" + name + "' -WorkerScript 'host\\tools\\artwork-worker.mjs' " +
          "-RunnerName 'run-test-worker.ps1' -WorkerArgs @('--dry-run') -Root '" + q(fake) + "' -LocalDir '" +
          q(dir) + "' " + PROV.arg + "\nexit $LASTEXITCODE",
        ENV
      )
      assert.equal(r.status, 0, r.out)
      assert.match(r.out, /read back OK/)
      assert.ok(!r.out.includes(lastPassword()), "password printed")
      const shape = readFileSync(join(root, "host/tools/worker-task.ps1"), "utf8")
      for (const k of ["execute", "arguments", "workingDirectory", "userId", "logonType", "runLevel"]) {
        assert.match(shape, new RegExp("\\b" + k + "\\s*=\\s*\\[string\\]\\$"), k + " not read back")
      }
    } finally {
      runPs("Unregister-ScheduledTask -TaskName '" + name + "' -Confirm:$false -ErrorAction SilentlyContinue")
    }
  }))

  it("-CleanupOnly moves and encrypts plaintext runners without provisioning", () => withDirs((fake, dir) => {
    writeFileSync(join(dir, "run-artwork-worker.ps1"), "$env:TP_WORKER_PASSWORD = '" + OLD + "'\r\n")
    const r = runPs("& '" + q(shared) + "' -TaskName X -Root '" + q(fake) + "' -LocalDir '" + q(dir) + "' -CleanupOnly " + PROV.arg + "\nexit $LASTEXITCODE")
    assert.equal(r.status, 0, r.out)
    assert.match(r.out, /Moved or encrypted 1 plaintext runner/)
    assert.deepEqual(readdirSync(dir), [])
    assert.equal(PROV.calls().length, 0)
    assertNoPlaintext([dir, join(fake, "_work", "worker-runner-backup")], OLD)
  }))

  it("has no hard time limits by default: PT0S and an indefinite repeat", () => {
    const run = (extra) => runPs("& '" + q(shared) + "' -TaskName X -PrintOnly " + extra + "\nexit $LASTEXITCODE")
    // PrintOnly also reports triggerKind and the action (asset_watch.test.js
    // pins those); this test owns the time-limit keys.
    const shape = (r) => {
      const s = JSON.parse(r.out.trim())
      return { triggerKind: s.triggerKind, executionTimeLimit: s.executionTimeLimit, repetitionInterval: s.repetitionInterval, repetitionDuration: s.repetitionDuration }
    }
    const def = run("")
    assert.equal(def.status, 0, def.out)
    assert.deepEqual(shape(def), { triggerKind: "once", executionTimeLimit: "PT0S", repetitionInterval: "PT1M", repetitionDuration: "" })
    const set = run("-ExecutionTimeLimit PT20M -RepetitionDuration P1D")
    assert.deepEqual(shape(set), { triggerKind: "once", executionTimeLimit: "PT20M", repetitionInterval: "PT1M", repetitionDuration: "P1D" })
    const bad = run("-ExecutionTimeLimit 20min")
    assert.equal(bad.status, 1, bad.out)
    const src = readFileSync(shared, "utf8")
    assert.doesNotMatch(src, /9999/)
    assert.doesNotMatch(src, /-Minutes 20/)
    assert.match(src, /Get-ScheduledTask -TaskName \$TaskName\r?\n\$got = Get-Shape/)
  })

  it("the default root is this checkout and the default runner folder is %LOCALAPPDATA%\\TripPlanner", () => {
    const src = readFileSync(shared, "utf8")
    assert.match(src, /Join-Path \$env:LOCALAPPDATA "TripPlanner"/)
    assert.match(src, /Split-Path -Parent \(Split-Path -Parent \$PSScriptRoot\)/)
    assert.doesNotMatch(src, /D:\\projects\\tripplanner/i)
    assert.match(src, /RUN IT AS THE TASK'S ACCOUNT/)
  })
})
