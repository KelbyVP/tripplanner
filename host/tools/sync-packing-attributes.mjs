/**
 * Verify (and optionally rewrite) the packing-attribute pack JSON vs its JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-packing-attributes.mjs
 *   node host/tools/sync-packing-attributes.mjs --write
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
const PACK_VERSION = activePackVersion(
  path.join(root, "kit", "data", "packing_attributes", "packs")
)

const SCHEMA = loadPackSchema(path.join(root, "kit", "data", "packing_attributes"))

function plain(value) {
  return !!value && typeof value === "object" && !Array.isArray(value)
}

export function validatePack(pack) {
  const structural = validateAgainstSchema(pack, SCHEMA)
  if (!plain(pack)) return structural
  if (!Array.isArray(pack.layers) || pack.layers.length === 0) return structural
  if (!plain(pack.category_defaults)) return structural
  const issues = structural.issues.slice()
  const categories = Object.keys(pack.category_defaults)
  for (const name of categories) {
    const row = pack.category_defaults[name]
    if (!plain(row)) continue
    // A layer has to be one this pack declared. The schema can require the
    // field to be present; it cannot see the sibling `layers` list.
    if (pack.layers.indexOf(row.layer) < 0) {
      issues.push(
        "category " + name + " layer " + JSON.stringify(row.layer) + " is not a declared layer"
      )
    }
  }
  const codes = plain(pack.formality_map) ? pack.formality_map : null
  if (codes) {
    for (const code of Object.keys(codes)) {
      // formalityOfDressCode lowercases and trims before the lookup, so a
      // key that is not already in that form can never be reached.
      if (code !== code.trim().toLowerCase()) {
        issues.push("dress code " + JSON.stringify(code) + " is not trimmed and lowercase")
      }
    }
  }
  const layerOk = plain(pack.formality_layer_ok) ? pack.formality_layer_ok : null
  if (layerOk) {
    for (const level of Object.keys(layerOk)) {
      const allowed = layerOk[level]
      if (!Array.isArray(allowed)) continue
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
    "warmth_over_min",
    "hot_trip_high_c",
    "stage_c_max_iterations",
    "leave_out_warm_reason",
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
