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
  const { mkdtempSync, writeFileSync, rmSync, existsSync, mkdirSync, readdirSync } = await import("node:fs")
  const { tmpdir } = await import("node:os")
  const { DatabaseSync } = await import("node:sqlite")
  const { libsOnlyFiles, buildLibsOnlyDir, mainArgs, runMigrateUp, dataDirIsHeldOpen } = await import("../../tools/migrate-up.mjs")

  function pbScriptsUnder(dir, prefix = "") {
    const out = []
    for (const entry of readdirSync(dir, { withFileTypes: true })) {
      const rel = prefix ? prefix + "/" + entry.name : entry.name
      if (entry.isDirectory()) out.push(...pbScriptsUnder(join(dir, entry.name), rel))
      else if (entry.name.endsWith(".pb.js")) out.push(rel)
    }
    return out
  }

  it("builds a libs-only hooks tree with zero *.pb.js entrypoints", () => {
    const src = mkdtempSync(join(tmpdir(), "tp-hooks-"))
    const dest = mkdtempSync(join(tmpdir(), "tp-libs-"))
    const realDest = mkdtempSync(join(tmpdir(), "tp-libs-real-"))
    const onlyPb = mkdtempSync(join(tmpdir(), "tp-only-pb-"))
    const emptyDest = mkdtempSync(join(tmpdir(), "tp-libs-empty-"))
    try {
      mkdirSync(join(src, "pipeline"))
      writeFileSync(join(src, "a_lib.js"), "module.exports = {}\n")
      writeFileSync(join(src, "c.pb.js"), "// wired\n")
      writeFileSync(join(src, "note.txt"), "not a script\n")
      writeFileSync(join(src, "pipeline", "b.js"), "module.exports = {}\n")
      writeFileSync(join(src, "pipeline", "d.pb.js"), "// nested wired\n")
      assert.deepEqual(libsOnlyFiles(src), ["a_lib.js", "note.txt", "pipeline/b.js"])
      const built = buildLibsOnlyDir(src, dest)
      assert.equal(built.copied, 3)
      assert.equal(built.excluded, 2)
      assert.equal(existsSync(join(dest, "a_lib.js")), true)
      assert.equal(existsSync(join(dest, "pipeline", "b.js")), true)
      assert.equal(existsSync(join(dest, "note.txt")), true)
      assert.deepEqual(pbScriptsUnder(dest), [])

      writeFileSync(join(onlyPb, "only.pb.js"), "// wired\n")
      assert.throws(() => buildLibsOnlyDir(onlyPb, emptyDest), /no lib files/)

      const hooks = join(root, "host", "pb_hooks")
      const listed = libsOnlyFiles(hooks)
      assert.equal(listed.some((rel) => rel.endsWith(".pb.js")), false)
      assert.ok(listed.includes("collection_rules.js"))
      assert.equal(listed.includes("routes.pb.js"), false)
      const real = buildLibsOnlyDir(hooks, realDest)
      assert.ok(real.copied > 10)
      assert.ok(real.excluded >= 5)
      assert.equal(real.copied, listed.length)
      assert.equal(existsSync(join(realDest, "collection_rules.js")), true)
      assert.equal(existsSync(join(realDest, "routes.pb.js")), false)
      assert.deepEqual(pbScriptsUnder(realDest), [])
    } finally {
      rmSync(src, { recursive: true, force: true })
      rmSync(dest, { recursive: true, force: true })
      rmSync(realDest, { recursive: true, force: true })
      rmSync(onlyPb, { recursive: true, force: true })
      rmSync(emptyDest, { recursive: true, force: true })
    }
  })

  it("mainArgs defaults to repo paths and requires --data", () => {
    const opts = mainArgs(["--data", "/tmp/pb_data"])
    assert.equal(opts.dataDir, "/tmp/pb_data")
    assert.throws(() => mainArgs([]), /--data/)
  })

  it("detects quiescent vs held dataDir cleanly", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-mig-"))
    const db = new DatabaseSync(join(dir, "data.db"))
    let closed = false
    try {
      db.exec("PRAGMA journal_mode=WAL")
      db.exec("CREATE TABLE probe (a INTEGER)")
      db.exec("INSERT INTO probe (a) VALUES (1)")
      assert.equal(existsSync(join(dir, "data.db-shm")), true)
      // The held-dir probe is a rename, and only Windows refuses to rename an open
      // SQLite file (migrate-up.mjs documents it as the Windows liveness probe).
      if (process.platform === "win32") {
        assert.equal(dataDirIsHeldOpen(dir), true)
        let spawned = 0
        assert.throws(
          () => runMigrateUp({
            pbExe: process.execPath,
            dataDir: dir,
            migrationsDir: join(root, "host", "pb_migrations"),
            hooksDir: join(root, "host", "pb_hooks"),
            exec: () => {
              spawned += 1
              return { status: 0, stdout: "", stderr: "" }
            },
          }),
          /server is running on this data dir/
        )
        assert.equal(spawned, 0)
      }

      db.close()
      closed = true
      assert.equal(dataDirIsHeldOpen(dir), false)

      writeFileSync(join(dir, "data.db-shm"), "")
      assert.equal(dataDirIsHeldOpen(dir), false)
      assert.equal(existsSync(join(dir, "data.db-shm")), true)

      const res = runMigrateUp({
        pbExe: process.execPath,
        dataDir: dir,
        migrationsDir: join(root, "host", "pb_migrations"),
        hooksDir: join(root, "host", "pb_hooks"),
        exec: () => ({ status: 0, stdout: "Applied migrations\n", stderr: "" }),
      })
      assert.equal(res.code, 0)

      const missing = join(dir, "no-such-path")
      const realMigrations = join(root, "host", "pb_migrations")
      const realHooks = join(root, "host", "pb_hooks")
      assert.throws(
        () => runMigrateUp({
          pbExe: missing,
          dataDir: dir,
          migrationsDir: realMigrations,
          hooksDir: realHooks,
          exec: () => ({ status: 0, stdout: "", stderr: "" }),
        }),
        /pocketbase exe missing/
      )
      assert.throws(
        () => runMigrateUp({
          pbExe: process.execPath,
          dataDir: dir,
          migrationsDir: missing,
          hooksDir: realHooks,
          exec: () => ({ status: 0, stdout: "", stderr: "" }),
        }),
        /migrations dir missing/
      )
      assert.throws(
        () => runMigrateUp({
          pbExe: process.execPath,
          dataDir: dir,
          migrationsDir: realMigrations,
          hooksDir: missing,
          exec: () => ({ status: 0, stdout: "", stderr: "" }),
        }),
        /hooks dir missing/
      )

      const quiet = mkdtempSync(join(tmpdir(), "tp-mig-quiet-"))
      try {
        const spawned = runMigrateUp({
          pbExe: process.execPath,
          dataDir: quiet,
          migrationsDir: realMigrations,
          hooksDir: realHooks,
        })
        assert.notEqual(spawned.code, 0)

        const blank = runMigrateUp({
          pbExe: process.execPath,
          dataDir: quiet,
          migrationsDir: realMigrations,
          hooksDir: realHooks,
          exec: () => ({ status: null, stdout: undefined, stderr: undefined }),
        })
        assert.equal(blank.code, 1)
        assert.equal(blank.stdout, "")
        assert.equal(blank.stderr, "")

        const lied = runMigrateUp({
          pbExe: process.execPath,
          dataDir: quiet,
          migrationsDir: realMigrations,
          hooksDir: realHooks,
          exec: () => ({
            status: 0,
            stdout: "Error: failed to apply migration 001: Invalid module\n",
            stderr: "",
          }),
        })
        assert.equal(lied.code, 1)
        assert.match(lied.stdout, /failed to apply migration/)
      } finally {
        rmSync(quiet, { recursive: true, force: true })
      }
    } finally {
      if (!closed) db.close()
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("the CLI refuses to run without --data (error)", () => {
    const child = spawnSync(
      process.execPath,
      [join(root, "host", "tools", "migrate-up.mjs")],
      { encoding: "utf8" }
    )
    assert.notEqual(child.status, 0)
    assert.match(String(child.stderr || ""), /--data/)
  })
})
