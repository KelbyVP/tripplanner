import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { spawnSync } from "node:child_process"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
let sqliteAvailable = true
try {
  await import("node:sqlite")
} catch {
  sqliteAvailable = false
}

describe("serve-guard: both production start paths run it before touching the listener", () => {
  it("start-pocketbase.ps1 and register-and-start.ps1 invoke Assert-NoPendingMigrations / Test-PendingMigrations", () => {
    const startSrc = readFileSync(join(root, "host/tools/start-pocketbase.ps1"), "utf8")
    const regSrc = readFileSync(join(root, "host/tools/register-and-start.ps1"), "utf8")
    assert.match(startSrc, /Test-PendingMigrations/)
    assert.match(regSrc, /Assert-NoPendingMigrations/)
  })
})

describe("serve-guard sqlite suite (Node 22.5+)", { skip: !sqliteAvailable }, async () => {
  if (!sqliteAvailable) return
  const { mkdtempSync, mkdirSync, readdirSync, rmSync, statSync, writeFileSync } = await import("node:fs")
  const { tmpdir } = await import("node:os")
  const { DatabaseSync } = await import("node:sqlite")
  const {
    migrationFilesOn,
    decidePending,
    readAppliedFiles,
    formatDecision,
    mainArgs,
    mainResult,
  } = await import("../../tools/serve-guard.mjs")

  it("lists all 24+ migration files and detects pending vs applied migrations", () => {
    const fixture = mkdtempSync(join(tmpdir(), "tp-sg-list-"))
    const migDir = join(root, "host", "pb_migrations")
    const dir = mkdtempSync(join(tmpdir(), "tp-sg-"))
    try {
      writeFileSync(join(fixture, "002_b.js"), "// migration\n")
      writeFileSync(join(fixture, "001_a.js"), "// migration\n")
      writeFileSync(join(fixture, "notes.txt"), "not a migration\n")
      mkdirSync(join(fixture, "archive"))
      writeFileSync(join(fixture, "archive", "099_z.js"), "// buried\n")
      assert.deepEqual(migrationFilesOn(fixture), ["001_a.js", "002_b.js"])
      assert.throws(
        () => migrationFilesOn(join(tmpdir(), "tp-sg-absent-" + Date.now())),
        /migrations dir missing/
      )

      const files = migrationFilesOn(migDir)
      assert.ok(files.length >= 24)
      const onDisk = readdirSync(migDir)
        .filter((name) => name.endsWith(".js"))
        .filter((name) => statSync(join(migDir, name)).isFile())
        .sort()
      assert.deepEqual(files, onDisk)

      const none = decidePending({
        migrationsDir: migDir,
        dataDir: "unused",
        readApplied: () => ({ ok: true, applied: new Set(files) }),
      })
      assert.equal(none.ok, true)
      assert.deepEqual(none.pending, [])

      const one = decidePending({
        migrationsDir: migDir,
        dataDir: "unused",
        readApplied: () => ({ ok: true, applied: new Set(files.slice(0, -1)) }),
      })
      assert.equal(one.ok, false)
      assert.deepEqual(one.pending, [files[files.length - 1]])

      const db = new DatabaseSync(join(dir, "data.db"))
      db.exec("CREATE TABLE _migrations (file TEXT PRIMARY KEY);")
      const ins = db.prepare("INSERT INTO _migrations (file) VALUES (?)")
      for (const f of files) ins.run(f)
      db.close()
      const read = readAppliedFiles(dir)
      assert.equal(read.ok, true)
      for (const f of files) assert.equal(read.applied.has(f), true)
      const decision = decidePending({ dataDir: dir, migrationsDir: migDir })
      assert.equal(decision.ok, true)
      assert.deepEqual(decision.pending, [])
    } finally {
      rmSync(fixture, { recursive: true, force: true })
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("refuses a data dir with no database, a corrupt database, and a pending file (error)", () => {
    const migDir = join(root, "host", "pb_migrations")
    const empty = mkdtempSync(join(tmpdir(), "tp-sg-empty-"))
    const corrupt = mkdtempSync(join(tmpdir(), "tp-sg-bad-"))
    try {
      const missing = readAppliedFiles(empty)
      assert.equal(missing.ok, false)
      assert.match(missing.reason, /no data\.db/)
      const refused = decidePending({ dataDir: empty, migrationsDir: migDir })
      assert.equal(refused.ok, false)
      assert.equal(refused.pending.length, 0)
      assert.match(formatDecision(refused, { dataDir: empty }), /REFUSE serve-guard:/)

      writeFileSync(join(corrupt, "data.db"), "this is not a sqlite database")
      const bad = readAppliedFiles(corrupt)
      assert.equal(bad.ok, false)
      assert.match(bad.reason, /cannot read _migrations/)

      const pending = decidePending({
        migrationsDir: migDir,
        dataDir: "unused",
        readApplied: () => ({ ok: true, applied: new Set() }),
      })
      assert.equal(pending.ok, false)
      assert.match(formatDecision(pending, { dataDir: corrupt }), /migration\(s\) pending/)

      const files = migrationFilesOn(migDir)
      const ok = decidePending({
        migrationsDir: migDir,
        dataDir: "unused",
        readApplied: () => ({ ok: true, applied: new Set(files) }),
      })
      assert.match(formatDecision(ok, { dataDir: empty }), /safe to serve/)

      const args = mainArgs(["--data", empty])
      assert.equal(args.dataDir, empty)
      assert.equal(args.migrationsDir, migDir)
      assert.throws(() => mainArgs([]), /--data/)

      const blocked = mainResult({
        dataDir: empty,
        migrationsDir: join(empty, "no-migrations"),
      })
      assert.equal(blocked.code, 1)
      assert.match(blocked.text, /migrations dir missing/)

      const open = mainResult({
        dataDir: empty,
        migrationsDir: migDir,
        readApplied: () => ({ ok: true, applied: new Set(files) }),
      })
      assert.equal(open.code, 0)
      assert.match(open.text, /safe to serve/)
    } finally {
      rmSync(empty, { recursive: true, force: true })
      rmSync(corrupt, { recursive: true, force: true })
    }
  })

  it("the CLI refuses a data dir that has no database (error)", () => {
    const empty = mkdtempSync(join(tmpdir(), "tp-sg-cli-"))
    try {
      const child = spawnSync(
        process.execPath,
        [join(root, "host", "tools", "serve-guard.mjs"), "--data", empty],
        { encoding: "utf8" }
      )
      assert.equal(child.status, 1)
      assert.match(String(child.stdout || ""), /REFUSE serve-guard:/)
    } finally {
      rmSync(empty, { recursive: true, force: true })
    }
  })
})
