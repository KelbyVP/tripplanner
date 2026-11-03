/**
 * register-asset-worker.ps1 used to write TP_WORKER_PASSWORD in clear text
 * into %LOCALAPPDATA%\TripPlanner\run-<worker>.ps1. The password now goes
 * into a DPAPI file (ProtectedData, CurrentUser scope) next to the
 * runner, and the runner decrypts it at run time. A test run of the register
 * script once overwrote the real runner with a fixture password, so the
 * script also takes -LocalDir and -NoRegister and these tests use both.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { spawnSync } from "node:child_process"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const shared = join(root, "host/tools/register-asset-worker.ps1")
const q = (p) => p.replace(/'/g, "''")
const FAKE = "fixture-" + Math.random().toString(36).slice(2) + "-pw'q"

function runPs(text, env) {
  const dir = mkdtempSync(join(tmpdir(), "tp-wsecret-drv-"))
  const file = join(dir, "driver.ps1")
  try {
    writeFileSync(file, text, "ascii")
    const r = spawnSync("powershell.exe", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", file], {
      encoding: "utf8",
      env: { ...process.env, ...env },
    })
    return { status: r.status, out: (r.stdout || "") + (r.stderr || "") }
  } finally {
    rmSync(dir, { recursive: true, force: true })
  }
}

function register(localDir) {
  return runPs(
    "& '" + q(shared) + "' -TaskName 'TpSecretTest' -WorkerScript 'host\\tools\\artwork-worker.mjs' " +
      "-RunnerName 'run-test-worker.ps1' -WorkerArgs @('--dry-run') -LocalDir '" + q(localDir) + "' -NoRegister",
    { TP_URL: "http://127.0.0.1:1", TP_WORKER_EMAIL: "worker@tripplanner.test", TP_WORKER_PASSWORD: FAKE }
  )
}

describe("worker password storage", () => {
  it("the runner holds no password and reads it from a DPAPI file", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-wsecret-"))
    try {
      const r = register(dir)
      assert.equal(r.status, 0, r.out)
      assert.doesNotMatch(r.out, new RegExp(FAKE.replace(/[^a-z0-9]/gi, ".")))
      for (const name of readdirSync(dir)) {
        const body = readFileSync(join(dir, name), "latin1")
        assert.ok(!body.includes(FAKE), name + " holds the password in clear text")
        assert.ok(!body.includes(FAKE.replace(/'/g, "''")), name + " holds the escaped password")
      }
      const runner = readFileSync(join(dir, "run-test-worker.ps1"), "utf8")
      assert.match(runner, /ProtectedData\]::Unprotect/)
      assert.match(runner, /TpSecretTest\.password\.dpapi/)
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
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("the runner sets TP_WORKER_PASSWORD from the DPAPI file before node starts", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-wsecret-"))
    try {
      const r = register(dir)
      assert.equal(r.status, 0, r.out)
      const runnerPath = join(dir, "run-test-worker.ps1")
      const runner = readFileSync(runnerPath, "utf8")
      const cut = runner.indexOf("Set-Location")
      assert.ok(cut > 0, runner)
      const probe = runner.slice(0, cut) + "\nif ($env:TP_WORKER_PASSWORD -ceq $env:WANT) { 'ENV_OK' } else { 'ENV_BAD' }\n"
      const res = runPs(probe, { WANT: FAKE, TP_WORKER_PASSWORD: "" })
      assert.match(res.out, /ENV_OK/, res.out)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("the default runner folder is still %LOCALAPPDATA%\\TripPlanner", () => {
    const src = readFileSync(shared, "utf8")
    assert.match(src, /Join-Path \$env:LOCALAPPDATA "TripPlanner"/)
    assert.doesNotMatch(src, /\$env:TP_WORKER_PASSWORD = '\$\(Esc-Single \$password\)'/)
  })
})
