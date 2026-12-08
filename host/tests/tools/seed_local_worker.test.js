/**
 * The local trip seed prints a distinct asset-worker user, and that user has
 * one asset_workers row. Kelby and Jill stay the owners of their own accounts.
 */
import { describe, it, after } from "node:test"
import assert from "node:assert/strict"
import { spawn, spawnSync } from "node:child_process"
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { join } from "node:path"
import PocketBase from "pocketbase"
import { repoRoot } from "../support/repo-root.js"
import { PASSWORD, USERS } from "../../../kit/data/trips/reference-trip-data.js"

const root = repoRoot()
const PORT = 18098
const ADMIN_EMAIL = "admin@tripplanner.test"
const ADMIN_PASSWORD = "AdminPass-TripPlanner-01!"
const scratch = join(root, "_work", "pr7-seed-local-worker")
const dataDir = join(scratch, "pb_data")
const pidFile = join(scratch, "pb.pid")

const KELBY_EMAIL = USERS.find((u) => u.key === "kelby").email
const JILL_EMAIL = USERS.find((u) => u.key === "jill").email

/** Drop the test runner's IPC handles. A child that inherits them does not exit. */
function childEnv(extra) {
  const env = {}
  for (const key of [
    "PATH",
    "SystemRoot",
    "WINDIR",
    "TEMP",
    "TMP",
    "USERPROFILE",
    "APPDATA",
    "LOCALAPPDATA",
    "HOMEDRIVE",
    "HOMEPATH",
    "PATHEXT",
    "COMSPEC",
    "PROGRAMFILES",
  ]) {
    if (process.env[key]) env[key] = process.env[key]
  }
  return Object.assign(env, extra)
}

function runNode(args, env) {
  return new Promise((resolve, reject) => {
    const child = spawn(process.execPath, args, {
      cwd: root,
      env,
      windowsHide: true,
    })
    let stdout = ""
    let stderr = ""
    const timer = setTimeout(() => {
      child.kill()
      reject(new Error("timed out: " + args.join(" ") + "\n" + stdout + stderr))
    }, 180000)
    child.stdout.setEncoding("utf8")
    child.stderr.setEncoding("utf8")
    child.stdout.on("data", (chunk) => {
      stdout += chunk
    })
    child.stderr.on("data", (chunk) => {
      stderr += chunk
    })
    child.on("error", (err) => {
      clearTimeout(timer)
      reject(err)
    })
    child.on("close", (status) => {
      clearTimeout(timer)
      resolve({ status, stdout, stderr })
    })
  })
}

function stopPocketBase() {
  if (!existsSync(pidFile)) return
  const pid = Number(readPid())
  if (pid) {
    spawnSync("taskkill", ["/PID", String(pid), "/F"], {
      windowsHide: true,
      timeout: 15000,
    })
  }
  try {
    rmSync(pidFile, { force: true })
  } catch {
    /* the next start clears the port */
  }
}

function readPid() {
  try {
    return readFileSync(pidFile, "utf8").trim()
  } catch {
    return ""
  }
}

function startPocketBase() {
  mkdirSync(scratch, { recursive: true })
  stopPocketBase()
  rmSync(dataDir, { recursive: true, force: true })
  mkdirSync(dataDir, { recursive: true })
  const driver = join(scratch, "start.ps1")
  writeFileSync(
    driver,
    [
      "param([string]$Lib,[string]$Exe,[string]$Data,[string]$Mig,[string]$Hooks,[int]$Port,[string]$Log,[string]$Err,[string]$PidFile)",
      ". $Lib",
      "$inst = Start-LocalPocketBase -PbExe $Exe -DataDir $Data -MigDir $Mig -HookDir $Hooks -Port $Port -AdminEmail '" +
        ADMIN_EMAIL +
        "' -AdminPassword '" +
        ADMIN_PASSWORD +
        "' -LogFile $Log -ErrFile $Err",
      "Set-Content -LiteralPath $PidFile -Value $inst.Process.Id -Encoding ascii",
      "Write-Output $inst.BaseUrl",
      "",
    ].join("\r\n"),
    "ascii"
  )
  const started = spawnSync(
    "powershell.exe",
    [
      "-NoProfile",
      "-NonInteractive",
      "-ExecutionPolicy",
      "Bypass",
      "-File",
      driver,
      join(root, "host", "tools", "pb-local.ps1"),
      join(root, "host", "pocketbase.exe"),
      dataDir,
      join(root, "host", "pb_migrations"),
      join(root, "host", "pb_hooks"),
      String(PORT),
      join(scratch, "pb.log"),
      join(scratch, "pb.err"),
      pidFile,
    ],
    { encoding: "utf8", cwd: root, windowsHide: true, timeout: 120000 }
  )
  const out = (started.stdout || "") + (started.stderr || "")
  if (started.status !== 0) {
    throw new Error("local pocketbase did not start: " + out)
  }
  const url = (started.stdout || "").trim().split(/\r?\n/).filter(Boolean).pop()
  if (!url || !url.startsWith("http://127.0.0.1:" + PORT)) {
    throw new Error("local pocketbase returned no loopback url: " + out)
  }
  return url
}

describe("seed-local-trip asset worker", { skip: process.platform !== "win32" }, () => {
  after(() => {
    stopPocketBase()
  })

  it("prints a worker email that is not kelby or jill, with one asset_workers row", async () => {
    const url = startPocketBase()
    const seeded = await runNode(
      ["host/tools/seed-local-trip.mjs"],
      childEnv({
        TP_URL: url,
        TP_ADMIN_EMAIL: ADMIN_EMAIL,
        TP_ADMIN_PASSWORD: ADMIN_PASSWORD,
      })
    )
    assert.equal(seeded.status, 0, seeded.stdout + "\n" + seeded.stderr)
    const report = JSON.parse(seeded.stdout)
    assert.notEqual(report.worker.email, KELBY_EMAIL)
    assert.notEqual(report.worker.email, JILL_EMAIL)
    assert.notEqual(report.worker.email.toLowerCase(), "kelbyvp@gmail.com")
    assert.notEqual(report.worker.email.toLowerCase(), "jillvp@hotmail.com")
    assert.notEqual(report.worker.password, PASSWORD)

    const admin = new PocketBase(url)
    admin.autoCancellation(false)
    await admin.collection("_superusers").authWithPassword(ADMIN_EMAIL, ADMIN_PASSWORD)
    const users = await admin.collection("users").getFullList()
    const kelby = users.find((u) => u.email === KELBY_EMAIL)
    const jill = users.find((u) => u.email === JILL_EMAIL)
    const worker = users.find((u) => u.email === report.worker.email)
    assert.ok(kelby, "kelby user missing")
    assert.ok(jill, "jill user missing")
    assert.ok(worker, "printed worker email has no users row")
    assert.notEqual(worker.id, kelby.id)
    assert.notEqual(worker.id, jill.id)
    const rows = (await admin.collection("asset_workers").getFullList()).filter(
      (row) => row.user === worker.id
    )
    assert.equal(rows.length, 1)

    const session = new PocketBase(url)
    session.autoCancellation(false)
    await session.collection("users").authWithPassword(
      report.worker.email,
      report.worker.password
    )
    assert.equal(session.authStore.record.id, worker.id)
  })

  it("exits when the admin credentials are missing", async () => {
    const result = await runNode(
      ["host/tools/seed-local-trip.mjs"],
      childEnv({
        TP_URL: "http://127.0.0.1:" + PORT,
        TP_ADMIN_EMAIL: "",
        TP_ADMIN_PASSWORD: "",
      })
    )
    assert.equal(result.status, 2)
    assert.match(result.stderr, /TP_ADMIN_EMAIL/)
  })

  it("exits when the password is missing and the email is set", async () => {
    const result = await runNode(
      ["host/tools/seed-local-trip.mjs"],
      childEnv({
        TP_URL: "http://127.0.0.1:" + PORT,
        TP_ADMIN_EMAIL: ADMIN_EMAIL,
      })
    )
    assert.equal(result.status, 2)
    assert.match(result.stderr, /TP_ADMIN_EMAIL/)
  })

  it("exits when no url is set", async () => {
    const result = await runNode(
      ["host/tools/seed-local-trip.mjs"],
      childEnv({
        TP_ADMIN_EMAIL: ADMIN_EMAIL,
        TP_ADMIN_PASSWORD: ADMIN_PASSWORD,
      })
    )
    assert.equal(result.status, 2)
    assert.match(result.stderr, /no TP_URL/)
  })

  it("exits when the url is not loopback", async () => {
    const result = await runNode(
      ["host/tools/seed-local-trip.mjs"],
      childEnv({
        TP_URL: "http://example.test:9",
        TP_ADMIN_EMAIL: ADMIN_EMAIL,
        TP_ADMIN_PASSWORD: ADMIN_PASSWORD,
      })
    )
    assert.equal(result.status, 2)
    assert.match(result.stderr, /loopback/)
  })
})
