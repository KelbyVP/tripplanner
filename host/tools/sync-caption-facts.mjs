/**
 * Verify (and optionally rewrite) caption facts pack JSON vs JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-caption-facts.mjs
 *   node host/tools/sync-caption-facts.mjs --write
 */
import path from "node:path"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import {
  activePackVersion,
  loadPackSchema,
  makeTwin,
  runTwinIfMain,
  validateAgainstSchema,
} from "./sync-pack-twin.mjs"
import { DAY_DEFS } from "../../kit/data/trips/reference-trip-data.js"
import { repoRoot } from "./lib/repo-root.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = repoRoot()
const PACK_VERSION = activePackVersion(
  path.join(root, "kit", "data", "caption_facts", "packs")
)
const require = createRequire(import.meta.url)

const ESCAPE_DATES = DAY_DEFS.map((d) => d.date)

function loadCaptionLib() {
  return require(path.join(root, "host", "pb_hooks", "assets", "caption_lib.js"))
}

function loadVoicePack() {
  return require(path.join(root, "host", "pb_hooks", "caption_voice_pack.js"))
}

const SCHEMA = loadPackSchema(path.join(root, "kit", "data", "caption_facts"))

export function validatePack(pack) {
  if (!pack || typeof pack !== "object") return validateAgainstSchema(pack, SCHEMA)
  const issues = []
  const byDate = pack.by_date
  if (!byDate || typeof byDate !== "object") {
    issues.push("by_date table is missing")
    return { ok: false, issues }
  }
  for (const date of ESCAPE_DATES) {
    if (!byDate[date]) issues.push("missing date " + date)
  }
  let lib = loadCaptionLib()
  let voice = loadVoicePack()
  for (const date of Object.keys(byDate)) {
    const row = byDate[date] || {}
    const signed = row.signed === true
    const token = row.token == null ? "" : String(row.token).trim()
    if (signed && token === "") {
      issues.push(date + " signed true with empty token")
      continue
    }
    if (!signed && token === "") continue
    const words = token.split(/\s+/).filter(Boolean)
    if (words.length > 4) issues.push(date + " token over 4 words")
    if (voice && lib && lib.bannedStem && lib.normalize) {
      const n = lib.normalize(token)
      const prefix = (voice.banned_prefix_stems || []).some((stem) => {
        const s = lib.normalize(stem)
        return n === s || n.indexOf(s + " ") === 0
      })
      if (prefix) issues.push(date + " token prefix stem")
      const anywhere = (voice.banned_anywhere_words || []).some((w) => {
        return words.map((x) => lib.normalize(x)).includes(lib.normalize(w))
      })
      if (anywhere) issues.push(date + " token anywhere-word")
    }
    if (lib && lib.placeTokens) {
      const day = DAY_DEFS.find((d) => d.date === date) || { date: date }
      const tokens = lib.placeTokens(day, DAY_DEFS)
      const tokenWords = token.toLowerCase().split(/\s+/).filter(Boolean)
      const hit = tokenWords.some((w) => tokens.includes(w))
      if (hit) issues.push(date + " token place intersect")
    }
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: ["trip", "by_date"],
  header: {
    brief: "Caption facts pack twin (Brief 09).",
    dataRel: "kit/data/caption_facts/packs/",
    tool: "host/tools/sync-caption-facts.mjs",
  },
  banner: "sync-caption-facts",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.CAPTION_FACTS_JSON ||
        path.join(root, "kit", "data", "caption_facts", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.CAPTION_FACTS_JS ||
        path.join(root, "host", "pb_hooks", "caption_facts_pack.js"),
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
