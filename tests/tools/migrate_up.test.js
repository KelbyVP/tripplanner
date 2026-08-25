/**
 * tools/migrate-up.mjs: apply migrations BEFORE the wired hooks ever load.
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
import { existsSync, mkdirSync, mkdtempSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  libsOnlyFiles,
  buildLibsOnlyDir,
  migrateArgs,
  mainArgs,
  runMigrateUp,
} from "../../tools/migrate-up.mjs"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const pbExe = join(root, "pb/pocketbase.exe")
const migDir = join(root, "pb/pb_migrations")
const hooksDir = join(root, "pb/pb_hooks")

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
    assert.equal(opts.pbExe, join(root, "pb", "pocketbase.exe"))
    assert.equal(opts.migrationsDir, join(root, "pb", "pb_migrations"))
    assert.equal(opts.hooksDir, join(root, "pb", "pb_hooks"))
    const explicit = mainArgs([
      "--data", "d", "--pb-exe", "e", "--migrations", "m", "--hooks", "h",
    ])
    assert.deepEqual(explicit, { pbExe: "e", dataDir: "d", migrationsDir: "m", hooksDir: "h" })
  })

  it("no --data is a usage error, not a default (error)", () => {
    assert.throws(() => mainArgs([]), /usage: node tools\/migrate-up\.mjs/)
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
