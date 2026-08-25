/**
 * Apply PocketBase migrations with a LIBS-ONLY hooks directory.
 *
 * Why this tool exists (2026-08-25): the runbook order "deploy hooks first,
 * then copy migrations, then restart" took the live instance down for about
 * two and a half minutes. pipeline/contract.js asserts every descriptor
 * against the live schema at boot and fails closed, so a hook set that
 * promises the `walks` collection refuses to start until migration 015 has
 * run - and under that order the migration only runs on the start the hooks
 * are refusing. A hook set that asserts a schema can never be deployed ahead
 * of the migration that creates it.
 *
 * The order that works, encoded here rather than in runbook prose:
 *
 *   1. Copy the new migrations and the new hooks to the destination.
 *   2. THIS TOOL: `pocketbase migrate up` with hooksDir pointed at a scratch
 *      copy of pb_hooks from which every *.pb.js has been removed. Migrations
 *      legitimately require collection_rules.js and friends from hooksDir
 *      (an empty hooksDir dies with "Invalid module"), but with no *.pb.js
 *      nothing registers and no boot contract runs.
 *   3. Start normally with the real hooksDir - the schema now satisfies the
 *      contract.
 *
 * The tool builds the scratch libs-only directory itself and deletes it on
 * the way out. An operator asked to build it by hand is the next outage.
 *
 * Usage (paths on the destination machine; run it where pocketbase.exe runs):
 *   node tools/migrate-up.mjs --data <pb_data> [--pb-exe <pocketbase.exe>]
 *                             [--migrations <pb_migrations>] [--hooks <pb_hooks>]
 * Defaults resolve to this repo's pb\ tree, so a local rehearsal needs only
 * --data pointed at a scratch directory.
 */
import { spawnSync } from "node:child_process"
import {
  copyFileSync,
  existsSync,
  mkdirSync,
  mkdtempSync,
  readdirSync,
  rmSync,
} from "node:fs"
import { tmpdir } from "node:os"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const root = join(dirname(fileURLToPath(import.meta.url)), "..")

/**
 * Every file under hooksDir, at any depth, EXCEPT *.pb.js - as sorted
 * "/"-separated paths relative to hooksDir. Everything that is not a wired
 * entry script travels: migrations may require any lib, and a file this walk
 * second-guesses is a migration that fails on the destination.
 */
export function libsOnlyFiles(hooksDir, prefix = "") {
  const out = []
  for (const entry of readdirSync(hooksDir, { withFileTypes: true })) {
    const rel = prefix ? prefix + "/" + entry.name : entry.name
    if (entry.isDirectory()) {
      out.push(...libsOnlyFiles(join(hooksDir, entry.name), rel))
    } else if (!entry.name.endsWith(".pb.js")) {
      out.push(rel)
    }
  }
  return out.sort()
}

/** Count of *.pb.js dropped, so the caller can report what was excluded. */
function pbScriptCount(hooksDir) {
  let n = 0
  for (const entry of readdirSync(hooksDir, { withFileTypes: true })) {
    if (entry.isDirectory()) n += pbScriptCount(join(hooksDir, entry.name))
    else if (entry.name.endsWith(".pb.js")) n++
  }
  return n
}

/**
 * Copy the libs-only view of hooksDir into destDir (which must exist).
 * Throws when the source holds no lib at all - migrating with nothing for
 * the migrations to require is the "Invalid module" failure, not a migrate.
 */
export function buildLibsOnlyDir(hooksDir, destDir) {
  const files = libsOnlyFiles(hooksDir)
  if (files.length < 1) {
    throw new Error(
      "libs-only build: no lib files under " + hooksDir + " - migrations would fail with Invalid module"
    )
  }
  for (const rel of files) {
    const to = join(destDir, rel)
    mkdirSync(dirname(to), { recursive: true })
    copyFileSync(join(hooksDir, rel), to)
  }
  return { copied: files.length, excluded: pbScriptCount(hooksDir) }
}

/** The exact argument list, one place, so the test and the run agree. */
export function migrateArgs({ dataDir, migrationsDir, libsDir }) {
  return [
    "migrate",
    "up",
    "--dir",
    dataDir,
    "--migrationsDir",
    migrationsDir,
    "--hooksDir",
    libsDir,
  ]
}

/**
 * Build the scratch libs-only dir, run `pocketbase migrate up` against it,
 * delete the scratch, and return {code, stdout, stderr, copied, excluded}.
 * `exec` is injectable for tests; the default runs the real exe.
 */
export function runMigrateUp({ pbExe, dataDir, migrationsDir, hooksDir, scratchBase, exec }) {
  if (!existsSync(pbExe)) throw new Error("pocketbase exe missing at " + pbExe)
  if (!existsSync(migrationsDir)) throw new Error("migrations dir missing at " + migrationsDir)
  if (!existsSync(hooksDir)) throw new Error("hooks dir missing at " + hooksDir)
  const run =
    exec || ((file, args) => spawnSync(file, args, { encoding: "utf8" }))
  const scratch = mkdtempSync(join(scratchBase || tmpdir(), "tp-libs-only-"))
  try {
    const { copied, excluded } = buildLibsOnlyDir(hooksDir, scratch)
    const result = run(pbExe, migrateArgs({ dataDir, migrationsDir, libsDir: scratch }))
    const stdout = result.stdout || ""
    const stderr = result.stderr || ""
    let code = result.status === null || result.status === undefined ? 1 : result.status
    // Fail closed on the OUTPUT, not only the status: pocketbase 0.39 prints
    // "Error: failed to apply migration ...: Invalid module" and still EXITS 0
    // (measured 2026-08-25). A tool that trusted that status would report a
    // failed migrate as done and hand the operator the boot loop back.
    if (code === 0 && /^Error:|failed to apply migration/m.test(stdout + stderr)) {
      code = 1
    }
    return { code, stdout, stderr, copied, excluded }
  } finally {
    rmSync(scratch, { recursive: true, force: true })
  }
}

function parseFlags(argv) {
  const flags = {}
  for (let i = 0; i < argv.length; i += 2) {
    flags[argv[i]] = argv[i + 1]
  }
  return flags
}

export function mainArgs(argv) {
  const flags = parseFlags(argv)
  if (!flags["--data"]) {
    throw new Error("usage: node tools/migrate-up.mjs --data <pb_data> [--pb-exe ...] [--migrations ...] [--hooks ...]")
  }
  return {
    pbExe: flags["--pb-exe"] || join(root, "pb", "pocketbase.exe"),
    dataDir: flags["--data"],
    migrationsDir: flags["--migrations"] || join(root, "pb", "pb_migrations"),
    hooksDir: flags["--hooks"] || join(root, "pb", "pb_hooks"),
  }
}

if (process.argv[1] && import.meta.url === new URL("file://" + process.argv[1].replace(/\\/g, "/")).href) {
  const opts = mainArgs(process.argv.slice(2))
  const result = runMigrateUp(opts)
  process.stdout.write(result.stdout)
  process.stderr.write(result.stderr)
  if (result.code === 0) {
    console.log(
      "OK migrated with libs-only hooks (" + result.copied + " libs, " +
        result.excluded + " .pb.js excluded). Start normally with the real hooksDir."
    )
  }
  process.exitCode = result.code
}
