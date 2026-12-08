import { describe, it } from "node:test"
import assert from "node:assert/strict"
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
  const { mkdtempSync, rmSync } = await import("node:fs")
  const { tmpdir } = await import("node:os")
  const { DatabaseSync } = await import("node:sqlite")
  const { listMigrationFiles, pendingMigrations, checkServeSafe } = await import("../../tools/serve-guard.mjs")

  it("lists all 24+ migration files and detects pending vs applied migrations", () => {
    const migDir = join(root, "host", "pb_migrations")
    const files = listMigrationFiles(migDir)
    assert.ok(files.length >= 24)
    assert.deepEqual(pendingMigrations(files, new Set(files)), [])
    assert.deepEqual(pendingMigrations(files, new Set(files.slice(0, -1))), [files[files.length - 1]])

    const dir = mkdtempSync(join(tmpdir(), "tp-sg-"))
    try {
      const db = new DatabaseSync(join(dir, "data.db"))
      db.exec("CREATE TABLE _migrations (file TEXT PRIMARY KEY);")
      const ins = db.prepare("INSERT INTO _migrations (file) VALUES (?)")
      for (const f of files) ins.run(f)
      db.close()
      const ok = checkServeSafe({ dataDir: dir, migrationsDir: migDir })
      assert.equal(ok.safe, true)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})
