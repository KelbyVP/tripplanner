/**
 * register-asset-worker.ps1 used to write TP_WORKER_PASSWORD in clear text
 * into %LOCALAPPDATA%\TripPlanner\run-<worker>.ps1. The password now goes
 * into a DPAPI file (ProtectedData, CurrentUser scope) next to the runner,
 * and the runner decrypts it at run time. The password comes from a prompt
 * or stdin, never the environment. Old plaintext runners are moved into
 * <Root>\_work\worker-runner-backup. Every test uses a temp -Root and
 * -LocalDir, so none touches the live checkout or the real runner.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { spawnSync } from "node:child_process"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const shared = join(root, "host/tools/register-asset-worker.ps1")
const q = (p) => p.replace(/'/g, "''")
const FAKE = "fixture-" + Math.random().toString(36).slice(2) + "-pw'q"

function runPs(text, env = {}, input = "") {
  const dir = mkdtempSync(join(tmpdir(), "tp-wsecret-drv-"))
  const file = join(dir, "driver.ps1")
  try {
    writeFileSync(file, text, "ascii")
    const base = { ...process.env }
    delete base.TP_WORKER_PASSWORD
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

const ENV = { TP_URL: "http://127.0.0.1:1", TP_WORKER_EMAIL: "worker@tripplanner.test" }

function register(fake, localDir, { env = {}, input = FAKE + "\n", extra = "-PasswordStdin" } = {}) {
  return runPs(
    "& '" + q(shared) + "' -TaskName 'TpSecretTest' -WorkerScript 'host\\tools\\artwork-worker.mjs' " +
      "-RunnerName 'run-test-worker.ps1' -WorkerArgs @('--dry-run') -Root '" + q(fake) + "' -LocalDir '" +
      q(localDir) + "' -NoRegister " + extra + "\nexit $LASTEXITCODE",
    { ...ENV, ...env },
    input
  )
}

function withDirs(fn) {
  const fake = fakeRoot()
  const dir = mkdtempSync(join(tmpdir(), "tp-wsecret-"))
  try { fn(fake, dir) } finally {
    rmSync(dir, { recursive: true, force: true })
    rmSync(fake, { recursive: true, force: true })
  }
}

describe("worker password storage", () => {
  it("the runner holds no password and reads it from a DPAPI file", () => withDirs((fake, dir) => {
    const r = register(fake, dir)
    assert.equal(r.status, 0, r.out)
    assert.ok(!r.out.includes(FAKE), "password printed")
    for (const name of readdirSync(dir)) {
      const body = readFileSync(join(dir, name), "latin1")
      assert.ok(!body.includes(FAKE), name + " holds the password in clear text")
      assert.ok(!body.includes(FAKE.replace(/'/g, "''")), name + " holds the escaped password")
    }
    const runner = readFileSync(join(dir, "run-test-worker.ps1"), "utf8")
    assert.match(runner, /ProtectedData\]::Unprotect/)
    assert.match(runner, /TpSecretTest\.password\.dpapi/)
    assert.ok(runner.includes("Set-Location '" + q(fake) + "'"), "runner does not use -Root")
    assert.ok(!runner.toLowerCase().includes(root.toLowerCase()), "runner points at the live checkout")
    const cred = join(dir, "TpSecretTest.password.dpapi")
    assert.ok(existsSync(cred), "no DPAPI file")
    const dec = runPs(
      "Add-Type -AssemblyName System.Security\n" +
        "$b = [Convert]::FromBase64String([System.IO.File]::ReadAllText('" + q(cred) + "').Trim())\n" +
        "$p = [System.Text.Encoding]::UTF8.GetString([System.Security.Cryptography.ProtectedData]::Unprotect($b, $null, 'CurrentUser'))\n" +
        "if ($p -ceq $env:WANT) { 'DPAPI_OK' } else { 'DPAPI_MISMATCH' }",
      { WANT: FAKE }
    )
    assert.match(dec.out, /DPAPI_OK/, dec.out)
  }))

  it("the runner sets TP_WORKER_PASSWORD from the DPAPI file before node starts", () => withDirs((fake, dir) => {
    const r = register(fake, dir)
    assert.equal(r.status, 0, r.out)
    const runner = readFileSync(join(dir, "run-test-worker.ps1"), "utf8")
    const cut = runner.indexOf("Set-Location")
    assert.ok(cut > 0, runner)
    const probe = runner.slice(0, cut) + "\nif ($env:TP_WORKER_PASSWORD -ceq $env:WANT) { 'ENV_OK' } else { 'ENV_BAD' }\n"
    const res = runPs(probe, { WANT: FAKE })
    assert.match(res.out, /ENV_OK/, res.out)
  }))

  it("ignores a password in the environment; stdin or a prompt is required", () => withDirs((fake, dir) => {
    const r = register(fake, dir, { env: { TP_WORKER_PASSWORD: FAKE }, input: "" })
    assert.notEqual(r.status, 0, r.out)
    assert.match(r.out, /no password given/)
    assert.ok(!existsSync(join(dir, "TpSecretTest.password.dpapi")))
  }))

  it("refuses to run while a plaintext TP_WORKER_PASSWORD variable exists", () => withDirs((fake, dir) => {
    const r = register(fake, dir, { env: { TP_WORKER_PASSWORD: "x" }, extra: "-PasswordStdin -PlaintextEnvScope Process" })
    assert.equal(r.status, 1, r.out)
    assert.match(r.out, /TP_WORKER_PASSWORD exists in plain text/)
    assert.ok(!existsSync(join(dir, "run-test-worker.ps1")))
    const src = readFileSync(shared, "utf8")
    assert.match(src, /\[string\]\$PlaintextEnvScope = "User"/)
  }))

  it("moves old plaintext runners and backups into <Root>\\_work and leaves none behind", () => withDirs((fake, dir) => {
    writeFileSync(join(dir, "run-artwork-worker.ps1"), "$env:TP_WORKER_PASSWORD = 'old-fixture'\r\n")
    writeFileSync(join(dir, "run-caption-worker.ps1.bak"), "$env:TP_WORKER_PASSWORD = \"old-fixture\"\r\n")
    writeFileSync(join(dir, "notes.txt"), "nothing secret\r\n")
    const r = register(fake, dir)
    assert.equal(r.status, 0, r.out)
    assert.ok(!r.out.includes("old-fixture"), "old password printed")
    for (const name of readdirSync(dir)) {
      assert.ok(!readFileSync(join(dir, name), "latin1").includes("old-fixture"), name + " still plaintext")
    }
    assert.ok(existsSync(join(dir, "notes.txt")))
    const bk = join(fake, "_work", "worker-runner-backup")
    const stamps = readdirSync(bk)
    assert.equal(stamps.length, 1)
    assert.deepEqual(readdirSync(join(bk, stamps[0])).sort(), ["run-artwork-worker.ps1", "run-caption-worker.ps1.bak"])
  }))

  it("-CleanupOnly moves plaintext runners without asking for a password", () => withDirs((fake, dir) => {
    writeFileSync(join(dir, "run-artwork-worker.ps1"), "$env:TP_WORKER_PASSWORD = 'old-fixture'\r\n")
    const r = runPs("& '" + q(shared) + "' -TaskName X -Root '" + q(fake) + "' -LocalDir '" + q(dir) + "' -CleanupOnly\nexit $LASTEXITCODE")
    assert.equal(r.status, 0, r.out)
    assert.match(r.out, /Moved 1 plaintext runner/)
    assert.deepEqual(readdirSync(dir), [])
  }))

  it("has no hard time limits by default: PT0S and an indefinite repeat", () => {
    const run = (extra) => runPs("& '" + q(shared) + "' -TaskName X -PrintOnly " + extra + "\nexit $LASTEXITCODE")
    const def = run("")
    assert.equal(def.status, 0, def.out)
    assert.deepEqual(JSON.parse(def.out.trim()), { executionTimeLimit: "PT0S", repetitionInterval: "PT1M", repetitionDuration: "" })
    const set = run("-ExecutionTimeLimit PT20M -RepetitionDuration P1D")
    assert.deepEqual(JSON.parse(set.out.trim()), { executionTimeLimit: "PT20M", repetitionInterval: "PT1M", repetitionDuration: "P1D" })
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
    assert.doesNotMatch(src, /Get-TpEnv "TP_WORKER_PASSWORD"/)
    assert.match(src, /RUN IT AS THE TASK'S ACCOUNT/)
  })
})