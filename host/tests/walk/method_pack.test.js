/**
 * Seam: walk-method pack JSON -> JS twin.
 *
 * The method pack is the curated half of a walk row: the question a provider is
 * asked, the walking-speed assumption behind the answer, the rounding rule, the
 * plausibility bounds a reviewer is holding the answer to, and the trip-wide
 * contingency and buffer minutes the exporter copies onto
 * client/assets/leaveby/walk_manifest.json. `pack_version` becomes
 * `method_version` on every row, so the padding numbers are pipeline output too.
 *
 * JSON is the source of truth; the JS twin under pb_hooks is generated.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { writeFileSync, rmSync, existsSync, mkdtempSync, readFileSync } from "node:fs"
import { join, dirname } from "node:path"
import { tmpdir } from "node:os"
import { fileURLToPath } from "node:url"
import { spawnSync } from "node:child_process"
import { createRequire } from "node:module"

import { repoRoot } from "../support/repo-root.js"
import {
  stableStringify,
  contentHash,
  comparePacks,
  validatePack,
  defaultPaths,
  loadJsonPack,
  loadJsPack,
  writeJsTwin,
  HASH_KEYS,
} from "../../tools/sync-walk-methods.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()

/** The deterministic method and the one berth row it can reach. */
function geoMethod(constants = {}) {
  return {
    label: "cruise berth to town centre, by great-circle geometry",
    kind: "deterministic",
    constants: {
      earth_radius_km: 6371.0088,
      walk_speed_kmh: 4.5,
      route_factor: 1.3,
      taxi_speed_kmh: 25,
      taxi_overhead_min: 4,
      tender_policy: "exclude",
      km_decimals: 2,
      ...constants,
    },
    rounding: "ceil",
    bounds: { walk_min: { min: 0, max: 120 }, taxi_min: { min: 0, max: 60 } },
    basis_min_chars: 12,
  }
}

function berthRow(extra = {}) {
  return {
    country: "Canada",
    place_name: "Halifax",
    berth_label: "Pier 22, Halifax Seaport",
    berth_lat: 44.6379,
    berth_lon: -63.5646,
    centre_label: "Grand Parade",
    centre_lat: 44.6482,
    centre_lon: -63.575,
    km: 1.41,
    confidence: "high",
    // Declared, not omitted. An absent key would derive as a docked pier.
    tender: false,
    ...extra,
  }
}

/** A pack whose method is deterministic, so the berth table is required. */
function geoPack(overrides = {}) {
  return validPack({
    methods: { "pier-to-centre-geo-2026.08": geoMethod(overrides.constants) },
    berths: overrides.berths === undefined ? { ports: [berthRow()] } : overrides.berths,
  })
}

function validPack(overrides = {}) {
  return {
    pack_version: "2026.08.1",
    prompt_version: 1,
    methods: {
      "pier-to-centre-2026.08": {
        label: "cruise berth to town centre",
        question: "At the cruise port of {port}, {country}: how many minutes?",
        assumptions: ["an unhurried adult walking pace of 4.5 km/h"],
        rounding: "ceil",
        bounds: {
          walk_min: { min: 0, max: 120 },
          taxi_min: { min: 0, max: 60 },
        },
        basis_min_chars: 12,
      },
    },
    contingency: { walk: 0, taxi: 5 },
    default_buffer_min: 15,
    ...overrides,
  }
}

describe("walk method pack twin", () => {
  it("JSON and JS twin match (expected)", () => {
    const { jsonPath, jsPath } = defaultPaths()
    const jsonPack = loadJsonPack(jsonPath)
    const jsPack = loadJsPack(jsPath)
    const result = comparePacks(jsonPack, jsPack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
    assert.equal(jsonPack.pack_version, "2026.08.1")
    assert.equal(contentHash(jsonPack).length, 64)
    assert.equal(stableStringify({ b: 1, a: 2 }), '{"a":2,"b":1}')
  })

  it("the shipped pack carries the padding the client hard-codes today (expected)", () => {
    const pack = require(join(root, "host/pb_hooks/walk_method_pack.js"))
    assert.deepEqual(pack.contingency, { walk: 0, taxi: 5 })
    assert.equal(pack.default_buffer_min, 15)
    const method = pack.methods["pier-to-centre-2026.08"]
    assert.ok(method, "the pack has no pier-to-centre method")
    assert.match(method.question, /\{port\}/)
    assert.match(method.question, /\{country\}/)
    assert.equal(method.rounding, "ceil")
    assert.deepEqual(method.bounds.walk_min, { min: 0, max: 120 })
    assert.deepEqual(method.bounds.taxi_min, { min: 0, max: 60 })
    // The exported manifest carries the same padding, because the exporter
    // copies it off this pack rather than restating it - so the client and the
    // server are one pair of numbers, not two hand-typed ones.
    const shipped = JSON.parse(
      readFileSync(join(root, "client/assets/leaveby/walk_manifest.json"), "utf8")
    )
    assert.deepEqual(shipped.contingency, pack.contingency)
    assert.equal(shipped.default_buffer_min, pack.default_buffer_min)
    // And it is pipeline output now: the hand-estimated placeholder is deleted,
    // so a file claiming "placeholder" here would be one that came back.
    assert.equal(shipped.source, "pipeline")
  })

  it("sync-walk-methods exits 0 on a matching twin (expected)", () => {
    const r = spawnSync(process.execPath, [join(root, "host/tools/sync-walk-methods.mjs")], {
      encoding: "utf8",
    })
    assert.equal(r.status, 0, r.stderr || r.stdout)
    assert.match(r.stdout, /OK sync-walk-methods/)
  })

  it("--write regenerates a twin that then matches, byte for byte (boundary)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-walk-methods-"))
    try {
      const jsonPath = join(dir, "pack.json")
      const jsPath = join(dir, "twin.js")
      const pack = validPack()
      writeFileSync(jsonPath, JSON.stringify(pack, null, 2))
      writeJsTwin(pack, jsPath)
      const first = readFileSync(jsPath, "utf8")
      const result = comparePacks(pack, loadJsPack(jsPath))
      assert.equal(result.ok, true, result.issues && result.issues.join("; "))
      writeJsTwin(pack, jsPath)
      assert.equal(readFileSync(jsPath, "utf8"), first)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("a hand-edited twin fails with a named diff (edge)", () => {
    const a = validPack()
    const drifted = validPack({
      methods: {
        "pier-to-centre-2026.08": {
          ...validPack().methods["pier-to-centre-2026.08"],
          rounding: "floor",
        },
      },
    })
    const result = comparePacks(a, drifted)
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /content hash/.test(i)), result.issues.join("; "))
    const bumped = comparePacks(a, validPack({ pack_version: "2026.08.2" }))
    assert.equal(bumped.ok, false)
    assert.ok(bumped.issues.some((i) => /pack_version/.test(i)), bumped.issues.join("; "))
  })

  it("a missing JSON source is a named failure, not a silent pass (error)", () => {
    const missing = join(root, "kit", "data", "walk_methods", "packs", "no-such-pack.json")
    assert.equal(existsSync(missing), false)
    const r = spawnSync(process.execPath, [join(root, "host/tools/sync-walk-methods.mjs")], {
      encoding: "utf8",
      env: { ...process.env, WALK_METHODS_JSON: missing },
    })
    assert.notEqual(r.status, 0)
    assert.match(r.stderr + r.stdout, /no-such-pack\.json/)
    const noTwin = spawnSync(process.execPath, [join(root, "host/tools/sync-walk-methods.mjs")], {
      encoding: "utf8",
      env: {
        ...process.env,
        WALK_METHODS_JS: join(root, "host", "pb_hooks", "no-such-walk-twin.js"),
      },
    })
    assert.notEqual(noTwin.status, 0)
    assert.match(noTwin.stderr + noTwin.stdout, /no-such-walk-twin\.js/)
  })

  it("a method with no question, bounds, or rounding is refused (error)", () => {
    assert.equal(validatePack(validPack()).ok, true)
    const noMethods = validatePack(validPack({ methods: null }))
    assert.equal(noMethods.ok, false)
    assert.ok(noMethods.issues.some((i) => /methods/.test(i)), noMethods.issues.join("; "))
    const noQuestion = validatePack(
      validPack({
        methods: {
          bare: { rounding: "ceil", bounds: { walk_min: { min: 0, max: 1 }, taxi_min: { min: 0, max: 1 } } },
        },
      })
    )
    assert.equal(noQuestion.ok, false)
    assert.ok(noQuestion.issues.some((i) => /question/.test(i)), noQuestion.issues.join("; "))
    const badRounding = validatePack(
      validPack({
        methods: {
          m: {
            question: "{port} {country}",
            rounding: "nearest",
            bounds: { walk_min: { min: 0, max: 1 }, taxi_min: { min: 0, max: 1 } },
          },
        },
      })
    )
    assert.equal(badRounding.ok, false)
    assert.ok(badRounding.issues.some((i) => /rounding/.test(i)), badRounding.issues.join("; "))
    const noBounds = validatePack(
      validPack({
        methods: { m: { question: "{port} {country}", rounding: "ceil", bounds: null } },
      })
    )
    assert.equal(noBounds.ok, false)
    const halfBounds = validatePack(
      validPack({
        methods: {
          m: {
            question: "{port} {country}",
            rounding: "ceil",
            bounds: { walk_min: { min: 0, max: 120 } },
          },
        },
      })
    )
    assert.equal(halfBounds.ok, false)
    const invertedBounds = validatePack(
      validPack({
        methods: {
          m: {
            question: "{port} {country}",
            rounding: "ceil",
            bounds: { walk_min: { min: 10, max: 0 }, taxi_min: { min: 0, max: 60 } },
          },
        },
      })
    )
    assert.equal(invertedBounds.ok, false)
    const nullMethod = validatePack(validPack({ methods: { m: null } }))
    assert.equal(nullMethod.ok, false)
  })

  it("a missing pack, contingency, or buffer is refused (boundary)", () => {
    assert.equal(validatePack(null).ok, false)
    assert.ok(validatePack(null).issues.some((i) => /missing pack/.test(i)))
    assert.equal(validatePack("nope").ok, false)
    assert.equal(validatePack(validPack({ contingency: null })).ok, false)
    assert.equal(validatePack(validPack({ contingency: { walk: 0 } })).ok, false)
    assert.equal(validatePack(validPack({ contingency: { walk: -1, taxi: 5 } })).ok, false)
    assert.equal(validatePack(validPack({ default_buffer_min: null })).ok, false)
    assert.equal(validatePack(validPack({ default_buffer_min: 2.5 })).ok, false)
    assert.equal(validatePack(validPack({ prompt_version: null })).ok, false)
  })
})


/**
 * The deterministic half of the pack: the constants and the berth coordinates
 * the geodesic provider derives from.
 *
 * These are gated here rather than in the provider because a provider that
 * held its own numbers would be exactly the thing this method replaced - an
 * unreviewed constant producing a plausible answer. A typo in walk_speed_kmh
 * or a berth row missing a coordinate has to be a gate failure, not a wrong
 * minute count that reads fine.
 */
describe("walk method pack: the deterministic method", () => {
  it("the shipped pack carries the geodesic method and its constants (expected)", () => {
    const pack = require(join(root, "host/pb_hooks/walk_method_pack.js"))
    const method = pack.methods["pier-to-centre-geo-2026.08"]
    assert.ok(method, "the pack has no deterministic method")
    assert.equal(method.rounding, "ceil")
    assert.equal(method.basis_min_chars, 12)
    assert.deepEqual(method.bounds.walk_min, { min: 0, max: 120 })
    const c = method.constants
    assert.equal(c.walk_speed_kmh, 4.5)
    assert.equal(c.route_factor, 1.3)
    assert.equal(c.taxi_speed_kmh, 25)
    assert.equal(c.taxi_overhead_min, 4)
    assert.equal(c.earth_radius_km, 6371.0088)
    // The tender decision is data, not a code branch: exclude, and the note
    // says why no allowance is invented.
    assert.equal(c.tender_policy, "exclude")
    assert.equal(c.tender_allowance_min, undefined)
    assert.match(method.tender_note, /excluded|fails closed/)
    // The LLM method is kept beside it as a second opinion.
    assert.ok(pack.methods["pier-to-centre-2026.08"])
  })

  it("both methods define the town centre with one shared sentence (expected)", () => {
    // The audit of 2026-08-24 found three centres that were landmark squares
    // rather than the first street a passenger would call the centre. They got
    // in because THIS sentence had been reworded, in the deterministic method
    // only, to "the named civic square or street corner in the berths table" -
    // which turns the constraint into a description of whatever the table
    // already held, so the table could never disagree with it. Two methods
    // that answer the same question define its terms identically, or one of
    // them is measuring something else and their answers cannot be compared.
    const pack = require(join(root, "host/pb_hooks/walk_method_pack.js"))
    const sentences = new Set()
    for (const name of Object.keys(pack.methods)) {
      for (const line of pack.methods[name].assumptions || []) {
        if (String(line).indexOf("town centre means") === 0) sentences.add(String(line))
      }
    }
    assert.equal(
      sentences.size,
      1,
      "the methods state the town-centre assumption " + sentences.size + " different ways"
    )
    assert.equal(
      [...sentences][0],
      "town centre means the first street a visitor would call the centre, not a single landmark"
    )
  })

  it("a method that rewords the shared town-centre sentence is refused (error)", () => {
    const sentence =
      "town centre means the first street a visitor would call the centre, not a single landmark"
    const asked = {
      ...validPack().methods["pier-to-centre-2026.08"],
      assumptions: [sentence],
    }
    const agreed = validatePack(
      validPack({
        methods: { asked, geo: { ...geoMethod(), assumptions: [sentence] } },
        berths: { ports: [berthRow()] },
      })
    )
    assert.equal(agreed.ok, true, agreed.issues.join("; "))
    const reworded = validatePack(
      validPack({
        methods: {
          asked,
          geo: {
            ...geoMethod(),
            assumptions: ["town centre means the named civic square in the berths table"],
          },
        },
        berths: { ports: [berthRow()] },
      })
    )
    assert.equal(reworded.ok, false, "a reworded shared assumption was accepted")
    assert.ok(
      reworded.issues.some((i) => /town centre means/.test(i) && /asked/.test(i) && /geo/.test(i)),
      reworded.issues.join("; ")
    )
    // A method that stays silent on the term is not a disagreement: only the
    // asked method carries the sentence, and there is nothing to compare.
    assert.equal(
      validatePack(
        validPack({ methods: { asked, geo: geoMethod() }, berths: { ports: [berthRow()] } })
      ).ok,
      true
    )
    // Neither is one method repeating its own sentence.
    assert.equal(
      validatePack(
        validPack({
          methods: { asked: { ...asked, assumptions: [sentence, sentence] } },
        })
      ).ok,
      true
    )
  })

  it("the berth table is hashed, so it cannot drift silently (expected)", () => {
    const pack = require(join(root, "host/pb_hooks/walk_method_pack.js"))
    assert.ok(HASH_KEYS.includes("berths"), "berths is outside the content hash")
    // Every top-level key except the version itself, which comparePacks reads
    // on its own. An unhashed key is a key a hand-edited twin could change.
    const unhashed = Object.keys(pack).filter(
      (k) => k !== "pack_version" && !HASH_KEYS.includes(k)
    )
    assert.deepEqual(unhashed, [], "top-level keys outside the content hash")
  })

  it("a deterministic method missing a constant is refused (error)", () => {
    assert.equal(validatePack(geoPack()).ok, true)
    for (const key of [
      "earth_radius_km",
      "walk_speed_kmh",
      "route_factor",
      "taxi_speed_kmh",
      "taxi_overhead_min",
      "km_decimals",
    ]) {
      const got = validatePack(geoPack({ constants: { [key]: null } }))
      assert.equal(got.ok, false, key + " was accepted as null")
      assert.ok(got.issues.some((i) => i.includes(key)), got.issues.join("; "))
    }
  })

  it("a non-positive or non-numeric constant is refused (boundary)", () => {
    assert.equal(validatePack(geoPack({ constants: { walk_speed_kmh: 0 } })).ok, false)
    assert.equal(validatePack(geoPack({ constants: { route_factor: -1 } })).ok, false)
    assert.equal(validatePack(geoPack({ constants: { taxi_speed_kmh: "25" } })).ok, false)
    // The rank overhead is the one constant that may be zero: a rank with cars
    // waiting and a driver who takes a card is not a contradiction.
    assert.equal(validatePack(geoPack({ constants: { taxi_overhead_min: 0 } })).ok, true)
    assert.equal(validatePack(geoPack({ constants: { taxi_overhead_min: -1 } })).ok, false)
    assert.equal(validatePack(geoPack({ constants: { taxi_overhead_min: 2.5 } })).ok, false)
  })

  it("km_decimals is a whole number of places, 1 to 4 (boundary)", () => {
    // It is the precision the derivation CARRIES, so it decides the minutes,
    // not just how the basis reads. Zero places would round a 600 m walk to a
    // kilometre; six would print a sentence no reviewer can redo in their head.
    assert.equal(validatePack(geoPack({ constants: { km_decimals: 1 } })).ok, true)
    assert.equal(validatePack(geoPack({ constants: { km_decimals: 4 } })).ok, true)
    assert.equal(validatePack(geoPack({ constants: { km_decimals: 0 } })).ok, false)
    assert.equal(validatePack(geoPack({ constants: { km_decimals: 5 } })).ok, false)
    assert.equal(validatePack(geoPack({ constants: { km_decimals: 2.5 } })).ok, false)
    assert.equal(validatePack(geoPack({ constants: { km_decimals: "2" } })).ok, false)
  })

  it("an unknown tender policy, or an allowance with no minutes, is refused (error)", () => {
    const bad = validatePack(geoPack({ constants: { tender_policy: "wing it" } }))
    assert.equal(bad.ok, false)
    assert.ok(bad.issues.some((i) => /tender_policy/.test(i)), bad.issues.join("; "))
    const noMinutes = validatePack(geoPack({ constants: { tender_policy: "allowance" } }))
    assert.equal(noMinutes.ok, false)
    assert.ok(
      noMinutes.issues.some((i) => /tender_allowance_min/.test(i)),
      noMinutes.issues.join("; ")
    )
    assert.equal(
      validatePack(
        geoPack({ constants: { tender_policy: "allowance", tender_allowance_min: 10 } })
      ).ok,
      true
    )
    assert.equal(
      validatePack(
        geoPack({ constants: { tender_policy: "allowance", tender_allowance_min: 1.5 } })
      ).ok,
      false
    )
  })

  it("a deterministic method with no berth table at all is refused (error)", () => {
    const none = validatePack(geoPack({ berths: null }))
    assert.equal(none.ok, false)
    assert.ok(none.issues.some((i) => /berths/.test(i)), none.issues.join("; "))
    assert.equal(validatePack(geoPack({ berths: { ports: [] } })).ok, false)
    assert.equal(validatePack(geoPack({ berths: { ports: "nine" } })).ok, false)
    // A pack with no deterministic method needs no table, and the asked method
    // is still valid on its own.
    assert.equal(validatePack(validPack()).ok, true)
  })

  it("a berth row missing a label or a coordinate is refused (error)", () => {
    for (const key of [
      "country",
      "place_name",
      "berth_label",
      "centre_label",
      "berth_lat",
      "berth_lon",
      "centre_lat",
      "centre_lon",
    ]) {
      const got = validatePack(geoPack({ berths: { ports: [berthRow({ [key]: null })] } }))
      assert.equal(got.ok, false, key + " was accepted as null")
      assert.ok(got.issues.some((i) => i.includes(key)), got.issues.join("; "))
    }
    assert.equal(validatePack(geoPack({ berths: { ports: [null] } })).ok, false)
  })

  it("a coordinate outside the globe is refused (boundary)", () => {
    assert.equal(
      validatePack(geoPack({ berths: { ports: [berthRow({ berth_lat: 91 })] } })).ok,
      false
    )
    assert.equal(
      validatePack(geoPack({ berths: { ports: [berthRow({ centre_lon: -181 })] } })).ok,
      false
    )
    assert.equal(
      validatePack(geoPack({ berths: { ports: [berthRow({ berth_lat: -90, berth_lon: 180 })] } }))
        .ok,
      true
    )
  })

  it("a berth row that does not declare tender is refused (error)", () => {
    // The whole fail-closed guarantee rests on `tender`, and a falsy absent key
    // reads as a docked pier: an unmarked anchorage would publish pure pier
    // geometry with a clean basis and no tender crossing counted at all. The
    // declaration is the gate's, not the curator's memory.
    const undeclared = { ...berthRow() }
    delete undeclared.tender
    const got = validatePack(geoPack({ berths: { ports: [undeclared] } }))
    assert.equal(got.ok, false, "a row with no tender key was accepted")
    assert.ok(got.issues.some((i) => /tender/.test(i)), got.issues.join("; "))
    // A string is not a declaration either.
    assert.equal(
      validatePack(geoPack({ berths: { ports: [berthRow({ tender: "no" })] } })).ok,
      false
    )
    assert.equal(
      validatePack(geoPack({ berths: { ports: [berthRow({ tender: true })] } })).ok,
      true
    )
  })

  it("every shipped berth row declares tender explicitly (expected)", () => {
    const pack = require(join(root, "host/pb_hooks/walk_method_pack.js"))
    for (const row of pack.berths.ports) {
      assert.equal(typeof row.tender, "boolean", row.place_name + " does not declare tender")
    }
  })

  it("a berth row with no confidence, or an unknown one, is refused (error)", () => {
    // `confidence` is not decoration: it is appended to the basis the reviewer
    // reads, so an absent one would silently drop the signal from the row.
    const missing = { ...berthRow() }
    delete missing.confidence
    const got = validatePack(geoPack({ berths: { ports: [missing] } }))
    assert.equal(got.ok, false, "a row with no confidence was accepted")
    assert.ok(got.issues.some((i) => /confidence/.test(i)), got.issues.join("; "))
    assert.equal(
      validatePack(geoPack({ berths: { ports: [berthRow({ confidence: "guess" })] } })).ok,
      false
    )
    for (const level of ["high", "medium", "low"]) {
      assert.equal(
        validatePack(geoPack({ berths: { ports: [berthRow({ confidence: level })] } })).ok,
        true,
        level
      )
    }
  })

  it("a tender allowance of zero minutes is refused (boundary)", () => {
    // Zero would validate, derive a tender port, and print a basis identical to
    // a docked pier's. A tender crossing is never zero minutes long.
    const zero = validatePack(
      geoPack({ constants: { tender_policy: "allowance", tender_allowance_min: 0 } })
    )
    assert.equal(zero.ok, false, "a zero-minute tender allowance was accepted")
    assert.ok(
      zero.issues.some((i) => /tender_allowance_min/.test(i)),
      zero.issues.join("; ")
    )
    assert.equal(
      validatePack(
        geoPack({ constants: { tender_policy: "allowance", tender_allowance_min: 1 } })
      ).ok,
      true
    )
  })

  it("two rows for the same country and port are refused (edge)", () => {
    const dup = validatePack(geoPack({ berths: { ports: [berthRow(), berthRow()] } }))
    assert.equal(dup.ok, false)
    assert.ok(dup.issues.some((i) => /twice|duplicate/.test(i)), dup.issues.join("; "))
    // Same port name in another country is a different port, and legal.
    assert.equal(
      validatePack(
        geoPack({ berths: { ports: [berthRow(), berthRow({ country: "Spain" })] } })
      ).ok,
      true
    )
  })

  it("a method with neither a question nor constants is refused (error)", () => {
    const bare = validatePack(
      validPack({
        methods: {
          m: {
            rounding: "ceil",
            bounds: { walk_min: { min: 0, max: 1 }, taxi_min: { min: 0, max: 1 } },
            basis_min_chars: 12,
          },
        },
      })
    )
    assert.equal(bare.ok, false)
    assert.ok(bare.issues.some((i) => /question/.test(i)), bare.issues.join("; "))
  })

  it("a method with no basis_min_chars is refused (boundary)", () => {
    // minutesPresent falls back to a floor of 1 character, which would pass a
    // basis of "x" as a derivation a reviewer could act on.
    const method = geoMethod()
    delete method.basis_min_chars
    const got = validatePack(
      validPack({ methods: { geo: method }, berths: { ports: [berthRow()] } })
    )
    assert.equal(got.ok, false)
    assert.ok(got.issues.some((i) => /basis_min_chars/.test(i)), got.issues.join("; "))
  })
})
