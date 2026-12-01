/**
 * Verify (and optionally rewrite) the port-climate pack JSON vs its JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Halifax's band has to match packing_climate for 2026-09-28. That date is
 * the Halifax call, and the packing pack says 8 to 15 C. The advisory table
 * used to say 5 to 12 C.
 *
 * Usage:
 *   node host/tools/sync-port-climate.mjs
 *   node host/tools/sync-port-climate.mjs --write
 */
import fs from "node:fs"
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
const PACK_VERSION = activePackVersion(path.join(root, "kit", "data", "port_climate", "packs"))
const SCHEMA = loadPackSchema(path.join(root, "kit", "data", "port_climate"))
const HALIFAX_DATE = "2026-09-28"

function packingBandForHalifax() {
  const file = path.join(root, "kit", "data", "packing_climate", "packs", "2026.08.1.json")
  const pack = JSON.parse(fs.readFileSync(file, "utf8"))
  return (pack.by_date && pack.by_date[HALIFAX_DATE]) || null
}

export function validatePack(pack) {
  const structural = validateAgainstSchema(pack, SCHEMA)
  if (!structural.ok || !pack || !Array.isArray(pack.ports)) return structural
  const issues = structural.issues.slice()
  const seen = {}
  for (const port of pack.ports) {
    if (!port || typeof port !== "object") continue
    const name = port.port_name
    if (typeof name === "string" && name) {
      if (seen[name]) issues.push("port " + name + " is listed twice")
      seen[name] = true
    }
    if (
      typeof port.temp_min_c === "number" &&
      typeof port.temp_max_c === "number" &&
      port.temp_min_c > port.temp_max_c
    ) {
      issues.push("port " + name + " has temp_min_c above temp_max_c")
    }
  }
  const day = packingBandForHalifax()
  const halifax = pack.ports.find((port) => port && port.port_name === "Halifax")
  if (!day) {
    issues.push("packing climate has no band for " + HALIFAX_DATE)
  } else if (!halifax) {
    issues.push("Halifax is missing")
  } else if (halifax.temp_min_c !== day.t_low_c || halifax.temp_max_c !== day.t_high_c) {
    issues.push(
      "Halifax " +
        halifax.temp_min_c +
        ".." +
        halifax.temp_max_c +
        " does not match packing climate " +
        HALIFAX_DATE +
        " " +
        day.t_low_c +
        ".." +
        day.t_high_c
    )
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: ["note", "default", "layering_rules", "ports"],
  header: {
    brief: "Port climate advisory pack twin (modularity ticket 21).",
    dataRel: "kit/data/port_climate/packs/",
    tool: "host/tools/sync-port-climate.mjs",
  },
  banner: "sync-port-climate",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.PORT_CLIMATE_JSON ||
        path.join(root, "kit", "data", "port_climate", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.PORT_CLIMATE_JS || path.join(root, "host", "pb_hooks", "port_climate_pack.js"),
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
