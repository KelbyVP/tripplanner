/**
 * Verify (and optionally rewrite) day_kinds pack JSON vs JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node tools/sync-day-kinds.mjs
 *   node tools/sync-day-kinds.mjs --write
 */
import path from "node:path"
import { fileURLToPath } from "node:url"
import { makeTwin } from "./sync-pack-twin.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = path.join(__dirname, "..")
const PACK_VERSION = "2026.08.1"

export const REQUIRED_KINDS = [
  "port",
  "sea",
  "drive",
  "rest",
  "flight",
  "rail",
  "hotel",
  "embark",
  "disembark",
]

const FLAGS = ["is_moving", "has_departure_deadline", "spends_local_cash"]

export function validatePack(pack) {
  const issues = []
  if (!pack || typeof pack !== "object") {
    issues.push("missing pack")
    return { ok: false, issues }
  }
  if (!pack.observed_on) {
    issues.push("observed_on empty")
  }
  if (!pack.disclaimer) {
    issues.push("disclaimer empty")
  }
  if (!pack.kinds || typeof pack.kinds !== "object") {
    issues.push("kinds table is missing")
    return { ok: false, issues }
  }
  for (const key of REQUIRED_KINDS) {
    if (!Object.prototype.hasOwnProperty.call(pack.kinds, key)) {
      issues.push("kinds missing " + key)
    }
  }
  for (const key of Object.keys(pack.kinds)) {
    const row = pack.kinds[key]
    if (!row || typeof row !== "object") {
      issues.push("kinds." + key + " is not an object")
      continue
    }
    if (!row.label) {
      issues.push("kinds." + key + " missing label")
    }
    for (const flag of FLAGS) {
      if (typeof row[flag] !== "boolean") {
        issues.push("kinds." + key + " " + flag + " not boolean")
      }
    }
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: ["observed_on", "disclaimer", "kinds"],
  header: {
    brief: "Day-kinds pack twin (Phase G.1).",
    dataRel: "data/day_kinds/packs/",
    tool: "tools/sync-day-kinds.mjs",
  },
  banner: "sync-day-kinds",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.DAY_KINDS_JSON ||
        path.join(root, "data", "day_kinds", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.DAY_KINDS_JS ||
        path.join(root, "pb", "pb_hooks", "day_kinds_pack.js"),
      packVersion: PACK_VERSION,
    }
  },
})

export const stableStringify = twin.stableStringify
export const contentHash = twin.contentHash
export const comparePacks = twin.comparePacks
export const defaultPaths = twin.defaultPaths
export const loadJsonPack = twin.loadJsonPack
export const loadJsPack = twin.loadJsPack
export const writeJsTwin = twin.writeJsTwin
export const runSync = twin.run

const isMain =
  process.argv[1] &&
  path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)

if (isMain) {
  process.exit(twin.run({ write: process.argv.includes("--write") }))
}
