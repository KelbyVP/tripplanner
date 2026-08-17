/**
 * Verify (and optionally rewrite) activity level JSON vs JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node tools/sync-activity-level.mjs
 *   node tools/sync-activity-level.mjs --write
 */
import path from "node:path"
import { fileURLToPath } from "node:url"
import { makeTwin } from "./sync-pack-twin.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = path.join(__dirname, "..")
const PACK_VERSION = "2026.08.1"

const twin = makeTwin({
  hashKeys: ["observed_on", "disclaimer", "values"],
  header: {
    brief: "Activity level pack twin.",
    dataRel: "data/activity_level/packs/",
    tool: "tools/sync-activity-level.mjs",
  },
  banner: "sync-activity-level",
  paths() {
    return {
      jsonPath:
        process.env.ACTIVITY_LEVEL_JSON ||
        path.join(root, "data", "activity_level", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.ACTIVITY_LEVEL_JS ||
        path.join(root, "pb", "pb_hooks", "activity_level_pack.js"),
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

const isMain =
  process.argv[1] &&
  path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)

if (isMain) {
  process.exit(twin.run())
}
