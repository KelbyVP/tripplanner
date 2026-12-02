/**
 * Verify (and optionally rewrite) entry pack JSON vs JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-entry-pack.mjs
 *   node host/tools/sync-entry-pack.mjs --write
 *
 * Optional env overrides for tests:
 *   ENTRY_PACK_JSON, ENTRY_PACK_JS
 */
import path from "node:path"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { loadPackSchema, makeTwin, runTwinIfMain, validateAgainstSchema } from "./sync-pack-twin.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = repoRoot()

/**
 * The pack owns its own vocabulary now (TDD step 2b.5, gap S34).
 *
 * `COUNTRY_TO_REGIME`, `resolveDeadline`'s five mode names and
 * `isPassportKind`'s three check kinds used to be code tables the pack had to
 * agree with, and only the country half had a check at all. The pack declares
 * all three, and this validator holds BOTH sides: a check may not name a mode
 * or a kind the pack does not declare, and a declared mode must have a
 * resolver in `entry_rules_lib.DEADLINE_RESOLVERS`.
 */
const SCHEMA = loadPackSchema(path.join(root, "kit", "data", "entry_rules"))

export function validatePack(pack) {
  if (!pack || typeof pack !== "object") return validateAgainstSchema(pack, SCHEMA)
  const issues = []
  for (const key of [
    "deadline_modes",
    "check_kinds",
    "passport_check_kinds",
    "emit_conditions",
  ]) {
    if (!Array.isArray(pack[key]) || pack[key].length === 0) {
      issues.push(key + " is missing or empty")
    }
  }
  if (!Array.isArray(pack.regimes) || pack.regimes.length === 0) {
    issues.push("regimes is missing or empty")
    return { ok: issues.length === 0, issues }
  }
  const modes = pack.deadline_modes || []
  const kinds = pack.check_kinds || []
  for (const kind of pack.passport_check_kinds || []) {
    if (kinds.indexOf(kind) < 0) {
      issues.push("passport_check_kinds names " + kind + ", which is not a check_kind")
    }
  }
  const lib = entryLib()
  bothWays(issues, "deadline_mode", modes, Object.keys(lib.DEADLINE_RESOLVERS), "resolver")
  bothWays(
    issues,
    "emit_condition",
    pack.emit_conditions || [],
    Object.keys(lib.EMIT_CONDITIONS),
    "predicate"
  )
  // One country, one regime. Two rows claiming it would make which regime a
  // day falls under an accident of pack order.
  const claimedBy = new Map()
  for (const regime of pack.regimes) {
    const matches = regime.match_countries
    if (!Array.isArray(matches) || matches.length === 0) {
      issues.push("regime " + regime.id + " names no match_countries")
      continue
    }
    for (const country of matches) {
      const key = String(country).toLowerCase()
      if (claimedBy.has(key) && claimedBy.get(key) !== regime.id) {
        issues.push(
          country + " is claimed by " + claimedBy.get(key) + " and " + regime.id
        )
      }
      claimedBy.set(key, regime.id)
    }
  }
  const allChecks = []
  for (const regime of pack.regimes) {
    for (const check of regime.checks || []) allChecks.push([regime.id, check])
  }
  for (const check of pack.trip_meta_checks || []) allChecks.push(["trip_meta", check])
  for (const [where, check] of allChecks) {
    const at = where + "." + (check.id || "(no id)")
    if (check.deadline_mode && modes.indexOf(check.deadline_mode) < 0) {
      issues.push(at + " deadline_mode " + check.deadline_mode + " is not declared")
    }
    if (check.kind && kinds.indexOf(check.kind) < 0) {
      issues.push(at + " kind " + check.kind + " is not declared")
    }
    if (check.emit_when && (pack.emit_conditions || []).indexOf(check.emit_when) < 0) {
      issues.push(at + " emit_when " + check.emit_when + " is not declared")
    }
  }
  return { ok: issues.length === 0, issues }
}

function entryLib() {
  const require = createRequire(import.meta.url)
  return require(path.join(root, "host", "pb_hooks", "entry", "entry_rules_lib.js"))
}

/**
 * A declared name with no implementation, or an implementation the pack never
 * declares, are both drift - and only checking one direction is how a code
 * table and a pack part company without anything going red.
 */
function bothWays(issues, label, declared, implemented, noun) {
  for (const name of declared) {
    if (implemented.indexOf(name) < 0) {
      issues.push(label + " " + name + " has no " + noun + " in entry_rules_lib")
    }
  }
  for (const name of implemented) {
    if (declared.indexOf(name) < 0) {
      issues.push(
        "entry_rules_lib holds a " + noun + " for " + label + " " + name +
        ", which the pack does not declare"
      )
    }
  }
}

const twin = makeTwin({
  hashKeys: [
    "observed_on",
    "disclaimer",
    "deadline_modes",
    "check_kinds",
    "passport_check_kinds",
    "non_regime_countries",
    "prepare_display",
    "sources",
    "regimes",
    "trip_meta_checks",
  ],
  validatePack,
  header: {
    brief: "Entry rules pack twin (Brief 03 PR1).",
    dataRel: "kit/data/entry_rules/packs/",
    tool: "host/tools/sync-entry-pack.mjs",
  },
  banner: "sync-entry-pack",
  paths() {
    const require = createRequire(import.meta.url)
    const { ACTIVE_PACK_VERSION } = require(
      path.join(root, "host", "pb_hooks", "entry", "entry_rules_lib.js")
    )
    return {
      jsonPath:
        process.env.ENTRY_PACK_JSON ||
        path.join(root, "kit", "data",
          "entry_rules",
          "packs",
          ACTIVE_PACK_VERSION + ".json"
        ),
      jsPath:
        process.env.ENTRY_PACK_JS ||
        path.join(root, "host", "pb_hooks", "entry_rules_pack.js"),
      packVersion: ACTIVE_PACK_VERSION,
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

runTwinIfMain(import.meta.url, twin)
