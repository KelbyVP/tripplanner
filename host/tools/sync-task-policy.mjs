/**
 * Verify (and optionally rewrite) the task-policy pack JSON vs its JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-task-policy.mjs
 *   node host/tools/sync-task-policy.mjs --write
 */
import path from "node:path"
import { activePackVersion, makeTwin, runTwinIfMain } from "./sync-pack-twin.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const root = repoRoot()
const PACK_VERSION = activePackVersion(
  path.join(root, "kit", "data", "task_policy", "packs")
)
const MATCH = { prefix: true, contains: true }

export function validatePack(pack) {
  const issues = []
  if (!pack || typeof pack !== "object") {
    issues.push("missing pack")
    return { ok: false, issues }
  }
  if (!pack.default_source || typeof pack.default_source !== "string") {
    issues.push("default_source is missing, and sourceFor needs a fallback")
  }
  const policies = pack.policies
  if (!Array.isArray(policies) || policies.length === 0) {
    issues.push("policies is missing or empty")
    return { ok: false, issues }
  }
  const seenIds = new Set()
  const seenTokens = new Set()
  for (const row of policies) {
    if (!row || typeof row !== "object") {
      issues.push("a policy row is not an object")
      continue
    }
    const id = String(row.id || "")
    if (!id) issues.push("a policy row has no id")
    if (seenIds.has(id)) issues.push("policy id " + id + " appears twice")
    seenIds.add(id)
    if (MATCH[row.match] !== true) {
      issues.push("policy " + id + " match must be prefix or contains")
    }
    if (!row.token || typeof row.token !== "string") {
      issues.push("policy " + id + " has no token")
    } else if (seenTokens.has(row.token)) {
      // Two rows on one token means two answers to the same question, and
      // which one wins would be an accident of file order.
      issues.push("token " + row.token + " appears twice")
    } else {
      seenTokens.add(row.token)
    }
    for (const flag of ["stamps_document_on_confirm", "scope_bound"]) {
      // Required booleans, not optional ones: an absent key is falsy, so a row
      // that forgot `scope_bound` would silently read as "not scope bound" and
      // a cash order would be updated across a scope boundary instead of
      // recreated.
      if (typeof row[flag] !== "boolean") {
        issues.push("policy " + id + " does not declare " + flag + " true or false")
      }
    }
    if (typeof row.source !== "string") {
      issues.push("policy " + id + " source must be a string, empty for no opinion")
    }
    // The reason is the review: a namespace with a policy and no stated reason
    // is a rule nobody can weigh.
    if (!row.why || String(row.why).length < 40) {
      issues.push("policy " + id + " has no real why")
    }
  }
  return { ok: issues.length === 0, issues }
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
