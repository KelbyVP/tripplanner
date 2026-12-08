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

describe("the deploy sequence agents actually follow", () => {
  it("CLAUDE.md's ordered sequence names the stop step (error)", () => {
    const md = readFileSync(join(root, "CLAUDE.md"), "utf8")
    const para = /\*\*Migrations apply before hooks ever boot\.\*\*[\s\S]*?\n\n/.exec(md)
    assert.ok(para, "CLAUDE.md no longer carries the migrate-first paragraph")
    const flat = para[0].replace(/[*`]/g, "").replace(/\s+/g, " ")
    assert.match(flat, /stop the service/i, "the ordered sequence does not tell the operator to stop the service first")
  })
})

describe("migrate-up sqlite suite (Node 22.5+)", { skip: !sqliteAvailable }, async () => {
  if (!sqliteAvailable) return
  const { mkdtempSync, writeFileSync, rmSync, existsSync, mkdirSync } = await import("node:fs")
  const { tmpdir } = await import("node:os")
  const { DatabaseSync } = await import("node:sqlite")
  const { buildLibsOnlyHooks, mainArgs, runMigrateUp, dataDirIsHeldOpen } = await import("../../tools/migrate-up.mjs")

  it("builds a libs-only hooks tree with zero *.pb.js entrypoints", () => {
    const out = buildLibsOnlyHooks(join(root, "host", "pb_hooks"))
    try {
      assert.ok(existsSync(join(out, "collection_rules.js")))
      assert.ok(!existsSync(join(out, "routes.pb.js")))
    } finally {
      rmSync(out, { recursive: true, force: true })
    }
  })

  it("mainArgs defaults to repo paths and requires --data", () => {
    const opts = mainArgs(["--data", "/tmp/pb_data"])
    assert.equal(opts.dataDir, "/tmp/pb_data")
    assert.throws(() => mainArgs([]), /--data/)
  })

  it("detects quiescent vs held dataDir cleanly", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-mig-"))
    try {
      mkdirSync(dir, { recursive: true })
      const db = new DatabaseSync(join(dir, "data.db"))
      db.exec("CREATE TABLE _migrations (file TEXT PRIMARY KEY);")
      db.close()
      assert.equal(dataDirIsHeldOpen(dir).held, false)
      const res = runMigrateUp({
        pbExe: process.execPath,
        dataDir: dir,
        migrationsDir: join(root, "host", "pb_migrations"),
        hooksDir: join(root, "host", "pb_hooks"),
        exec: () => ({ status: 0, stdout: "Applied migrations\n", stderr: "" }),
      })
      assert.equal(res.code, 0)
      writeFileSync(join(dir, "placeholder.txt"), "ok")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})
