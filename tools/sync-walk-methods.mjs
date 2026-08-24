/**
 * Verify (and optionally rewrite) the walk-method pack JSON vs its JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node tools/sync-walk-methods.mjs
 *   node tools/sync-walk-methods.mjs --write
 */
import path from "node:path"
import { fileURLToPath } from "node:url"
import { makeTwin, runTwinIfMain } from "./sync-pack-twin.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = path.join(__dirname, "..")
const PACK_VERSION = "2026.08.1"

const ROUNDING = { ceil: true }

function wholeMinutes(value) {
  return typeof value === "number" && isFinite(value) && value >= 0 && value % 1 === 0
}

function checkBound(issues, name, key, bound) {
  if (!bound || typeof bound !== "object") {
    issues.push("method " + name + " bounds." + key + " is missing")
    return
  }
  if (!wholeMinutes(bound.min) || !wholeMinutes(bound.max)) {
    issues.push("method " + name + " bounds." + key + " is not whole minutes")
    return
  }
  if (bound.min > bound.max) {
    issues.push("method " + name + " bounds." + key + " min is above max")
  }
}

export function validatePack(pack) {
  const issues = []
  if (!pack || typeof pack !== "object") {
    issues.push("missing pack")
    return { ok: false, issues }
  }
  if (!wholeMinutes(pack.prompt_version)) {
    issues.push("prompt_version is missing")
  }
  const methods = pack.methods
  if (!methods || typeof methods !== "object") {
    issues.push("methods table is missing")
  } else {
    for (const name of Object.keys(methods)) {
      const method = methods[name]
      if (!method || typeof method !== "object") {
        issues.push("method " + name + " is not an object")
        continue
      }
      // The question is what a provider is actually asked, so a template with
      // no place in it would ask the same question for every port.
      if (!method.question || String(method.question).indexOf("{port}") < 0) {
        issues.push("method " + name + " question does not name {port}")
      }
      if (!ROUNDING[method.rounding]) {
        issues.push("method " + name + " rounding must be ceil")
      }
      if (!method.bounds || typeof method.bounds !== "object") {
        issues.push("method " + name + " bounds are missing")
        continue
      }
      checkBound(issues, name, "walk_min", method.bounds.walk_min)
      checkBound(issues, name, "taxi_min", method.bounds.taxi_min)
    }
  }
  // The trip-wide padding the client hard-codes today. A pack that dropped it
  // would leave those two numbers hand-typed, which is the whole defect.
  const contingency = pack.contingency
  if (!contingency || typeof contingency !== "object") {
    issues.push("contingency is missing")
  } else if (!wholeMinutes(contingency.walk) || !wholeMinutes(contingency.taxi)) {
    issues.push("contingency needs whole walk and taxi minutes")
  }
  if (!wholeMinutes(pack.default_buffer_min)) {
    issues.push("default_buffer_min is not whole minutes")
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: ["prompt_version", "methods", "contingency", "default_buffer_min"],
  header: {
    brief: "Walk method pack twin (walk minutes as pipeline output).",
    dataRel: "data/walk_methods/packs/",
    tool: "tools/sync-walk-methods.mjs",
  },
  banner: "sync-walk-methods",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.WALK_METHODS_JSON ||
        path.join(root, "data", "walk_methods", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.WALK_METHODS_JS ||
        path.join(root, "pb", "pb_hooks", "walk_method_pack.js"),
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
