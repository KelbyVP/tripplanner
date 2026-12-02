/**
 * Verify (and optionally rewrite) the walk-method pack JSON vs its JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-walk-methods.mjs
 *   node host/tools/sync-walk-methods.mjs --write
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

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = repoRoot()
const PACK_VERSION = activePackVersion(
  path.join(root, "kit", "data", "walk_methods", "packs")
)

const ROUNDING = { ceil: true }

/** The confidence levels a berth row may claim. Anything else is a typo. */
const CONFIDENCE = { high: true, medium: true, low: true }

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

/** A positive, finite number. Speeds and factors that are neither derive nothing. */
function positiveNumber(value) {
  return typeof value === "number" && isFinite(value) && value > 0
}

function checkCoordinate(issues, name, row, key, limit) {
  const value = row[key]
  if (typeof value !== "number" || !isFinite(value)) {
    issues.push("berth " + name + " " + key + " is not a number")
    return
  }
  if (value < -limit || value > limit) {
    issues.push("berth " + name + " " + key + " is outside +/-" + limit)
  }
}

/**
 * The coordinates the deterministic method derives from.
 *
 * Keyed on the seed's verbatim `country` and `place_name`, because that is what
 * the walk row carries and the derivation matches both halves exactly. A
 * duplicate key is refused rather than resolved: two rows for one port means
 * two answers, and picking the first would make which one wins an accident of
 * file order.
 */
function checkBerths(issues, berths) {
  const ports = berths && berths.ports
  if (!Array.isArray(ports) || ports.length < 1) {
    issues.push("berths.ports is missing or empty, and a deterministic method needs it")
    return
  }
  const seen = {}
  for (let i = 0; i < ports.length; i++) {
    const row = ports[i]
    if (!row || typeof row !== "object") {
      issues.push("berths.ports[" + i + "] is not an object")
      continue
    }
    const name = String(row.place_name) + ", " + String(row.country)
    for (const key of ["country", "place_name", "berth_label", "centre_label"]) {
      if (!row[key] || typeof row[key] !== "string") {
        issues.push("berth " + name + " " + key + " is missing")
      }
    }
    checkCoordinate(issues, name, row, "berth_lat", 90)
    checkCoordinate(issues, name, row, "berth_lon", 180)
    checkCoordinate(issues, name, row, "centre_lat", 90)
    checkCoordinate(issues, name, row, "centre_lon", 180)
    // The tender declaration is REQUIRED, not optional. deriveWalk reads
    // `row.tender` and an absent key is falsy, so an unmarked anchorage would
    // derive as a docked pier: pure walking geometry, a basis that reads
    // clean, and the 20-40 minutes in a tender queue counted nowhere. The
    // fail-closed guarantee the method promises has to rest on this gate, not
    // on a curator remembering to add a key.
    if (typeof row.tender !== "boolean") {
      issues.push("berth " + name + " does not declare tender true or false")
    }
    // `confidence` is not decoration either: the derivation appends it to the
    // basis, which is the one field the review CLI prints, so a row without
    // one would silently drop the signal the reviewer is meant to weigh.
    if (CONFIDENCE[row.confidence] !== true) {
      issues.push("berth " + name + " confidence must be high, medium or low")
    }
    const key = row.country + "|" + row.place_name
    if (seen[key]) issues.push("berth " + name + " appears twice")
    seen[key] = true
  }
}

/**
 * The constants a deterministic method derives with.
 *
 * Every one of them is here rather than in host/tools/walk-providers/geodesic.mjs on
 * purpose: a number inside a provider body is a number nobody reviewed, and the
 * whole reason walk minutes stopped being hand-estimated is that a reviewer can
 * read what produced them. A typo in walk_speed_kmh has to fail the gate, not
 * ship a wrong minute count that reads fine.
 */
function checkConstants(issues, name, constants) {
  for (const key of [
    "earth_radius_km",
    "walk_speed_kmh",
    "route_factor",
    "taxi_speed_kmh",
  ]) {
    if (!positiveNumber(constants[key])) {
      issues.push("method " + name + " constants." + key + " is not a positive number")
    }
  }
  // The rank overhead may be zero - a rank with cars waiting is not a
  // contradiction - but it is whole minutes, like every other minute count.
  if (!wholeMinutes(constants.taxi_overhead_min)) {
    issues.push("method " + name + " constants.taxi_overhead_min is not whole minutes")
  }
  // The precision the derivation CARRIES, not a display setting: the great
  // circle is rounded to this many places before the route distance and the
  // minutes come off it, so the basis sentence prints the numbers the
  // arithmetic actually used. Zero places would round a 600 m walk to 1 km and
  // six would print a sentence no reviewer can redo in their head, so it is a
  // whole number between 1 and 4.
  const places = constants.km_decimals
  if (!wholeMinutes(places) || places < 1 || places > 4) {
    issues.push("method " + name + " constants.km_decimals is not a whole number of 1 to 4")
  }
  // The tender decision is DATA. A tender port is either derived plus a
  // curated allowance or excluded with a named error, and which one it is is
  // the pack's call, never the provider's.
  const policy = constants.tender_policy
  if (policy !== "exclude" && policy !== "allowance") {
    issues.push(
      "method " + name + " constants.tender_policy must be exclude or allowance"
    )
  } else if (
    policy === "allowance" &&
    !(wholeMinutes(constants.tender_allowance_min) && constants.tender_allowance_min >= 1)
  ) {
    // At least one minute. Zero would validate, derive a tender port, and
    // print a basis word for word identical to a docked pier's - a crossing
    // counted as taking no time at all, which is never true and which no
    // reviewer reading the basis could see.
    issues.push(
      "method " + name + " constants.tender_allowance_min is not whole minutes of at least 1"
    )
  }
}

/**
 * Terms two methods must define with one shared sentence.
 *
 * A pack holds an ASKED method and a DERIVED one so their answers can be
 * compared - a second opinion is only a second opinion if both are answering
 * the same question. So a term that decides what is being measured is stated
 * once, word for word, or the two methods are measuring different things and
 * nothing downstream can tell.
 *
 * "town centre means" is here because it already failed. The deterministic
 * method's line had been reworded to "the named civic square or street corner
 * in the berths table", which does not constrain the table - it describes it,
 * so no coordinate can ever contradict it. Three centres shipped as landmark
 * squares under that wording (Halifax, Madeira, Palma), each inflating its
 * walk by 4 to 9 minutes, and the 2026-08-24 audit found them by holding the
 * table to the ASKED method's sentence instead. A prose instruction not to
 * reword it is what was in place when it was reworded.
 */
const SHARED_TERMS = ["town centre means"]

function checkSharedTerms(issues, methods) {
  for (const term of SHARED_TERMS) {
    const firstMethodOf = new Map()
    for (const name of Object.keys(methods)) {
      const method = methods[name]
      const lines = method && Array.isArray(method.assumptions) ? method.assumptions : []
      for (const line of lines) {
        const text = String(line).trim()
        if (text.indexOf(term) < 0) continue
        if (!firstMethodOf.has(text)) firstMethodOf.set(text, name)
      }
    }
    if (firstMethodOf.size > 1) {
      issues.push(
        'methods ' +
          [...firstMethodOf.values()].join(" and ") +
          ' state "' +
          term +
          '" ' +
          firstMethodOf.size +
          " different ways; they answer the same question, so the sentence is shared or one of them is measuring something else"
      )
    }
  }
}

const SCHEMA = loadPackSchema(path.join(root, "kit", "data", "walk_methods"))

export function validatePack(pack) {
  if (!pack || typeof pack !== "object") return validateAgainstSchema(pack, SCHEMA)
  const issues = []
  if (!wholeMinutes(pack.prompt_version)) {
    issues.push("prompt_version is missing")
  }
  const methods = pack.methods
  let needsBerths = false
  if (!methods || typeof methods !== "object") {
    issues.push("methods table is missing")
  } else {
    for (const name of Object.keys(methods)) {
      const method = methods[name]
      if (!method || typeof method !== "object") {
        issues.push("method " + name + " is not an object")
        continue
      }
      // A method is either ASKED or DERIVED. An asked method's question is a
      // template with no place in it would ask the same question for every
      // port; a derived one has no question at all and carries the constants
      // it derives with instead.
      if (method.constants && typeof method.constants === "object") {
        needsBerths = true
        checkConstants(issues, name, method.constants)
      } else if (!method.question || String(method.question).indexOf("{port}") < 0) {
        issues.push("method " + name + " has neither a question naming {port} nor constants")
      }
      // The floor a basis has to clear to be a derivation a reviewer can act
      // on. minutesPresent falls back to one character when this is absent,
      // which would pass a basis of "x".
      if (!wholeMinutes(method.basis_min_chars) || method.basis_min_chars < 1) {
        issues.push("method " + name + " basis_min_chars is missing")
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
    checkSharedTerms(issues, methods)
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
  if (needsBerths) checkBerths(issues, pack.berths)
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  // `berths` is hashed like every other top-level key. contentHash reads ONLY
  // the keys named here, so an unlisted key is one a hand-edited twin could
  // change with the gate still green.
  hashKeys: ["prompt_version", "methods", "berths", "contingency", "default_buffer_min"],
  header: {
    brief: "Walk method pack twin (walk minutes as pipeline output).",
    dataRel: "kit/data/walk_methods/packs/",
    tool: "host/tools/sync-walk-methods.mjs",
  },
  banner: "sync-walk-methods",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.WALK_METHODS_JSON ||
        path.join(root, "kit", "data", "walk_methods", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.WALK_METHODS_JS ||
        path.join(root, "host", "pb_hooks", "walk_method_pack.js"),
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
