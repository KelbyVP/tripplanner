/**
 * Verify (and optionally rewrite) the vocabulary pack JSON vs its JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-vocabulary.mjs
 *   node host/tools/sync-vocabulary.mjs --write
 */
import path from "node:path"
import { makeTwin, runTwinIfMain } from "./sync-pack-twin.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const root = repoRoot()
const PACK_VERSION = "2026.09.1"

/** Every enumeration the pack must carry. A missing one is a silent hole. */
const ENUM_KEYS = [
  "day_kinds",
  "occasion_kinds",
  "exposure",
  "activity_level",
  "document_kinds",
  "task_states",
  "task_statuses",
]

function checkEnum(issues, pack, key) {
  const list = pack[key]
  if (!Array.isArray(list) || list.length === 0) {
    issues.push(key + " is missing or empty")
    return
  }
  const seen = new Set()
  for (const value of list) {
    if (typeof value !== "string" || !value.trim()) {
      issues.push(key + " holds a value that is not a non-empty string")
      continue
    }
    // A select column stores the literal, so a duplicate would make two rows
    // spell the same state and every count of it wrong.
    if (seen.has(value)) issues.push(key + " lists " + value + " twice")
    seen.add(value)
  }
}

/**
 * A map keyed on an enumeration must be TOTAL over it. A partial map is the
 * shape the gap describes: a new document kind that quietly gets no watch
 * offsets, or a new task state that quietly reads as `open`.
 */
function checkTotalMap(issues, pack, mapKey, enumKey, valueCheck) {
  const map = pack[mapKey]
  if (!map || typeof map !== "object" || Array.isArray(map)) {
    issues.push(mapKey + " is missing")
    return
  }
  const list = Array.isArray(pack[enumKey]) ? pack[enumKey] : []
  for (const key of list) {
    if (!Object.prototype.hasOwnProperty.call(map, key)) {
      issues.push(mapKey + " has no entry for " + enumKey + " value " + key)
      continue
    }
    const issue = valueCheck(map[key])
    if (issue) issues.push(mapKey + "." + key + " " + issue)
  }
  for (const key of Object.keys(map)) {
    if (list.indexOf(key) < 0) {
      issues.push(mapKey + " names " + key + ", which is not in " + enumKey)
    }
  }
}

export function validatePack(pack) {
  const issues = []
  if (!pack || typeof pack !== "object") {
    issues.push("missing pack")
    return { ok: false, issues }
  }
  for (const key of ENUM_KEYS) checkEnum(issues, pack, key)
  checkTotalMap(issues, pack, "default_watch", "document_kinds", (offsets) => {
    if (!Array.isArray(offsets) || offsets.length === 0) return "is not a list of offsets"
    for (const n of offsets) {
      if (typeof n !== "number" || !isFinite(n) || n < 0 || n % 1 !== 0) {
        return "holds an offset that is not a whole number of days"
      }
    }
    return ""
  })
  const statuses = Array.isArray(pack.task_statuses) ? pack.task_statuses : []
  checkTotalMap(issues, pack, "task_state_status", "task_states", (status) =>
    statuses.indexOf(status) >= 0 ? "" : "is not one of task_statuses"
  )
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: ENUM_KEYS.concat([
    "observed_on",
    "note",
    "default_watch",
    "task_state_status",
  ]),
  header: {
    brief: "Domain vocabulary pack twin (TDD step 2b.1, gap S25).",
    dataRel: "kit/data/vocabulary/packs/",
    tool: "host/tools/sync-vocabulary.mjs",
  },
  banner: "sync-vocabulary",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.VOCABULARY_PACK_JSON ||
        path.join(root, "kit", "data", "vocabulary", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.VOCABULARY_PACK_JS ||
        path.join(root, "host", "pb_hooks", "vocabulary_pack.js"),
      packVersion: PACK_VERSION,
    }
  },
})

export const HASH_KEYS = twin.HASH_KEYS
export const stableStringify = twin.stableStringify
export const contentHash = twin.contentHash
export const comparePacks = twin.comparePacks
export const defaultPaths = twin.defaultPaths
export const loadJsonPack = twin.loadJsonPack
export const loadJsPack = twin.loadJsPack
export const writeJsTwin = twin.writeJsTwin
export const runSync = twin.run

runTwinIfMain(import.meta.url, twin)
