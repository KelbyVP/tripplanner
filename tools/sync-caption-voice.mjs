/**
 * Verify (and optionally rewrite) caption voice pack JSON vs JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node tools/sync-caption-voice.mjs
 *   node tools/sync-caption-voice.mjs --write
 */
import path from "node:path"
import { fileURLToPath } from "node:url"
import { makeTwin } from "./sync-pack-twin.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = path.join(__dirname, "..")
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
    dataRel: "data/caption_voice/packs/",
    tool: "tools/sync-caption-voice.mjs",
  },
  banner: "sync-caption-voice",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.CAPTION_VOICE_JSON ||
        path.join(root, "data", "caption_voice", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.CAPTION_VOICE_JS ||
        path.join(root, "pb", "pb_hooks", "caption_voice_pack.js"),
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

const isMain =
  process.argv[1] &&
  path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)

if (isMain) {
  process.exit(twin.run({ write: process.argv.includes("--write") }))
}
