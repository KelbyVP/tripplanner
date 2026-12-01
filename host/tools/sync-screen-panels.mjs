/**
 * Verify (and optionally rewrite) the screen-panel pack JSON vs its JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-screen-panels.mjs
 *   node host/tools/sync-screen-panels.mjs --write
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
const PACK_VERSION = activePackVersion(path.join(root, "kit", "data", "screen_panels", "packs"))
const SCHEMA = loadPackSchema(path.join(root, "kit", "data", "screen_panels"))

export function validatePack(pack) {
  const structural = validateAgainstSchema(pack, SCHEMA)
  if (!structural.ok || !pack || !Array.isArray(pack.panels)) return structural
  const issues = structural.issues.slice()
  const seen = {}
  for (const panel of pack.panels) {
    if (!panel || typeof panel !== "object") continue
    if (!(panel.short_px < panel.long_px)) {
      issues.push("panel " + panel.short_px + "x" + panel.long_px + " is not short-side first")
    }
    const key = String(panel.short_px) + "x" + String(panel.long_px)
    if (seen[key]) issues.push("panel " + key + " is listed twice")
    seen[key] = true
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: ["panels"],
  header: {
    brief: "Device screen-panel pack twin (modularity ticket 20).",
    dataRel: "kit/data/screen_panels/packs/",
    tool: "host/tools/sync-screen-panels.mjs",
  },
  banner: "sync-screen-panels",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.SCREEN_PANELS_JSON ||
        path.join(root, "kit", "data", "screen_panels", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.SCREEN_PANELS_JS ||
        path.join(root, "host", "pb_hooks", "screen_panels_pack.js"),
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
