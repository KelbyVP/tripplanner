/**
 * Verify (and optionally rewrite) the packing-attribute pack JSON vs its JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-packing-attributes.mjs
 *   node host/tools/sync-packing-attributes.mjs --write
 */
import path from "node:path"
import { activePackVersion, makeTwin, runTwinIfMain } from "./sync-pack-twin.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const root = repoRoot()
const PACK_VERSION = activePackVersion(
  path.join(root, "kit", "data", "packing_attributes", "packs")
)

function wholeAtLeast(value, floor) {
  return typeof value === "number" && isFinite(value) && value % 1 === 0 && value >= floor
}

export function validatePack(pack) {
  const issues = []
  if (!pack || typeof pack !== "object") {
    issues.push("missing pack")
    return { ok: false, issues }
  }
  const layers = pack.layers
  if (!Array.isArray(layers) || layers.length === 0) {
    issues.push("layers is missing or empty")
    return { ok: false, issues }
  }
  const defaults = pack.category_defaults
  if (!defaults || typeof defaults !== "object") {
    issues.push("category_defaults is missing")
    return { ok: false, issues }
  }
  const categories = Object.keys(defaults)
  if (categories.length === 0) issues.push("category_defaults is empty")
  for (const name of categories) {
    const row = defaults[name]
    if (!row || typeof row !== "object") {
      issues.push("category " + name + " is not an object")
      continue
    }
    // Formality 0 is legal and load-bearing - underwear and sleep carry it -
    // so the floor is 0, not 1, and an absent key is not the same as 0.
    if (!wholeAtLeast(row.formality, 0)) {
      issues.push("category " + name + " formality is not a whole number of at least 0")
    }
    if (!wholeAtLeast(row.warmth, 0)) {
      issues.push("category " + name + " warmth is not a whole number of at least 0")
    }
    if (layers.indexOf(row.layer) < 0) {
      issues.push("category " + name + " layer " + JSON.stringify(row.layer) + " is not a declared layer")
    }
  }

  const map = pack.formality_map
  if (!map || typeof map !== "object") {
    issues.push("formality_map is missing")
  } else {
    const codes = Object.keys(map)
    if (codes.length === 0) issues.push("formality_map is empty")
    for (const code of codes) {
      if (!wholeAtLeast(map[code], 1)) {
        issues.push("dress code " + code + " maps to something that is not a formality")
      }
      if (code !== code.trim().toLowerCase()) {
        // formalityOfDressCode lowercases and trims before the lookup, so a
        // key that is not already in that form can never be reached.
        issues.push("dress code " + JSON.stringify(code) + " is not trimmed and lowercase")
      }
    }
  }

  const layerOk = pack.formality_layer_ok
  if (!layerOk || typeof layerOk !== "object") {
    issues.push("formality_layer_ok is missing")
  } else {
    const levels = Object.keys(layerOk)
    if (levels.indexOf("1") < 0) {
      // packing_covers falls back to level 1 for any need it cannot resolve.
      issues.push("formality_layer_ok has no level 1, which is the fallback")
    }
    for (const level of levels) {
      if (!/^[0-9]+$/.test(level)) {
        issues.push("formality_layer_ok level " + level + " is not a number")
      }
      const allowed = layerOk[level]
      if (!Array.isArray(allowed) || allowed.length === 0) {
        issues.push("formality_layer_ok level " + level + " lists no categories")
        continue
      }
      for (const name of allowed) {
        if (categories.indexOf(name) < 0) {
          issues.push(
            "formality_layer_ok level " + level + " allows " + name +
            ", which category_defaults does not declare"
          )
        }
      }
    }
  }

  // TDD step 2b.7 (gap C36): quota_lib refuses any name this list does not
  // carry, so an undeclared variable is a 400 rather than a silent zero - and
  // a variable with no stated meaning is a number nobody can check.
  const variables = pack.quota_variables
  if (!Array.isArray(variables) || variables.length === 0) {
    issues.push("quota_variables is missing or empty")
  } else {
    const seen = new Set()
    for (const row of variables) {
      const id = row && row.id
      if (!id || !/^[a-z][a-z0-9_]*$/.test(id)) {
        issues.push("quota variable " + JSON.stringify(id) + " is not a legal name")
        continue
      }
      if (seen.has(id)) issues.push("quota variable " + id + " appears twice")
      seen.add(id)
      if (!row.why || String(row.why).length < 20) {
        issues.push("quota variable " + id + " has no real why")
      }
    }
  }

  if (!wholeAtLeast(pack.default_dress_formality, 1)) {
    issues.push("default_dress_formality is missing")
  }
  if (!wholeAtLeast(pack.default_item_formality, 1)) {
    issues.push("default_item_formality is missing")
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: [
    "observed_on",
    "note",
    "default_dress_formality",
    "default_item_formality",
    "layers",
    "formality_layer_ok",
    "formality_map",
    "category_defaults",
    "quota_variables",
  ],
  header: {
    brief: "Packing attribute pack twin (TDD step 2b.6, gap S27).",
    dataRel: "kit/data/packing_attributes/packs/",
    tool: "host/tools/sync-packing-attributes.mjs",
  },
  banner: "sync-packing-attributes",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.PACKING_ATTRIBUTES_JSON ||
        path.join(
          root, "kit", "data", "packing_attributes", "packs", PACK_VERSION + ".json"
        ),
      jsPath:
        process.env.PACKING_ATTRIBUTES_JS ||
        path.join(root, "host", "pb_hooks", "packing_attributes_pack.js"),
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
