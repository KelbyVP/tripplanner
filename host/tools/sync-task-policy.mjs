/**
 * Verify (and optionally rewrite) the task-policy pack JSON vs its JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-task-policy.mjs
 *   node host/tools/sync-task-policy.mjs --write
 */
import path from "node:path"
import {
  activePackVersion,
  loadPackSchema,
  makeTwin,
  runTwinIfMain,
  validateAgainstSchema,
} from "./sync-pack-twin.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const root = repoRoot()
const PACK_VERSION = activePackVersion(
  path.join(root, "kit", "data", "task_policy", "packs")
)
const SCHEMA = loadPackSchema(path.join(root, "kit", "data", "task_policy"))

export function validatePack(pack) {
  return validateAgainstSchema(pack, SCHEMA)
}

const twin = makeTwin({
  hashKeys: ["observed_on", "note", "default_source", "policies"],
  header: {
    brief: "Task-source policy pack twin (TDD step 2b.5, gap S34).",
    dataRel: "kit/data/task_policy/packs/",
    tool: "host/tools/sync-task-policy.mjs",
  },
  banner: "sync-task-policy",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.TASK_POLICY_JSON ||
        path.join(root, "kit", "data", "task_policy", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.TASK_POLICY_JS ||
        path.join(root, "host", "pb_hooks", "task_policy_pack.js"),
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
