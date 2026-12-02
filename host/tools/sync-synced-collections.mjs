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
  path.join(root, "kit", "data", "sync_collections", "packs")
)

const SCHEMA = loadPackSchema(path.join(root, "kit", "data", "sync_collections"))

function rowName(row) {
  return row && typeof row.name === "string" && row.name.trim() ? row.name.trim() : ""
}

export function validatePack(pack) {
  const structural = validateAgainstSchema(pack, SCHEMA)
  if (!pack || typeof pack !== "object") return structural
  const issues = structural.issues.slice()
  const seen = {}
  for (const list of [pack.syncs, pack.not_yet]) {
    if (!Array.isArray(list)) continue
    for (const row of list) {
      const name = rowName(row)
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
