/**
 * Verify (and optionally rewrite) cash defaults JSON vs JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-cash-defaults.mjs
 *   node host/tools/sync-cash-defaults.mjs --write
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
    "default_party_size",
    "home_currency",
    "default_cash_operator",
    "country_aliases",
    "countries",
  ],
  header: {
    brief: "Cash defaults pack twin (Brief 04).",
    dataRel: "kit/data/cash_defaults/packs/",
    tool: "host/tools/sync-cash-defaults.mjs",
  },
  banner: "sync-cash-defaults",
  paths() {
    const require = createRequire(import.meta.url)
    const { ACTIVE_CASH_PACK_VERSION } = require(
      path.join(root, "host", "pb_hooks", "cash", "cash_planner_lib.js")
    )
    return {
      jsonPath:
        process.env.CASH_PACK_JSON ||
        path.join(root, "kit", "data",
          "cash_defaults",
          "packs",
          ACTIVE_CASH_PACK_VERSION + ".json"
        ),
      jsPath:
        process.env.CASH_PACK_JS ||
        path.join(root, "host", "pb_hooks", "cash_defaults_pack.js"),
      packVersion: ACTIVE_CASH_PACK_VERSION,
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
