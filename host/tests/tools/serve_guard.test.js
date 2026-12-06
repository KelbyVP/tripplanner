/**
 * C16 residual: `serve` still applies migrations, so a restart is still the
 * migration event.
 *
 * docs/tdd-01-architecture.md kept C16 open on exactly this. The 2026-08-25
 * deploy proved the cost: pipeline/contract.js asserts every descriptor
 * against the live schema at boot and fails closed, so a hook set copied
 * beside a migration nobody had applied held :8091 down for about two and a
 * half minutes - the boot the hooks were refusing was the only boot that
 * would have run the migration. host/tools/migrate-up.mjs and the
 * SESSION-HANDOFF-2026-08-25 order fixed the PROCEDURE. The MECHANISM still
 * permitted the old order: nothing in the tree stopped `serve` from being the
 * first thing an operator ran after copying files.
 *
 * The guard closes it. Before either production start path spawns `serve`, it
 * compares the migration FILES on disk against the `_migrations` rows in
 * data.db and refuses when any file has never been applied. Refuse, never
 * apply: an unattended migrate at boot would take DDL on the production
 * database with no rollback point, and C26 says rollback is a pb_data restore,
 * not a `migrate down`.
 *
 * Seams covered: tool -> filesystem (the migration listing), tool -> SQLite
 * (the applied set, including under a live WAL holder), tool -> CLI (both exit
 * codes and every refusal reason), PowerShell -> node (the dot-sourced
 * helper), and ops script -> guard (both production start paths call it, and
 * both call it BEFORE they touch the listener).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { spawnSync } from "node:child_process"
import {
  existsSync,
  mkdirSync,
  mkdtempSync,
  readFileSync,
  rmSync,
  writeFileSync,
} from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { DatabaseSync } from "node:sqlite"
import { repoRoot } from "../support/repo-root.js"
import {
  decidePending,
  formatDecision,
  mainArgs,
  mainResult,
  migrationFilesOn,
  readAppliedFiles,
} from "../../tools/serve-guard.mjs"

const root = repoRoot()
const guardMjs = join(root, "host/tools/serve-guard.mjs")
const guardPs1 = join(root, "host/tools/pb-serve-guard.ps1")

function read(rel) {
  return readFileSync(join(root, rel), "utf8")
}

/** A migrations directory holding exactly these file names. */
function fixtureMigrations(names) {
  const dir = mkdtempSync(join(tmpdir(), "tp-guard-mig-"))
  for (const name of names) writeFileSync(join(dir, name), "// migration\n")
  return dir
}

/** A pb_data directory whose data.db declares exactly these applied files. */
function fixtureData(applied, { table = true } = {}) {
  const dir = mkdtempSync(join(tmpdir(), "tp-guard-data-"))
  const db = new DatabaseSync(join(dir, "data.db"))
  if (table) {
    db.exec("CREATE TABLE _migrations (file TEXT PRIMARY KEY, applied INTEGER)")
    for (const name of applied) {
      db.prepare("INSERT INTO _migrations (file, applied) VALUES (?, 1)").run(name)
    }
  } else {
    db.exec("CREATE TABLE something_else (a INTEGER)")
  }
  db.close()
  return dir
}

describe("serve-guard: the migration files on disk", () => {
  it("lists every .js migration, sorted (expected)", () => {
    const dir = fixtureMigrations(["002_b.js", "001_a.js", "003_c.js"])
    try {
      assert.deepEqual(migrationFilesOn(dir), ["001_a.js", "002_b.js", "003_c.js"])
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("ignores a subdirectory and a non-.js file (edge)", () => {
    const dir = fixtureMigrations(["001_a.js", "notes.txt", "old.js.bak"])
    mkdirSync(join(dir, "archive"))
    writeFileSync(join(dir, "archive", "099_z.js"), "// buried\n")
    try {
      assert.deepEqual(migrationFilesOn(dir), ["001_a.js"])
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("throws when the migrations directory is missing (error)", () => {
    assert.throws(
      () => migrationFilesOn(join(tmpdir(), "tp-guard-absent-" + Date.now())),
      /migrations dir missing/
    )
  })
})

describe("serve-guard: the pending decision", () => {
  const readApplied = (names) => () => ({ ok: true, applied: new Set(names) })

  it("is safe to serve when every file on disk is applied (expected)", () => {
    const migDir = fixtureMigrations(["001_a.js", "002_b.js"])
    try {
      const d = decidePending({
        migrationsDir: migDir,
        dataDir: "unused",
        readApplied: readApplied(["001_a.js", "002_b.js"]),
      })
      assert.equal(d.ok, true)
      assert.deepEqual(d.pending, [])
      assert.equal(d.total, 2)
    } finally {
      rmSync(migDir, { recursive: true, force: true })
    }
  })

  it("names exactly the unapplied files, in order (expected)", () => {
    const migDir = fixtureMigrations(["001_a.js", "002_b.js", "003_c.js"])
    try {
      const d = decidePending({
        migrationsDir: migDir,
        dataDir: "unused",
        readApplied: readApplied(["001_a.js"]),
      })
      assert.equal(d.ok, false)
      assert.deepEqual(d.pending, ["002_b.js", "003_c.js"])
    } finally {
      rmSync(migDir, { recursive: true, force: true })
    }
  })

  it("an applied migration whose file is gone is not pending (edge)", () => {
    // History drift is `pocketbase migrate history-sync`'s business. A guard
    // that refused here would refuse every start after a migration was
    // renamed, and that refusal names no action the operator can take here.
    const migDir = fixtureMigrations(["001_a.js"])
    try {
      const d = decidePending({
        migrationsDir: migDir,
        dataDir: "unused",
        readApplied: readApplied(["001_a.js", "000_retired.js"]),
      })
      assert.equal(d.ok, true)
      assert.deepEqual(d.pending, [])
    } finally {
      rmSync(migDir, { recursive: true, force: true })
    }
  })

  it("refuses when the applied set cannot be read (error)", () => {
    // Fail closed. An unreadable _migrations is not evidence that nothing is
    // pending; falling through to serve here restores the whole mechanism.
    const migDir = fixtureMigrations(["001_a.js"])
    try {
      const d = decidePending({
        migrationsDir: migDir,
        dataDir: "unused",
        readApplied: () => ({ ok: false, reason: "no data.db" }),
      })
      assert.equal(d.ok, false)
      assert.deepEqual(d.pending, [])
      assert.match(d.reason, /no data\.db/)
    } finally {
      rmSync(migDir, { recursive: true, force: true })
    }
  })
})

describe("serve-guard: reading _migrations", () => {
  it("reads the applied file names out of a real data.db (expected)", () => {
    const dataDir = fixtureData(["001_a.js", "1640988000_init.go"])
    try {
      const r = readAppliedFiles(dataDir)
      assert.equal(r.ok, true)
      assert.equal(r.applied.has("001_a.js"), true)
      assert.equal(r.applied.has("1640988000_init.go"), true)
    } finally {
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("reads while a live WAL connection holds the database open (edge)", () => {
    // The human path is `register-and-start.ps1 -Restart`, which runs while
    // the old instance is still serving. Measured 2026-09-03 against a real
    // pocketbase.exe 0.39.5 serving a scratch pb_data on loopback: a
    // node:sqlite read-only handle opened and read _migrations while it
    // served. This holder is the same VFS and the same share flags.
    const dataDir = fixtureData(["001_a.js"])
    const holder = new DatabaseSync(join(dataDir, "data.db"))
    try {
      holder.exec("PRAGMA journal_mode=WAL")
      holder.exec("INSERT INTO _migrations (file, applied) VALUES ('002_b.js', 2)")
      const r = readAppliedFiles(dataDir)
      assert.equal(r.ok, true)
      assert.equal(r.applied.has("002_b.js"), true)
    } finally {
      holder.close()
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("refuses when data.db does not exist (error)", () => {
    const dataDir = mkdtempSync(join(tmpdir(), "tp-guard-empty-"))
    try {
      const r = readAppliedFiles(dataDir)
      assert.equal(r.ok, false)
      assert.match(r.reason, /data\.db/)
    } finally {
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("refuses when the database carries no _migrations table (error)", () => {
    const dataDir = fixtureData([], { table: false })
    try {
      const r = readAppliedFiles(dataDir)
      assert.equal(r.ok, false)
      assert.match(r.reason, /_migrations/)
    } finally {
      rmSync(dataDir, { recursive: true, force: true })
    }
  })
})

describe("serve-guard: what the operator is told", () => {
  it("the refusal names every pending file and the command that applies them (expected)", () => {
    const text = formatDecision(
      { ok: false, pending: ["017_face_enrollment.js"], total: 17, reason: "" },
      { dataDir: "Z:\\pb\\pb_data" }
    )
    assert.match(text, /REFUSE/)
    assert.match(text, /017_face_enrollment\.js/)
    assert.match(text, /migrate-up\.mjs/)
    assert.match(text, /Z:\\pb\\pb_data/)
  })

  it("the pass line says how many were applied (expected)", () => {
    const text = formatDecision(
      { ok: true, pending: [], total: 21, reason: "" },
      { dataDir: "Z:\\pb\\pb_data" }
    )
    assert.match(text, /^OK/)
    assert.match(text, /21/)
  })

  it("an unreadable applied set refuses with its reason (error)", () => {
    const text = formatDecision(
      { ok: false, pending: [], total: 0, reason: "no data.db at Z:\\pb\\pb_data" },
      { dataDir: "Z:\\pb\\pb_data" }
    )
    assert.match(text, /REFUSE/)
    assert.match(text, /no data\.db/)
  })
})

describe("serve-guard: the CLI", () => {
  it("requires --data (error)", () => {
    assert.throws(() => mainArgs([]), /--data/)
  })

  it("defaults the migrations directory to this repo's (edge)", () => {
    const parsed = mainArgs(["--data", "D:\\x\\pb_data"])
    assert.equal(parsed.dataDir, "D:\\x\\pb_data")
    assert.equal(parsed.migrationsDir, join(root, "host", "pb_migrations"))
  })

  it("takes an explicit --migrations (edge)", () => {
    const parsed = mainArgs(["--data", "d", "--migrations", "m"])
    assert.equal(parsed.migrationsDir, "m")
  })

  it("exits 0 and prints OK when nothing is pending (expected)", () => {
    const migDir = fixtureMigrations(["001_a.js"])
    const dataDir = fixtureData(["001_a.js"])
    try {
      const r = mainResult({ dataDir, migrationsDir: migDir })
      assert.equal(r.code, 0)
      assert.match(r.text, /^OK/)
    } finally {
      rmSync(migDir, { recursive: true, force: true })
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("exits non-zero and prints REFUSE when a migration is pending (expected)", () => {
    const migDir = fixtureMigrations(["001_a.js", "002_b.js"])
    const dataDir = fixtureData(["001_a.js"])
    try {
      const r = mainResult({ dataDir, migrationsDir: migDir })
      assert.notEqual(r.code, 0)
      assert.match(r.text, /002_b\.js/)
    } finally {
      rmSync(migDir, { recursive: true, force: true })
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("refuses rather than throwing when the migrations dir is missing (error)", () => {
    // The caller is a scheduled task with no console. A throw here reaches the
    // operator as a stack trace and an exit code nobody classified.
    const dataDir = fixtureData(["001_a.js"])
    try {
      const r = mainResult({
        dataDir,
        migrationsDir: join(tmpdir(), "tp-guard-absent-" + Date.now()),
      })
      assert.notEqual(r.code, 0)
      assert.match(r.text, /REFUSE/)
      assert.match(r.text, /migrations dir missing/)
    } finally {
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("run as a process, exits 1 with the pending list on stdout (expected)", () => {
    const migDir = fixtureMigrations(["001_a.js", "002_b.js"])
    const dataDir = fixtureData(["001_a.js"])
    try {
      const r = spawnSync(process.execPath, [guardMjs, "--data", dataDir, "--migrations", migDir], {
        encoding: "utf8",
      })
      assert.equal(r.status, 1, r.stdout + r.stderr)
      assert.match(r.stdout, /REFUSE/)
      assert.match(r.stdout, /002_b\.js/)
    } finally {
      rmSync(migDir, { recursive: true, force: true })
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("run as a process against the real migrations of a migrated data dir, exits 0 (expected)", () => {
    // The whole seam, end to end: pocketbase applies host/pb_migrations with
    // libs-only hooks, then the guard reads what it wrote and says serve.
    const dataDir = mkdtempSync(join(tmpdir(), "tp-guard-real-"))
    try {
      const mig = spawnSync(
        process.execPath,
        [join(root, "host/tools/migrate-up.mjs"), "--data", dataDir],
        { encoding: "utf8" }
      )
      assert.equal(mig.status, 0, mig.stdout + mig.stderr)
      const r = spawnSync(process.execPath, [guardMjs, "--data", dataDir], { encoding: "utf8" })
      assert.equal(r.status, 0, r.stdout + r.stderr)
      assert.match(r.stdout, /^OK/)
      // And one unapplied file is all it takes to refuse the same dir.
      const migDir = mkdtempSync(join(tmpdir(), "tp-guard-plus-"))
      try {
        for (const name of migrationFilesOn(join(root, "host/pb_migrations"))) {
          writeFileSync(join(migDir, name), "// copy\n")
        }
        writeFileSync(join(migDir, "999_not_applied.js"), "// pending\n")
        const r2 = spawnSync(
          process.execPath,
          [guardMjs, "--data", dataDir, "--migrations", migDir],
          { encoding: "utf8" }
        )
        assert.equal(r2.status, 1, r2.stdout + r2.stderr)
        assert.match(r2.stdout, /999_not_applied\.js/)
      } finally {
        rmSync(migDir, { recursive: true, force: true })
      }
    } finally {
      rmSync(dataDir, { recursive: true, force: true })
    }
  })
})

describe("serve-guard: the PowerShell half both ops scripts dot-source", () => {
  function runPs(script) {
    return spawnSync(
      "powershell.exe",
      ["-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", script],
      { encoding: "utf8", timeout: 120000 }
    )
  }

  function testPendingScript(dataDir, migDir) {
    return (
      ". '" + guardPs1.replace(/'/g, "''") + "'; " +
      "$r = Test-PendingMigrations -DataDir '" + dataDir + "' -MigrationsDir '" + migDir + "'; " +
      "Write-Host $r.Text; if ($r.Ok) { exit 0 } else { exit 3 }"
    )
  }

  it("Test-PendingMigrations returns Ok when nothing is pending (expected)", () => {
    const migDir = fixtureMigrations(["001_a.js"])
    const dataDir = fixtureData(["001_a.js"])
    try {
      const r = runPs(testPendingScript(dataDir, migDir))
      assert.equal(r.status, 0, r.stdout + r.stderr)
      assert.match(r.stdout, /OK/)
    } finally {
      rmSync(migDir, { recursive: true, force: true })
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("Test-PendingMigrations withholds Ok and carries the reason (expected)", () => {
    const migDir = fixtureMigrations(["001_a.js", "002_b.js"])
    const dataDir = fixtureData(["001_a.js"])
    try {
      const r = runPs(testPendingScript(dataDir, migDir))
      assert.equal(r.status, 3, r.stdout + r.stderr)
      assert.match(r.stdout, /002_b\.js/)
    } finally {
      rmSync(migDir, { recursive: true, force: true })
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("Assert-NoPendingMigrations throws on a pending migration (error)", () => {
    const migDir = fixtureMigrations(["001_a.js", "002_b.js"])
    const dataDir = fixtureData(["001_a.js"])
    try {
      const r = runPs(
        ". '" + guardPs1.replace(/'/g, "''") + "'; " +
          "try { Assert-NoPendingMigrations -DataDir '" + dataDir + "' -MigrationsDir '" + migDir +
          "'; exit 0 } catch { Write-Host $_.Exception.Message; exit 4 }"
      )
      assert.equal(r.status, 4, r.stdout + r.stderr)
      assert.match(r.stdout, /002_b\.js/)
    } finally {
      rmSync(migDir, { recursive: true, force: true })
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("withholds Ok when the guard script itself is missing (error)", () => {
    // Fail closed on the guard's own absence. A half-copied deploy that lost
    // serve-guard.mjs must not read as "nothing pending".
    const migDir = fixtureMigrations(["001_a.js"])
    const dataDir = fixtureData(["001_a.js"])
    try {
      const r = runPs(
        ". '" + guardPs1.replace(/'/g, "''") + "'; " +
          "$r = Test-PendingMigrations -DataDir '" + dataDir + "' -MigrationsDir '" + migDir +
          "' -GuardScript 'D:\\no\\such\\serve-guard.mjs'; " +
          "Write-Host $r.Text; if ($r.Ok) { exit 0 } else { exit 3 }"
      )
      assert.equal(r.status, 3, r.stdout + r.stderr)
      assert.match(r.stdout, /serve-guard\.mjs/)
    } finally {
      rmSync(migDir, { recursive: true, force: true })
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  /**
   * Both production start paths set `$ErrorActionPreference = "Stop"` at the
   * top of the file, above the dot-source, so the guard NEVER runs under the
   * default Continue this suite used to test it with.
   *
   * Windows PowerShell 5.1 turns each stderr line of a native command into an
   * ErrorRecord when the call carries `2>&1`, and under Stop that ErrorRecord
   * is a TERMINATING error. `node:sqlite` prints "ExperimentalWarning: SQLite
   * is an experimental feature" to stderr on every single run, so the guard
   * threw NativeCommandError, its own catch classified that as "could not run
   * node", and it refused every start - including the ones it exists to
   * permit. A guard whose answer depends on the caller's preference variable
   * is not a guard.
   */
  it("returns Ok under the Stop preference both start paths set (error)", () => {
    const migDir = fixtureMigrations(["001_a.js"])
    const dataDir = fixtureData(["001_a.js"])
    try {
      const r = runPs("$ErrorActionPreference = 'Stop'; " + testPendingScript(dataDir, migDir))
      assert.equal(r.status, 0, r.stdout + r.stderr)
      assert.match(r.stdout, /OK/)
    } finally {
      rmSync(migDir, { recursive: true, force: true })
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  /**
   * And the line the operator reads is the guard's line, not node's stderr
   * merged into it. pb-launcher.log is the only record a scheduled task
   * leaves; an ExperimentalWarning pasted ahead of the verdict is what makes
   * that log unreadable at the moment it matters.
   */
  it("the reported text is the guard's own line, with no stderr merged in (edge)", () => {
    const migDir = fixtureMigrations(["001_a.js"])
    const dataDir = fixtureData(["001_a.js"])
    try {
      const r = runPs("$ErrorActionPreference = 'Stop'; " + testPendingScript(dataDir, migDir))
      assert.equal(r.status, 0, r.stdout + r.stderr)
      assert.ok(
        r.stdout.trim().startsWith("OK serve-guard:"),
        "text carries something ahead of the verdict: " + JSON.stringify(r.stdout)
      )
      assert.doesNotMatch(r.stdout, /ExperimentalWarning/)
    } finally {
      rmSync(migDir, { recursive: true, force: true })
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  /**
   * A refusal still has to carry node's stderr when node itself broke, or the
   * operator gets an exit code and nothing to act on.
   */
  it("an unclassified node failure still reports what node printed (error)", () => {
    const migDir = fixtureMigrations(["001_a.js"])
    const dataDir = fixtureData(["001_a.js"])
    const broken = join(mkdtempSync(join(tmpdir(), "tp-guard-broken-")), "serve-guard.mjs")
    writeFileSync(broken, "throw new Error('deliberate boom')\n")
    try {
      const r = runPs(
        "$ErrorActionPreference = 'Stop'; . '" + guardPs1.replace(/'/g, "''") + "'; " +
          "$r = Test-PendingMigrations -DataDir '" + dataDir + "' -MigrationsDir '" + migDir +
          "' -GuardScript '" + broken.replace(/'/g, "''") + "'; " +
          "Write-Host $r.Text; if ($r.Ok) { exit 0 } else { exit 3 }"
      )
      assert.equal(r.status, 3, r.stdout + r.stderr)
      assert.match(r.stdout, /deliberate boom/)
    } finally {
      rmSync(migDir, { recursive: true, force: true })
      rmSync(dataDir, { recursive: true, force: true })
    }
  })
})

describe("serve-guard: both production start paths run it before they touch the listener", () => {
  it("start-pocketbase.ps1 checks before every serve, and skips the serve when it refuses (expected)", () => {
    const src = read("host/tools/start-pocketbase.ps1")
    assert.match(src, /pb-serve-guard\.ps1/, "start-pocketbase.ps1 no longer dot-sources the guard")
    const guardAt = src.indexOf("Test-PendingMigrations")
    const serveAt = src.indexOf("--hooksDir")
    assert.ok(guardAt > 0, "start-pocketbase.ps1 no longer calls Test-PendingMigrations")
    assert.ok(
      guardAt < serveAt,
      "start-pocketbase.ps1 calls the guard AFTER building the serve arguments"
    )
    // The refusal must not fall through into the serve. The loop continues, so
    // a later migrate-up brings the instance up with no second operator step.
    assert.match(src, /continue/, "start-pocketbase.ps1 no longer skips the serve on a refusal")
  })

  it("register-and-start.ps1 checks before it stops the running listener (expected)", () => {
    const src = read("host/tools/register-and-start.ps1")
    assert.match(src, /pb-serve-guard\.ps1/, "register-and-start.ps1 no longer dot-sources the guard")
    const guardAt = src.indexOf("Assert-NoPendingMigrations")
    assert.ok(guardAt > 0, "register-and-start.ps1 no longer asserts the schema")
    for (const marker of ["Stop-ScheduledTask", "Get-NetTCPConnection -LocalPort $port -State Listen"]) {
      const at = src.indexOf(marker)
      assert.ok(at > 0, "register-and-start.ps1 no longer holds " + marker)
      assert.ok(
        guardAt < at,
        "register-and-start.ps1 kills the listener (" + marker + ") before it checks the schema"
      )
    }
  })

  it("the guard is not wired into the local spin-up (edge)", () => {
    // tools/verify.ps1 and host/tools/run-local.ps1 start a HERMETIC instance on a
    // fresh data dir where every migration is pending by construction, and
    // letting serve apply them there is the point. C16 is about the production
    // instance, whose restart must never be the migration event.
    assert.doesNotMatch(read("host/tools/pb-local.ps1"), /Test-PendingMigrations/)
  })

  it("both start paths run the guard under Stop, which is why the Stop case is tested (edge)", () => {
    // The premise of "returns Ok under the Stop preference both start paths
    // set" above. If either script ever stops setting Stop, that test still
    // passes while testing a preference nothing uses - so pin the premise here
    // instead of leaving it in a comment.
    for (const rel of ["host/tools/start-pocketbase.ps1", "host/tools/register-and-start.ps1"]) {
      const src = read(rel)
      const eapAt = src.indexOf('$ErrorActionPreference = "Stop"')
      assert.ok(eapAt > 0, rel + " no longer sets $ErrorActionPreference = \"Stop\"")
      assert.ok(
        eapAt < src.indexOf("pb-serve-guard.ps1"),
        rel + " dot-sources the guard before it sets its error preference"
      )
    }
  })

  it("start-pocketbase.ps1 logs and retries a missing guard file rather than dying (error)", () => {
    // A deploy that copied the two start scripts and forgot pb-serve-guard.ps1
    // used to throw on the dot-source at the top of the file - above Write-Log,
    // so the scheduled task exited with pb-launcher.log holding nothing at all,
    // and nothing retried. That is down, silently, on the exact deploy step
    // this change introduces. A pending migration retries; so must this.
    const src = read("host/tools/start-pocketbase.ps1")
    const logAt = src.indexOf("function Write-Log")
    const dotAt = src.indexOf(". $serveGuard")
    assert.ok(logAt > 0, "start-pocketbase.ps1 no longer defines Write-Log")
    assert.ok(dotAt > 0, "start-pocketbase.ps1 no longer dot-sources $serveGuard")
    assert.ok(
      logAt < dotAt,
      "start-pocketbase.ps1 dot-sources the guard before Write-Log exists, so a " +
        "half-copied deploy leaves pb-launcher.log empty"
    )
    const block = src.slice(logAt, dotAt)
    assert.match(block, /Test-Path \$serveGuard/, "the missing guard is not detected before the dot-source")
    assert.match(block, /Write-Log/, "a missing guard writes no line to pb-launcher.log")
    assert.match(block, /Start-Sleep/, "a missing guard does not retry")
  })

  it("the deployed layout can find the guard beside the launcher (edge)", () => {
    // On SERVER-2019 the launcher, secrets.ps1 and this guard all sit in
    // Z:\Dad\Coding\TripPlanner\pb, not in a tools\ subdirectory.
    assert.ok(existsSync(guardPs1))
    assert.ok(existsSync(guardMjs))
    assert.match(read("host/tools/pb-serve-guard.ps1"), /PSScriptRoot/)
  })
})

import { cpSync } from "node:fs"

describe("serve-guard and migrate-up: the production pb layout", () => {
  it("run with explicit paths where no repo root exists (regression)", () => {
    const repo = repoRoot()
    const pb = mkdtempSync(join(tmpdir(), "tp-pb-layout-"))
    try {
      mkdirSync(join(pb, "lib"))
      for (const name of ["serve-guard.mjs", "migrate-up.mjs"]) {
        cpSync(join(repo, "host", "tools", name), join(pb, name))
      }
      cpSync(join(repo, "host", "tools", "lib", "repo-root.mjs"), join(pb, "lib", "repo-root.mjs"))
      const guard = spawnSync(
        process.execPath,
        [join(pb, "serve-guard.mjs"), "--data", join(pb, "pb_data"), "--migrations", join(pb, "pb_migrations")],
        { encoding: "utf8" }
      )
      assert.equal(guard.status, 1)
      assert.match(guard.stdout, /REFUSE serve-guard/)
      assert.doesNotMatch(guard.stderr, /repo root not found/)
      const migrate = spawnSync(
        process.execPath,
        [
          join(pb, "migrate-up.mjs"),
          "--data", join(pb, "pb_data"),
          "--pb-exe", join(pb, "pocketbase.exe"),
          "--migrations", join(pb, "pb_migrations"),
          "--hooks", join(pb, "pb_hooks"),
        ],
        { encoding: "utf8" }
      )
      assert.doesNotMatch(migrate.stderr, /repo root not found/)
    } finally {
      rmSync(pb, { recursive: true, force: true })
    }
  })
})