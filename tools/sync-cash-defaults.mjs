/**
 * Verify (and optionally rewrite) cash defaults JSON vs JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node tools/sync-cash-defaults.mjs
 *   node tools/sync-cash-defaults.mjs --write
 */
import path from "node:path"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { makeTwin } from "./sync-pack-twin.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = path.join(__dirname, "..")

const twin = makeTwin({
  hashKeys: [
    "observed_on",
    "disclaimer",
    "default_party_size",
    "home_currency",
    "default_cash_operator",
    "countries",
  ],
  header: {
    brief: "Cash defaults pack twin (Brief 04).",
    dataRel: "data/cash_defaults/packs/",
    tool: "tools/sync-cash-defaults.mjs",
  },
  banner: "sync-cash-defaults",
  paths() {
    const require = createRequire(import.meta.url)
    const { ACTIVE_CASH_PACK_VERSION } = require(
      path.join(root, "pb", "pb_hooks", "cash_planner_lib.js")
    )
    return {
      jsonPath:
        process.env.CASH_PACK_JSON ||
        path.join(
          root,
          "data",
          "cash_defaults",
          "packs",
          ACTIVE_CASH_PACK_VERSION + ".json"
        ),
      jsPath:
        process.env.CASH_PACK_JS ||
        path.join(root, "pb", "pb_hooks", "cash_defaults_pack.js"),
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

const isMain =
  process.argv[1] &&
  path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)

if (isMain) {
  process.exit(twin.run())
}
