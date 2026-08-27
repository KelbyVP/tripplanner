/**
 * Verify (and optionally rewrite) caption voice pack JSON vs JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-caption-voice.mjs
 *   node host/tools/sync-caption-voice.mjs --write
 */
import path from "node:path"
import { fileURLToPath } from "node:url"
import { makeTwin, runTwinIfMain } from "./sync-pack-twin.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = repoRoot()
const PACK_VERSION = "2026.08.1"

export function validatePack(pack) {
  const issues = []
  if (!pack || typeof pack !== "object") {
    issues.push("missing pack")
    return { ok: false, issues }
  }
  if (!pack.voice || typeof pack.voice !== "object") {
    issues.push("voice table is missing")
  }
  if (!pack.slots || typeof pack.slots !== "object") {
    issues.push("slots table is missing")
  }
  const providers = pack.providers || {}
  for (const name of Object.keys(providers)) {
    const provider = providers[name] || {}
    if (provider.license == null || provider.license === "") {
      issues.push("provider " + name + " missing license")
    }
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: [
    "prompt_version",
    "voice",
    "slots",
    "banned_prefix_stems",
    "banned_anywhere_words",
    "max_words",
    "min_words",
    "max_chars",
    "target_words",
    "providers",
  ],
  header: {
    brief: "Caption voice pack twin (Brief 09).",
    dataRel: "kit/data/caption_voice/packs/",
    tool: "host/tools/sync-caption-voice.mjs",
  },
  banner: "sync-caption-voice",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.CAPTION_VOICE_JSON ||
        path.join(root, "kit", "data", "caption_voice", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.CAPTION_VOICE_JS ||
        path.join(root, "host", "pb_hooks", "caption_voice_pack.js"),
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
export const runSync = twin.run

runTwinIfMain(import.meta.url, twin)
