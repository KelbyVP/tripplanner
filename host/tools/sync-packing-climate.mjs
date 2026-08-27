/**
 * Verify (and optionally rewrite) packing climate JSON vs JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-packing-climate.mjs
 *   node host/tools/sync-packing-climate.mjs --write
 */
import path from "node:path"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { repoRoot } from "./lib/repo-root.mjs"
import {
  makeTwin,
  isMainModule as twinIsMainModule,
  runTwinIfMain,
} from "./sync-pack-twin.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = repoRoot()

const twin = makeTwin({
  hashKeys: [
    "observed_on",
    "disclaimer",
    "default_band",
    "by_date",
    "by_kind",
  ],
  header: {
    brief: "Packing climate pack twin (Brief 07).",
    dataRel: "kit/data/packing_climate/packs/",
    tool: "host/tools/sync-packing-climate.mjs",
  },
  banner: "sync-packing-climate",
  paths() {
    const require = createRequire(import.meta.url)
    const twinPack = require(
      path.join(root, "host", "pb_hooks", "packing_climate_pack.js")
    )
    const packVersion = String(twinPack.pack_version || "")
    return {
      jsonPath:
        process.env.PACKING_CLIMATE_JSON ||
        path.join(root, "kit", "data", "packing_climate", "packs", packVersion + ".json"),
      jsPath:
        process.env.PACKING_CLIMATE_JS ||
        path.join(root, "host", "pb_hooks", "packing_climate_pack.js"),
      packVersion: packVersion,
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

export function isMainModule(argv = process.argv, metaUrl = import.meta.url) {
  return twinIsMainModule(argv, metaUrl)
}

runTwinIfMain(import.meta.url, twin)
