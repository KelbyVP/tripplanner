/**
 * Verify (and optionally rewrite) entry pack JSON vs JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-entry-pack.mjs
 *   node host/tools/sync-entry-pack.mjs --write
 *
 * Optional env overrides for tests:
 *   ENTRY_PACK_JSON, ENTRY_PACK_JS
 */
import path from "node:path"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { makeTwin, runTwinIfMain } from "./sync-pack-twin.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = repoRoot()

const twin = makeTwin({
  hashKeys: [
    "observed_on",
    "disclaimer",
    "sources",
    "regimes",
    "trip_meta_checks",
  ],
  header: {
    brief: "Entry rules pack twin (Brief 03 PR1).",
    dataRel: "kit/data/entry_rules/packs/",
    tool: "host/tools/sync-entry-pack.mjs",
  },
  banner: "sync-entry-pack",
  paths() {
    const require = createRequire(import.meta.url)
    const { ACTIVE_PACK_VERSION } = require(
      path.join(root, "host", "pb_hooks", "entry_rules_lib.js")
    )
    return {
      jsonPath:
        process.env.ENTRY_PACK_JSON ||
        path.join(root, "kit", "data",
          "entry_rules",
          "packs",
          ACTIVE_PACK_VERSION + ".json"
        ),
      jsPath:
        process.env.ENTRY_PACK_JS ||
        path.join(root, "host", "pb_hooks", "entry_rules_pack.js"),
      packVersion: ACTIVE_PACK_VERSION,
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

runTwinIfMain(import.meta.url, twin)
