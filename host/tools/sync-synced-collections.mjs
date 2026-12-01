/**
 * Verify (and optionally rewrite) the synced-collection pack JSON vs its JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * TDD 01 Phase 3 step 3.6. Migration 020 DISCOVERS the synced set - "every
 * define() collection with a scope relation" - and this pack says, for each one,
 * whether a device may push it and what makes two rows the same row. The set
 * itself is never listed here twice: `host/tests/schema/synced_collections_twin.test.js`
 * derives it by replaying the migrations and holds this file to it in both
 * directions, so a collection that gains a scope fails the gate until somebody
 * decides which list it belongs in.
 *
 * Usage:
 *   node host/tools/sync-synced-collections.mjs
 *   node host/tools/sync-synced-collections.mjs --write
 */
import path from "node:path"
import { fileURLToPath } from "node:url"
import { activePackVersion, makeTwin, runTwinIfMain } from "./sync-pack-twin.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const root = repoRoot()
const PACK_VERSION = activePackVersion(
  path.join(root, "kit", "data", "sync_collections", "packs")
)

/**
 * The two policies TDD 6.9 names, spelled as `kvp::sync::conflictPolicyName`
 * spells them. The client turns these strings into ConflictPolicyKind, so a
 * third word here would be a policy no build can resolve.
 */
const POLICIES = {
  "preserve-every-version": true,
  "remote-envelope-wins": true,
}

function nonEmptyString(value) {
  return typeof value === "string" && value.trim().length > 0
}

function checkSyncRow(issues, row, index) {
  const where = "syncs[" + index + "]"
  if (!row || typeof row !== "object") {
    issues.push(where + " is not an object")
    return null
  }
  const name = row.name
  if (!nonEmptyString(name)) {
    issues.push(where + " has no name")
    return null
  }
  if (!Array.isArray(row.natural_key) || row.natural_key.length === 0) {
    // The library refuses this too. Refusing it here as well means the pack
    // cannot ship a row that every client would then drop on the floor.
    issues.push(name + " declares no natural key")
  } else {
    const seen = {}
    for (const field of row.natural_key) {
      if (!nonEmptyString(field)) {
        issues.push(name + " has a natural-key field with no name")
        continue
      }
      if (seen[field]) issues.push(name + " names " + field + " twice in its natural key")
      seen[field] = true
    }
  }
  if (typeof row.tombstones !== "boolean") {
    issues.push(name + " must say whether a delete leaves a tombstone")
  }
  if (!POLICIES[row.policy]) {
    issues.push(name + " policy must be one of " + Object.keys(POLICIES).join(", "))
  }
  // The basis is the whole point of the rule at the top of the pack: a natural
  // key with no server-side basis is this file inventing one.
  if (!nonEmptyString(row.basis)) {
    issues.push(name + " does not say what asserts its natural key")
  }
  return name
}

function checkNotYetRow(issues, row, index) {
  const where = "not_yet[" + index + "]"
  if (!row || typeof row !== "object") {
    issues.push(where + " is not an object")
    return null
  }
  if (!nonEmptyString(row.name)) {
    issues.push(where + " has no name")
    return null
  }
  if (!nonEmptyString(row.reason)) {
    issues.push(row.name + " is held back with no reason")
  }
  return row.name
}

export function validatePack(pack) {
  const issues = []
  if (!nonEmptyString(pack.rule)) {
    issues.push("the pack does not state the rule it applies")
  }
  const seen = {}
  const lists = [
    ["syncs", pack.syncs, checkSyncRow],
    ["not_yet", pack.not_yet, checkNotYetRow],
  ]
  for (const [key, list, check] of lists) {
    if (!Array.isArray(list)) {
      issues.push(key + " is missing")
      continue
    }
    for (let i = 0; i < list.length; i++) {
      const name = check(issues, list[i], i)
      if (!name) continue
      // One answer per collection. A name in both lists is two answers, and the
      // fail-closed one would lose to whichever list a reader looked at first.
      if (seen[name]) issues.push(name + " is listed twice")
      seen[name] = true
    }
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: ["rule", "syncs", "not_yet"],
  header: {
    brief: "Synced-collection pack twin (which collections a device may push).",
    dataRel: "kit/data/sync_collections/packs/",
    tool: "host/tools/sync-synced-collections.mjs",
  },
  banner: "sync-synced-collections",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.SYNCED_COLLECTIONS_JSON ||
        path.join(root, "kit", "data", "sync_collections", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.SYNCED_COLLECTIONS_JS ||
        path.join(root, "host", "pb_hooks", "synced_collections_pack.js"),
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
