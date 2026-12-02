/**
 * Verify (and optionally rewrite) the port-phrases pack JSON vs its JS twin.
 *
 * Usage:
 *   node host/tools/sync-port-phrases.mjs
 *   node host/tools/sync-port-phrases.mjs --write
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
const PACK_VERSION = activePackVersion(path.join(root, "kit", "data", "port_phrases", "packs"))
const SCHEMA = loadPackSchema(path.join(root, "kit", "data", "port_phrases"))
const PHRASE_KEYS = ["category", "english", "translated", "phonetic"]

export function validatePack(pack) {
  const structural = validateAgainstSchema(pack, SCHEMA)
  if (!structural.ok || !pack || !Array.isArray(pack.languages)) return structural
  const issues = structural.issues.slice()
  const seen = {}
  for (const language of pack.languages) {
    const code = language && language.code
    if (seen[code]) issues.push("language " + code + " is listed twice")
    seen[code] = true
    for (const phrase of language.phrases || []) {
      for (const key of PHRASE_KEYS) {
        if (!phrase || typeof phrase[key] !== "string" || !phrase[key].trim()) {
          issues.push("language " + code + " phrase is missing " + key)
        }
      }
    }
    if ((language.phrases || []).length < 5) {
      issues.push("language " + code + " has fewer than 5 phrases")
    }
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: ["default_language", "languages"],
  header: {
    brief: "Port phrase pack twin (modularity ticket 24).",
    dataRel: "kit/data/port_phrases/packs/",
    tool: "host/tools/sync-port-phrases.mjs",
  },
  banner: "sync-port-phrases",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.PORT_PHRASES_JSON ||
        path.join(root, "kit", "data", "port_phrases", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.PORT_PHRASES_JS ||
        path.join(root, "host", "pb_hooks", "port_phrases_pack.js"),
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
