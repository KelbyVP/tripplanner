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
import {
  activePackVersion,
  loadPackSchema,
  makeTwin,
  runTwinIfMain,
  validateAgainstSchema,
} from "./sync-pack-twin.mjs"
import { repoRoot } from "./lib/repo-root.mjs"
import { createRequire } from "node:module"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = repoRoot()
const PACK_VERSION = activePackVersion(
  path.join(root, "kit", "data", "caption_voice", "packs")
)

const requireHook = createRequire(import.meta.url)

/**
 * The day kinds the voice pack has to have a slot for.
 *
 * Read from the vocabulary pack, never typed here: the whole point of Phase G
 * is that adding a day kind is one edit plus one migration, and a second list
 * of them in this validator would be the third copy S25 already removed once.
 */
function dayKinds() {
  return requireHook(path.join(root, "host", "pb_hooks", "vocabulary_pack.js")).day_kinds
}

const SCHEMA = loadPackSchema(path.join(root, "kit", "data", "caption_voice"))

export function validatePack(pack) {
  if (!pack || typeof pack !== "object") return validateAgainstSchema(pack, SCHEMA)
  const issues = []
  if (!pack.voice || typeof pack.voice !== "object") {
    issues.push("voice table is missing")
  }
  if (!pack.slots || typeof pack.slots !== "object") {
    issues.push("slots table is missing")
  } else {
    // Phase G / C43. A day kind with no slot row is captioned in whatever the
    // default slot says, so a road trip would read in the cruise voice with
    // nothing going red. Total in both directions: a slot for a kind the
    // vocabulary does not declare is a row nothing can ever select.
    const kinds = dayKinds()
    for (const kind of kinds) {
      const line = pack.slots[kind]
      if (typeof line !== "string" || !line.trim()) {
        issues.push("slots has no instruction for day kind " + kind)
      }
    }
    for (const key of Object.keys(pack.slots)) {
      if (kinds.indexOf(key) < 0) issues.push("slots names " + key + ", which is not a day kind")
    }
    if (!pack.slots[pack.default_slot]) {
      issues.push("default_slot names no slot")
    }
  }
  // Both tables are keyed on SLOT and are deliberately partial: a slot with no
  // entry has no phrase, which is what "" means at the call site. Total would
  // be wrong here - "at sea" is a sea phrase and inventing a driving one to
  // fill the table is exactly the cruise-words-in-code shape C43 names.
  for (const table of ["nameless_passage", "slot_phrases"]) {
    const rows = pack[table]
    if (!rows || typeof rows !== "object" || Array.isArray(rows)) {
      issues.push(table + " is not a table")
      continue
    }
    for (const slot of Object.keys(rows)) {
      if (!pack.slots || !pack.slots[slot]) {
        issues.push(table + " names " + slot + ", which is not a slot")
        continue
      }
      if (typeof rows[slot] !== "string" || !rows[slot].trim()) {
        issues.push(table + "." + slot + " is empty")
      }
    }
  }
  const runPhrases = pack.run_phrases || {}
  if (typeof runPhrases !== "object" || Array.isArray(runPhrases)) {
    issues.push("run_phrases is not a table")
  } else {
    for (const slot of Object.keys(runPhrases)) {
      if (!pack.slots || !pack.slots[slot]) {
        issues.push("run_phrases names " + slot + ", which is not a slot")
        continue
      }
      const row = runPhrases[slot] || {}
      for (const key of ["single", "first", "last", "otherwise"]) {
        if (typeof row[key] !== "string" || !row[key].trim()) {
          issues.push("run_phrases." + slot + " has no " + key + " phrase")
        }
      }
      if (!Array.isArray(row.middle)) {
        issues.push("run_phrases." + slot + ".middle is not a list")
      } else {
        for (const phrase of row.middle) {
          if (typeof phrase !== "string" || !phrase.trim()) {
            issues.push("run_phrases." + slot + ".middle holds an empty phrase")
          }
        }
      }
    }
  }
  // Voice tuning, moved out of caption_lib.js (C43): the generic list held
  // `ashore`, `onboard`, `tender` and `ship`, four cruise words nothing in a
  // road trip's occasion titles would ever match.
  for (const key of ["distinctive_stop_words", "distinctive_generic_words"]) {
    const list = pack[key]
    if (!Array.isArray(list) || list.length === 0) {
      issues.push(key + " is missing or empty")
      continue
    }
    const seen = new Set()
    for (const word of list) {
      if (typeof word !== "string" || word !== word.toLowerCase().trim() || !word) {
        issues.push(key + " holds a word that is not a lowercase token")
        continue
      }
      if (seen.has(word)) issues.push(key + " lists " + word + " twice")
      seen.add(word)
    }
  }
  const providers = pack.providers || {}
  for (const name of Object.keys(providers)) {
    const provider = providers[name] || {}
    if (provider.license == null || provider.license === "") {
      issues.push("provider " + name + " missing license")
    }
  }
  const structural = validateAgainstSchema(pack, SCHEMA)
  for (const issue of structural.issues) issues.push(issue)
  const params = pack.model_params
  if (params && typeof params === "object" && !Array.isArray(params)) {
    if (typeof params.temperature !== "number" || !isFinite(params.temperature)) {
      issues.push("model_params.temperature is not a number")
    }
  }
  const uniqueness = pack.uniqueness
  if (uniqueness && typeof uniqueness === "object" && !Array.isArray(uniqueness)) {
    for (const key of ["word_jaccard_max", "char_jaccard_max"]) {
      const value = uniqueness[key]
      if (typeof value !== "number" || !isFinite(value)) {
        issues.push("uniqueness." + key + " is not a number")
      }
    }
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: [
    "prompt_version",
    "voice",
    "slots",
    "default_slot",
    "nameless_passage",
    "run_phrases",
    "slot_phrases",
    "banned_prefix_stems",
    "banned_anywhere_words",
    "distinctive_stop_words",
    "distinctive_generic_words",
    "max_words",
    "min_words",
    "max_chars",
    "target_words",
    "providers",
    "model_params",
    "uniqueness",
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
