/**
 * Verify (and optionally rewrite) artwork style pack JSON vs JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-artwork-styles.mjs
 *   node host/tools/sync-artwork-styles.mjs --write
 */
import path from "node:path"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { makeTwin, runTwinIfMain } from "./sync-pack-twin.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = repoRoot()

export var LICENSE_ALLOWED = [
  "CreativeML-OpenRAIL-M",
  "OpenRAIL++-M",
  "Apache-2.0",
  "MIT",
  "CC-BY-4.0",
  "CC0-1.0",
]

export var FACT_PHRASE_MODES = ["value", "empty", "map", "wrap"]

export var REQUIRED_FACT_PHRASES = [
  "place_name",
  "country",
  "name",
  "label",
  "dress_code",
  "date",
  "kind",
  "exposure",
]

const requireHook = createRequire(import.meta.url)

export function validatePack(pack) {
  const issues = []
  if (!pack || typeof pack !== "object") {
    issues.push("missing pack")
    return { ok: false, issues }
  }
  const styles = pack.styles
  if (!styles || typeof styles !== "object" || Object.keys(styles).length < 1) {
    issues.push("styles table is empty")
  } else {
    for (const name of Object.keys(styles)) {
      const style = styles[name] || {}
      for (const key of ["medium", "palette", "line", "composition"]) {
        if (style[key] == null || style[key] === "") {
          issues.push("style " + name + " missing " + key)
        }
      }
    }
  }
  const roles = pack.roles || {}
  for (const name of Object.keys(roles)) {
    const role = roles[name] || {}
    if (!Array.isArray(role.render) || role.render.length < 2) {
      issues.push("role " + name + " missing render")
    }
    if (!Array.isArray(role.deliver) || role.deliver.length < 2) {
      issues.push("role " + name + " missing deliver")
    }
  }
  // Phase G / C43. The keys are SUBJECT kinds - day kinds and occasion kinds -
  // and the table is deliberately partial (an absent kind falls through to the
  // subject's own start time). What it may not do is name a kind no column can
  // hold, which is how a stale cruise word would survive a vocabulary change.
  const timeOfDay = pack.time_of_day
  if (!timeOfDay || typeof timeOfDay !== "object" || Array.isArray(timeOfDay)) {
    issues.push("time_of_day table is missing")
  } else {
    const vocabulary = requireHook(
      path.join(root, "host", "pb_hooks", "vocabulary_pack.js")
    )
    const kinds = vocabulary.day_kinds.concat(vocabulary.occasion_kinds)
    for (const kind of Object.keys(timeOfDay)) {
      if (kinds.indexOf(kind) < 0) {
        issues.push("time_of_day names " + kind + ", which is no subject kind")
      }
      if (typeof timeOfDay[kind] !== "string" || !timeOfDay[kind].trim()) {
        issues.push("time_of_day." + kind + " is empty")
      }
    }
  }
  const phrases = pack.fact_phrases
  if (!phrases || typeof phrases !== "object") {
    issues.push("fact_phrases table is missing")
  } else {
    for (const name of REQUIRED_FACT_PHRASES) {
      if (!phrases[name]) {
        issues.push("fact_phrases missing " + name)
        continue
      }
      const mode = phrases[name].mode
      if (FACT_PHRASE_MODES.indexOf(mode) < 0) {
        issues.push("fact_phrases " + name + " unknown mode " + (mode || "(missing)"))
      }
    }
    for (const name of Object.keys(phrases)) {
      const spec = phrases[name] || {}
      if (FACT_PHRASE_MODES.indexOf(spec.mode) < 0) {
        issues.push("fact_phrases " + name + " unknown mode " + (spec.mode || "(missing)"))
      }
    }
  }
  const providers = pack.providers || {}
  for (const name of Object.keys(providers)) {
    const provider = providers[name] || {}
    const license = provider.license
    if (license == null || license === "") {
      issues.push("provider " + name + " missing license")
      continue
    }
    if (/^<.*>$/.test(String(license))) {
      issues.push("provider " + name + " license looks like a placeholder")
      continue
    }
    if (LICENSE_ALLOWED.indexOf(String(license)) < 0) {
      issues.push("provider " + name + " license not allowed: " + license)
    }
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: [
    "prompt_version",
    "styles",
    "negative",
    "roles",
    "curated",
    "fact_phrases",
    "time_of_day",
    "providers",
  ],
  header: {
    brief: "Artwork style pack twin (Brief 08).",
    dataRel: "kit/data/artwork_styles/packs/",
    tool: "host/tools/sync-artwork-styles.mjs",
  },
  banner: "sync-artwork-styles",
  validatePack,
  LICENSE_ALLOWED,
  paths() {
    const require = createRequire(import.meta.url)
    const { ACTIVE_ARTWORK_PACK_VERSION } = require(
      path.join(root, "host", "pb_hooks", "artwork_prompt_lib.js")
    )
    return {
      jsonPath:
        process.env.ARTWORK_PACK_JSON ||
        path.join(root, "kit", "data",
          "artwork_styles",
          "packs",
          ACTIVE_ARTWORK_PACK_VERSION + ".json"
        ),
      jsPath:
        process.env.ARTWORK_PACK_JS ||
        path.join(root, "host", "pb_hooks", "artwork_style_pack.js"),
      packVersion: ACTIVE_ARTWORK_PACK_VERSION,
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
