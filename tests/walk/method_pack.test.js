/**
 * Seam: walk-method pack JSON -> JS twin.
 *
 * The method pack is the curated half of a walk row: the question a provider is
 * asked, the walking-speed assumption behind the answer, the rounding rule, the
 * plausibility bounds a reviewer is holding the answer to, and the trip-wide
 * contingency and buffer minutes that today sit hand-typed in
 * client/assets/leaveby/walk_2026.08.1.json. `pack_version` becomes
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

import {
  stableStringify,
  contentHash,
  comparePacks,
  validatePack,
  defaultPaths,
  loadJsonPack,
  loadJsPack,
  writeJsTwin,
} from "../../tools/sync-walk-methods.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")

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
    const pack = require(join(root, "pb/pb_hooks/walk_method_pack.js"))
    assert.deepEqual(pack.contingency, { walk: 0, taxi: 5 })
    assert.equal(pack.default_buffer_min, 15)
    const method = pack.methods["pier-to-centre-2026.08"]
    assert.ok(method, "the pack has no pier-to-centre method")
    assert.match(method.question, /\{port\}/)
    assert.match(method.question, /\{country\}/)
    assert.equal(method.rounding, "ceil")
    assert.deepEqual(method.bounds.walk_min, { min: 0, max: 120 })
    assert.deepEqual(method.bounds.taxi_min, { min: 0, max: 60 })
    // The numbers the placeholder file holds by hand, so PR 4's file and this
    // pack are the same two numbers rather than two hand-typed pairs.
    const shipped = JSON.parse(
      readFileSync(join(root, "client/assets/leaveby/walk_2026.08.1.json"), "utf8")
    )
    assert.deepEqual(shipped.contingency, pack.contingency)
    assert.equal(shipped.default_buffer_min, pack.default_buffer_min)
  })

  it("sync-walk-methods exits 0 on a matching twin (expected)", () => {
    const r = spawnSync(process.execPath, [join(root, "tools/sync-walk-methods.mjs")], {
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
    const missing = join(root, "data", "walk_methods", "packs", "no-such-pack.json")
    assert.equal(existsSync(missing), false)
    const r = spawnSync(process.execPath, [join(root, "tools/sync-walk-methods.mjs")], {
      encoding: "utf8",
      env: { ...process.env, WALK_METHODS_JSON: missing },
    })
    assert.notEqual(r.status, 0)
    assert.match(r.stderr + r.stdout, /no-such-pack\.json/)
    const noTwin = spawnSync(process.execPath, [join(root, "tools/sync-walk-methods.mjs")], {
      encoding: "utf8",
      env: {
        ...process.env,
        WALK_METHODS_JS: join(root, "pb", "pb_hooks", "no-such-walk-twin.js"),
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
