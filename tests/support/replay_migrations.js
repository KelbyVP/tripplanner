/**
 * Shared scan and throwaway replay for pb_migrations.
 * Always pass --dir; PocketBase defaults --dir next to the exe.
 */
import { spawnSync } from "node:child_process"
import { existsSync, mkdirSync, readdirSync } from "node:fs"
import { dirname, join, resolve } from "node:path"
import { fileURLToPath } from "node:url"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")

const NUMBERED = /^\d{3}_/

export function filenamesAfterNumbered(names) {
  const sorted = [...names].filter((n) => n.endsWith(".js")).sort()
  const numbered = sorted.filter((n) => NUMBERED.test(n))
  if (numbered.length === 0) return sorted
  const last = numbered[numbered.length - 1]
  return sorted.filter((n) => n > last)
}

export function generatedCollectionIds(source) {
  const ids = []
  const re = /findCollectionByNameOrId\(\s*(["'`])([^"'`]+)\1/g
  let m
  while ((m = re.exec(source))) {
    if (/^pbc_/i.test(m[2]) || /^[a-z]{2,5}_\d{6,}$/i.test(m[2])) {
      ids.push(m[2])
    }
  }
  return ids
}

function normalizePath(dir) {
  return resolve(dir).replace(/\//g, "\\").toLowerCase()
}

export function assertThrowawayDir(dir) {
  if (!dir) throw new Error("refusing empty data dir")
  const n = normalizePath(dir)
  if (n.startsWith("z:\\")) throw new Error("refusing Z: data dir")
  if (n.includes("dad\\coding\\tripplanner")) {
    throw new Error("refusing production pb_data")
  }
  const repoData = normalizePath(join(root, "pb/pb_data"))
  if (n === repoData || n.startsWith(repoData + "\\")) {
    throw new Error("refusing repo pb_data")
  }
}

function resolvePbExe() {
  const exe = join(root, "pb/pocketbase.exe")
  if (!existsSync(exe)) {
    throw new Error("pocketbase.exe missing at " + exe)
  }
  return exe
}

function runMigrate(exe, args, cwd) {
  const r = spawnSync(exe, args, {
    encoding: "utf8",
    cwd,
    timeout: 120000,
    windowsHide: true,
  })
  const text = String(r.stdout || "") + String(r.stderr || "")
  return { status: r.status, text, error: r.error }
}

export function replayMigrations(opts = {}) {
  const dataDir = opts.dataDir
  assertThrowawayDir(dataDir)
  const exe = opts.pbExe || resolvePbExe()
  const migrationsDir = opts.migrationsDir || join(root, "pb/pb_migrations")
  const hooksDir = opts.hooksDir || join(root, "pb/pb_hooks")
  mkdirSync(dataDir, { recursive: true })
  const publicDir = join(dataDir, "_public")
  mkdirSync(publicDir, { recursive: true })
  const files = readdirSync(migrationsDir).filter((n) => n.endsWith(".js"))
  const count = files.length
  if (count < 1) throw new Error("no migration files in " + migrationsDir)

  const common = [
    "--dir",
    dataDir,
    "--migrationsDir",
    migrationsDir,
    "--hooksDir",
    hooksDir,
    "--publicDir",
    publicDir,
    "--automigrate=false",
    "--hooksWatch=false",
  ]

  const firstUp = runMigrate(exe, ["migrate", "up", ...common], dataDir)
  const down = runMigrate(
    exe,
    ["migrate", "down", String(count), ...common],
    dataDir
  )
  const secondUp = runMigrate(exe, ["migrate", "up", ...common], dataDir)
  return { firstUp, down, secondUp, count }
}
