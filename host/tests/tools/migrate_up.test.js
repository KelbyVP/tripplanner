/**
 * host/tools/migrate-up.mjs: apply migrations BEFORE the wired hooks ever load.
 *
 * The 2026-08-25 deploy proved the old runbook order (hooks first, then
 * migrations, then restart) cannot work: pipeline/contract.js asserts every
 * descriptor against the live schema at boot and fails closed, so a hook set
 * that promises the `walks` collection refuses to start until migration 015
 * has run - and the migration only runs on a start. The instance was down
 * about two and a half minutes on that circle.
 *
 * The recovery that worked, and which this tool encodes: run
 * `pocketbase migrate up` with a hooksDir that is a copy of pb_hooks with
 * every *.pb.js removed. Migrations legitimately require collection_rules.js
 * and friends from hooksDir (an empty hooksDir dies with "Invalid module"),
 * but no *.pb.js means nothing registers and no boot contract runs. The tool
 * builds that libs-only directory ITSELF - an operator asked to build it by
 * hand is the next outage.
 *
 * Seam covered here: tool -> libs-only build (expected/edge), tool ->
 * pocketbase.exe (expected, and both error shapes: a failing exec, and the
 * empty-hooksDir failure that explains why the libs must travel).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import {
  existsSync,
  mkdirSync,
  mkdtempSync,
  readFileSync,
  readdirSync,
  rmSync,
  writeFileSync,
} from "node:fs"
import { tmpdir } from "node:os"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { DatabaseSync } from "node:sqlite"
import { repoRoot } from "../support/repo-root.js"
import {
  libsOnlyFiles,
  buildLibsOnlyDir,
  migrateArgs,
  mainArgs,
  runMigrateUp,
  dataDirIsHeldOpen,
} from "../../tools/migrate-up.mjs"

const root = repoRoot()
const pbExe = join(root, "host/pocketbase.exe")
const migDir = join(root, "host/pb_migrations")
const hooksDir = join(root, "host/pb_hooks")

function fixtureHooks() {
  const dir = mkdtempSync(join(tmpdir(), "tp-hooks-"))
  writeFileSync(join(dir, "a_lib.js"), "module.exports = {}\n")
  writeFileSync(join(dir, "c.pb.js"), "cronAdd('x','* * * * *',()=>{})\n")
  mkdirSync(join(dir, "pipeline"))
  writeFileSync(join(dir, "pipeline", "b.js"), "module.exports = {}\n")
  writeFileSync(join(dir, "pipeline", "d.pb.js"), "// nested wired half\n")
  writeFileSync(join(dir, "note.txt"), "not a script\n")
  return dir
}

describe("libs-only build", () => {
  it("keeps every lib at any depth and drops every *.pb.js (expected)", () => {
    const dir = fixtureHooks()
    try {
      assert.deepEqual(libsOnlyFiles(dir), ["a_lib.js", "note.txt", "pipeline/b.js"])
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("copies the kept tree and the result holds no .pb.js (edge)", () => {
    const src = fixtureHooks()
    const dest = mkdtempSync(join(tmpdir(), "tp-libs-"))
    try {
      const { copied, excluded } = buildLibsOnlyDir(src, dest)
      assert.equal(copied, 3)
      assert.equal(excluded, 2)
      assert.equal(existsSync(join(dest, "a_lib.js")), true)
      assert.equal(existsSync(join(dest, "pipeline", "b.js")), true)
      assert.equal(existsSync(join(dest, "c.pb.js")), false)
      assert.equal(existsSync(join(dest, "pipeline", "d.pb.js")), false)
    } finally {
      rmSync(src, { recursive: true, force: true })
      rmSync(dest, { recursive: true, force: true })
    }
  })

  it("a hooks dir with no libs at all refuses to build (error)", () => {
    const src = mkdtempSync(join(tmpdir(), "tp-empty-"))
    writeFileSync(join(src, "only.pb.js"), "// wired\n")
    const dest = mkdtempSync(join(tmpdir(), "tp-libs-"))
    try {
      assert.throws(() => buildLibsOnlyDir(src, dest), /no lib files/)
    } finally {
      rmSync(src, { recursive: true, force: true })
      rmSync(dest, { recursive: true, force: true })
    }
  })
})

describe("mainArgs", () => {
  it("defaults to the repo pb tree and requires only --data (expected)", () => {
    const opts = mainArgs(["--data", "Z:\\pb_data"])
    assert.equal(opts.dataDir, "Z:\\pb_data")
    assert.equal(opts.pbExe, join(root, "host", "pocketbase.exe"))
    assert.equal(opts.migrationsDir, join(root, "host", "pb_migrations"))
    assert.equal(opts.hooksDir, join(root, "host", "pb_hooks"))
    const explicit = mainArgs([
      "--data", "d", "--pb-exe", "e", "--migrations", "m", "--hooks", "h",
    ])
    assert.deepEqual(explicit, { pbExe: "e", dataDir: "d", migrationsDir: "m", hooksDir: "h" })
  })

  it("no --data is a usage error, not a default (error)", () => {
    assert.throws(() => mainArgs([]), /usage: node host\/tools\/migrate-up\.mjs/)
  })
})

describe("runMigrateUp", () => {
  it("passes the libs-only dir, never the real hooksDir, and cleans up (expected)", () => {
    const seen = []
    const result = runMigrateUp({
      pbExe,
      dataDir: join(tmpdir(), "tp-data-fake"),
      migrationsDir: migDir,
      hooksDir,
      exec: (file, args) => {
        seen.push({ file, args })
        return { status: 0, stdout: "Applied 015_walks.js\n", stderr: "" }
      },
    })
    assert.equal(result.code, 0)
    assert.equal(seen.length, 1)
    assert.equal(seen[0].file, pbExe)
    assert.equal(seen[0].args[0], "migrate")
    assert.equal(seen[0].args[1], "up")
    const hooksArg = seen[0].args[seen[0].args.indexOf("--hooksDir") + 1]
    assert.notEqual(hooksArg, hooksDir, "must migrate with the libs-only copy")
    assert.equal(existsSync(hooksArg), false, "scratch libs dir must be removed")
    assert.ok(result.copied > 10, "the real pb_hooks libs travelled")
    assert.ok(result.excluded >= 5, "the real pb_hooks .pb.js files were dropped")
  })

  it("a failing pocketbase run propagates its code and output (error)", () => {
    const result = runMigrateUp({
      pbExe,
      dataDir: join(tmpdir(), "tp-data-fake"),
      migrationsDir: migDir,
      hooksDir,
      exec: () => ({ status: 1, stdout: "", stderr: "failed to apply migration" }),
    })
    assert.equal(result.code, 1)
    assert.match(result.stderr, /failed to apply/)
  })

  it("exit 0 with an Error in the output is still a failure (error)", () => {
    // Measured 2026-08-25: pocketbase migrate prints
    // "Error: failed to apply migration 001_access_spine.js: Invalid module"
    // and exits 0. The status is not the verdict; the output is.
    const result = runMigrateUp({
      pbExe,
      dataDir: join(tmpdir(), "tp-data-fake"),
      migrationsDir: migDir,
      hooksDir,
      exec: () => ({
        status: 0,
        stdout: "Error: failed to apply migration 001_access_spine.js: Invalid module\n",
        stderr: "",
      }),
    })
    assert.equal(result.code, 1)
  })

  it("a missing pocketbase exe or hooks dir throws before any run (error)", () => {
    assert.throws(
      () => runMigrateUp({ pbExe: join(tmpdir(), "no.exe"), dataDir: "d", migrationsDir: migDir, hooksDir }),
      /pocketbase exe missing/
    )
    assert.throws(
      () => runMigrateUp({ pbExe, dataDir: "d", migrationsDir: migDir, hooksDir: join(tmpdir(), "no-hooks") }),
      /hooks dir missing/
    )
    assert.throws(
      () => runMigrateUp({ pbExe, dataDir: "d", migrationsDir: join(tmpdir(), "no-mig"), hooksDir }),
      /migrations dir missing/
    )
  })

  it("applies the real migrations to a fresh dir with the real exe (expected)", () => {
    const dataDir = mkdtempSync(join(tmpdir(), "tp-mig-data-"))
    try {
      const result = runMigrateUp({
        pbExe,
        dataDir,
        migrationsDir: migDir,
        hooksDir,
      })
      const text = result.stdout + result.stderr
      assert.equal(result.code, 0, "migrate up failed: " + text)
      assert.match(text, /Applied 015_walks\.js/, "015 must apply on a fresh dir")
      assert.match(text, /Applied 001_access_spine\.js/)
    } finally {
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("an EMPTY hooksDir really does fail - the libs are load-bearing (error)", async () => {
    // This is why the tool copies the libs rather than migrating with no
    // hooksDir: migrations require collection_rules.js and friends.
    const dataDir = mkdtempSync(join(tmpdir(), "tp-mig-data-"))
    const emptyHooks = mkdtempSync(join(tmpdir(), "tp-mig-empty-"))
    try {
      const { spawnSync } = await import("node:child_process")
      const run = spawnSync(
        pbExe,
        migrateArgs({ dataDir, migrationsDir: migDir, libsDir: emptyHooks }),
        { encoding: "utf8" }
      )
      // pocketbase 0.39 EXITS 0 on this failure - the error is only in the
      // output. That measured lie is why runMigrateUp classifies on output.
      assert.equal(run.status, 0)
      assert.match(run.stdout + run.stderr, /Invalid module|failed to apply/)
    } finally {
      rmSync(dataDir, { recursive: true, force: true })
      rmSync(emptyHooks, { recursive: true, force: true })
    }
  })
})

/**
 * THE ACCIDENTAL-LIVE-TARGET HOLE.
 *
 * This tool takes no port and refuses no host, so "does it refuse to run
 * against 8090/8091 by accident" has to be answered somewhere else: the thing
 * it can be pointed at wrongly is a DATA DIR, and the wrong one is the one a
 * running server holds open. SQLite in WAL mode admits a second writer, so
 * `pocketbase migrate up --dir <live pb_data>` applies DDL underneath the
 * serving instance. That instance's in-memory collections cache is then stale
 * until it restarts - a write arriving in that window validates against the
 * old schema - and lock contention from live traffic can fail the migrate
 * part-way through.
 *
 * The tool's own charter is "an operator asked to do it by hand is the next
 * outage", and the ordered sequence in CLAUDE.md reads copy, migrate, restart,
 * with no stop step, which is exactly the sequence that lands here.
 *
 * WHAT WAS MEASURED (2026-08-25, real pocketbase.exe 0.39.5 serving a scratch
 * pb_data on loopback): renaming data.db, data.db-shm or data.db-wal all fail
 * with IOException while the server runs, and all three succeed a second after
 * it stops. Windows SQLite opens the database without FILE_SHARE_DELETE, so a
 * rename is a true liveness probe. Existence alone is NOT: a killed process
 * leaves -shm and -wal behind, and both renamed fine once it was gone.
 *
 * The probe target is data.db-shm rather than data.db, deliberately. It is the
 * file whose loss costs nothing - SQLite rebuilds it from the -wal - so a
 * probe interrupted between the two renames cannot leave the database
 * unopenable, which renaming data.db itself could.
 */
describe("migrating a data dir a live server holds open", () => {
  /** A live SQLite WAL connection: the same VFS, the same share flags. */
  function holdOpen(dataDir) {
    const db = new DatabaseSync(join(dataDir, "data.db"))
    db.exec("PRAGMA journal_mode=WAL")
    db.exec("CREATE TABLE IF NOT EXISTS probe (a INTEGER)")
    db.exec("INSERT INTO probe (a) VALUES (1)")
    return db
  }

  it("refuses, and never spawns pocketbase at all (error)", () => {
    const dataDir = mkdtempSync(join(tmpdir(), "tp-live-data-"))
    const db = holdOpen(dataDir)
    let spawned = 0
    try {
      assert.equal(existsSync(join(dataDir, "data.db-shm")), true, "no WAL index to probe")
      assert.throws(
        () =>
          runMigrateUp({
            pbExe,
            dataDir,
            migrationsDir: migDir,
            hooksDir,
            exec: () => {
              spawned++
              return { status: 0, stdout: "", stderr: "" }
            },
          }),
        /server is running on this data dir/
      )
      // Refusing AFTER running the migrate would be a report, not a guard.
      assert.equal(spawned, 0, "pocketbase was launched against the live data dir")
    } finally {
      db.close()
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("sees the live holder through dataDirIsHeldOpen (expected)", () => {
    const dataDir = mkdtempSync(join(tmpdir(), "tp-live-data-"))
    const db = holdOpen(dataDir)
    try {
      assert.equal(dataDirIsHeldOpen(dataDir), true)
    } finally {
      db.close()
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("a stale -shm from a killed server is not a live server (edge)", () => {
    // Stop-Process leaves -shm and -wal on disk. Treating their existence as
    // liveness would refuse every migrate after a hard restart - a guard that
    // blocks the recovery is a worse outage than the one it prevents.
    const dataDir = mkdtempSync(join(tmpdir(), "tp-stale-data-"))
    try {
      writeFileSync(join(dataDir, "data.db"), "")
      writeFileSync(join(dataDir, "data.db-shm"), "")
      writeFileSync(join(dataDir, "data.db-wal"), "")
      assert.equal(dataDirIsHeldOpen(dataDir), false)
      // The probe renames and renames back; it must leave the dir as it found it.
      assert.equal(existsSync(join(dataDir, "data.db-shm")), true, "the probe ate the WAL index")
      assert.equal(
        readdirSync(dataDir).filter((n) => n.indexOf("probe") >= 0).length,
        0,
        "the probe left a scratch name behind: " + readdirSync(dataDir).join(", ")
      )
    } finally {
      rmSync(dataDir, { recursive: true, force: true })
    }
  })

  it("a dir with no WAL index, or no dir at all, is quiescent (boundary)", () => {
    const dataDir = mkdtempSync(join(tmpdir(), "tp-cold-data-"))
    try {
      assert.equal(dataDirIsHeldOpen(dataDir), false)
      writeFileSync(join(dataDir, "data.db"), "")
      assert.equal(dataDirIsHeldOpen(dataDir), false)
    } finally {
      rmSync(dataDir, { recursive: true, force: true })
    }
    assert.equal(dataDirIsHeldOpen(join(tmpdir(), "tp-no-such-data-dir")), false)
  })

  it("a quiescent dir still migrates (expected)", () => {
    const dataDir = mkdtempSync(join(tmpdir(), "tp-quiet-data-"))
    try {
      writeFileSync(join(dataDir, "data.db-shm"), "")
      const result = runMigrateUp({
        pbExe,
        dataDir,
        migrationsDir: migDir,
        hooksDir,
        exec: () => ({ status: 0, stdout: "Applied 015_walks.js\n", stderr: "" }),
      })
      assert.equal(result.code, 0)
    } finally {
      rmSync(dataDir, { recursive: true, force: true })
    }
  })
})

describe("the deploy sequence agents actually follow", () => {
  it("CLAUDE.md's ordered sequence names the stop step (error)", () => {
    // docs/SESSION-HANDOFF-2026-08-25.md step 3 says "stop the service, then
    // apply the migrations". CLAUDE.md is the doc an agent reads, and its
    // ordered sequence said copy, migrate, restart. Two docs disagreeing about
    // whether the service is running during DDL is how the wrong one gets run.
    const md = readFileSync(join(root, "CLAUDE.md"), "utf8")
    const para = /\*\*Migrations apply before hooks ever boot\.\*\*[\s\S]*?\n\n/.exec(md)
    assert.ok(para, "CLAUDE.md no longer carries the migrate-first paragraph")
    // The doc is hard-wrapped and the step is bolded, so the phrase is read
    // off the paragraph with its wrapping and emphasis normalized away.
    const flat = para[0].replace(/[*`]/g, "").replace(/\s+/g, " ")
    assert.match(
      flat,
      /stop the service/i,
      "the ordered sequence does not tell the operator to stop the service first"
    )
  })
})

