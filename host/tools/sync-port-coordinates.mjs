/**
 * Verify (and optionally rewrite) the port-coordinates pack JSON vs its JS twin.
 *
 * The nine walk-method berths must match this pack's lat/lon to 4 decimals.
 * New York and Barcelona are voyage ports the walk table leaves out on purpose.
 *
 * Usage:
 *   node host/tools/sync-port-coordinates.mjs
 *   node host/tools/sync-port-coordinates.mjs --write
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
const PACK_VERSION = activePackVersion(path.join(root, "kit", "data", "port_coordinates", "packs"))
const SCHEMA = loadPackSchema(path.join(root, "kit", "data", "port_coordinates"))
const REQUIRED = [
  "New York",
  "Halifax",
  "Sydney NS",
  "Ponta Delgada",
  "Madeira",
  "Gibraltar",
  "Motril",
  "Melilla",
  "Ibiza",
  "Palma de Mallorca",
  "Barcelona",
]

function walkBerths() {
  const file = path.join(root, "kit", "data", "walk_methods", "packs", "2026.08.1.json")
  const pack = JSON.parse(fs.readFileSync(file, "utf8"))
  return (pack.berths && pack.berths.ports) || []
}

function finite(value) {
  return typeof value === "number" && isFinite(value)
}

function sameFour(a, b) {
  return finite(a) && finite(b) && a.toFixed(4) === b.toFixed(4)
}

export function validatePack(pack) {
  const structural = validateAgainstSchema(pack, SCHEMA)
  if (!structural.ok || !pack || !Array.isArray(pack.ports)) return structural
  const issues = structural.issues.slice()
  const seen = {}
  for (const port of pack.ports) {
    const name = port && port.port_name
    if (seen[name]) issues.push(name + " is listed twice")
    seen[name] = true
    if (!finite(port.lat) || port.lat < -90 || port.lat > 90) {
      issues.push(name + " lat is out of range")
    }
    if (!finite(port.lon) || port.lon < -180 || port.lon > 180) {
      issues.push(name + " lon is out of range")
    }
  }
  for (const name of REQUIRED) {
    if (!seen[name]) issues.push(name + " is missing")
  }
  const byName = {}
  for (const port of pack.ports) byName[port.port_name] = port
  for (const berth of walkBerths()) {
    const row = byName[berth.place_name]
    if (!row) {
      issues.push(berth.place_name + " walk berth has no coordinate row")
      continue
    }
    if (!sameFour(row.lat, berth.berth_lat) || !sameFour(row.lon, berth.berth_lon)) {
      issues.push(
        berth.place_name +
          " " +
          row.lat +
          "," +
          row.lon +
          " does not match walk berth " +
          berth.berth_lat +
          "," +
          berth.berth_lon +
          " to 4 decimals"
      )
    }
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: ["observed_on", "fallback", "ports"],
  header: {
    brief: "Port coordinate pack twin (modularity ticket 24).",
    dataRel: "kit/data/port_coordinates/packs/",
    tool: "host/tools/sync-port-coordinates.mjs",
  },
  banner: "sync-port-coordinates",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.PORT_COORDINATES_JSON ||
        path.join(root, "kit", "data", "port_coordinates", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.PORT_COORDINATES_JS ||
        path.join(root, "host", "pb_hooks", "port_coordinates_pack.js"),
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
