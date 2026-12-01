/**
 * Verify (and optionally rewrite) the currency-rates pack JSON vs its JS twin.
 *
 * Usage:
 *   node host/tools/sync-currency-rates.mjs
 *   node host/tools/sync-currency-rates.mjs --write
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
const PACK_VERSION = activePackVersion(path.join(root, "kit", "data", "currency_rates", "packs"))
const SCHEMA = loadPackSchema(path.join(root, "kit", "data", "currency_rates"))

function positive(value) {
  return typeof value === "number" && isFinite(value) && value > 0
}

export function validatePack(pack) {
  const structural = validateAgainstSchema(pack, SCHEMA)
  if (!structural.ok || !pack || typeof pack !== "object") return structural
  const issues = structural.issues.slice()
  const quotes = pack.quotes || {}
  const symbols = pack.symbols || {}
  for (const code of Object.keys(quotes)) {
    const quote = quotes[code]
    if (!quote || typeof quote !== "object" || Array.isArray(quote)) {
      issues.push("quote " + code + " is not an object")
      continue
    }
    const hasUsd = positive(quote.usd_per_unit)
    const hasPer = positive(quote.per_usd)
    if (hasUsd === hasPer) {
      issues.push("quote " + code + " needs one positive usd_per_unit or per_usd")
    }
    if (typeof symbols[code] !== "string" || !symbols[code]) {
      issues.push("symbol for " + code + " is missing")
    }
  }
  const tipping = pack.tipping || {}
  for (const code of Object.keys(tipping)) {
    if (!quotes[code]) issues.push("tipping " + code + " has no quote")
    const rules = tipping[code]
    if (!rules || typeof rules !== "object") continue
    for (const category of Object.keys(rules)) {
      const rule = rules[category]
      if (!rule || (rule.mode !== "percent" && rule.mode !== "round_up")) {
        issues.push("tipping " + code + " " + category + " has no mode")
        continue
      }
      if (rule.mode === "percent" && !positive(rule.percent)) {
        issues.push("tipping " + code + " " + category + " percent is not positive")
      }
      if (typeof rule.etiquette !== "string" || !rule.etiquette.trim()) {
        issues.push("tipping " + code + " " + category + " has no etiquette")
      }
    }
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: ["observed_on", "symbols", "quotes", "tipping"],
  header: {
    brief: "Currency rate pack twin (modularity ticket 22).",
    dataRel: "kit/data/currency_rates/packs/",
    tool: "host/tools/sync-currency-rates.mjs",
  },
  banner: "sync-currency-rates",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.CURRENCY_RATES_JSON ||
        path.join(root, "kit", "data", "currency_rates", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.CURRENCY_RATES_JS ||
        path.join(root, "host", "pb_hooks", "currency_rates_pack.js"),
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
