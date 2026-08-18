/**
 * product-spec §7.6 quota target expression: parse, validate, serialize.
 * A bare number cannot carry a unit, comparator, subset, group-by, and bound.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { existsSync, readFileSync, readdirSync } from "node:fs"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")
const lib = require(join(hooksDir, "quota_target_lib.js"))

/** Live fixture attributes: dress_code from FORMALITY_MAP, formality, color_family. */
const EXAMPLES = {
  eveningFormality: {
    unit: "percent",
    comparator: "gte",
    subset: { dress_code: "evening", formality: { gte: 3 } },
    group_by: null,
    bound: 60,
  },
  perDressCode: {
    unit: "count",
    comparator: "gte",
    subset: {},
    group_by: "dress_code",
    bound: 2,
  },
  colorFamilyCap: {
    unit: "count",
    comparator: "lte",
    subset: {},
    group_by: "color_family",
    bound: 3,
  },
}

function roundTrip(value) {
  const parsed = lib.parseTarget(value)
  return lib.parseTarget(lib.serializeTarget(parsed))
}

describe("product-spec §7.6 quota target examples", () => {
  it("round-trips 60 percent of evening outfits at formality 3 or more", () => {
    assert.deepEqual(roundTrip(EXAMPLES.eveningFormality), EXAMPLES.eveningFormality)
  })

  it("round-trips at least two per required dress code", () => {
    assert.deepEqual(roundTrip(EXAMPLES.perDressCode), EXAMPLES.perDressCode)
  })

  it("round-trips no more than three from one colour family", () => {
    assert.deepEqual(roundTrip(EXAMPLES.colorFamilyCap), EXAMPLES.colorFamilyCap)
  })

  it("rejects a bare number (the three examples fail against one)", () => {
    assert.throws(() => lib.parseTarget(3), /number|structured|unit/)
    assert.throws(() => lib.parseTarget(60), /number|structured|unit/)
    assert.throws(() => lib.parseTarget(2), /number|structured|unit/)
    assert.notEqual(typeof EXAMPLES.eveningFormality, "number")
    assert.notEqual(typeof EXAMPLES.perDressCode, "number")
    assert.notEqual(typeof EXAMPLES.colorFamilyCap, "number")
  })
})

describe("parseTarget validation", () => {
  it("accepts a JSON string of a valid expression (edge)", () => {
    const raw = JSON.stringify(EXAMPLES.perDressCode)
    assert.deepEqual(lib.parseTarget(raw), EXAMPLES.perDressCode)
  })

  it("accepts percent bounds 0 and 100 (edge)", () => {
    const zero = {
      unit: "percent",
      comparator: "eq",
      subset: {},
      group_by: null,
      bound: 0,
    }
    const full = {
      unit: "percent",
      comparator: "lte",
      subset: {},
      group_by: null,
      bound: 100,
    }
    assert.deepEqual(roundTrip(zero), zero)
    assert.deepEqual(roundTrip(full), full)
  })

  it("accepts a missing-field null as required-missing, not empty string (error)", () => {
    assert.throws(() => lib.parseTarget(null), /required|null/)
    assert.throws(() => lib.parseTarget(undefined), /required|null/)
    assert.notEqual(lib.parseTarget.toString().includes("=== \"\""), true)
  })

  it("rejects an unknown unit (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          unit: "share",
        }),
      /unit/
    )
  })

  it("rejects an unknown comparator (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          comparator: "gt",
        }),
      /comparator/
    )
  })

  it("rejects an unknown subset attribute (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          subset: { neckline: 2 },
        }),
      /subset|unknown|attribute/
    )
  })

  it("rejects an unknown group_by attribute (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          group_by: "neckline",
        }),
      /group_by|unknown|attribute/
    )
  })

  it("rejects a percent bound outside 0-100 (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.eveningFormality,
          bound: 101,
        }),
      /bound|percent/
    )
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.eveningFormality,
          bound: -1,
        }),
      /bound|percent/
    )
  })

  it("rejects a non-finite bound (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          bound: Number.POSITIVE_INFINITY,
        }),
      /bound|finite/
    )
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          bound: Number.NaN,
        }),
      /bound|finite/
    )
  })

  it("rejects a non-object subset, including an array (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          subset: null,
        }),
      /subset/
    )
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          subset: ["evening"],
        }),
      /subset/
    )
  })

  it("rejects extra keys on the expression (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          extra: true,
        }),
      /unknown|extra|key/
    )
  })

  it("rejects a missing part (error)", () => {
    const { unit: _u, ...noUnit } = EXAMPLES.perDressCode
    assert.throws(() => lib.parseTarget(noUnit), /unit/)
    const { group_by: _g, ...noGroup } = EXAMPLES.perDressCode
    assert.throws(() => lib.parseTarget(noGroup), /group_by/)
  })

  it("rejects group_by empty string; live unset is null (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          group_by: "",
        }),
      /group_by/
    )
  })

  it("rejects an unknown dress_code value (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.eveningFormality,
          subset: { dress_code: "black tie" },
        }),
      /dress_code/
    )
  })

  it("rejects a comparator object on a categorical attribute (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          subset: { color_family: { gte: 1 } },
        }),
      /color_family|subset|comparator/
    )
  })

  it("rejects an unknown category value (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          subset: { category: "cape" },
        }),
      /category/
    )
  })

  it("accepts category and layer equality from packing_attributes (edge)", () => {
    const expr = {
      unit: "count",
      comparator: "gte",
      subset: { category: "dress", layer: "base", warmth: 1 },
      group_by: "warmth",
      bound: 1,
    }
    assert.deepEqual(roundTrip(expr), expr)
  })

  it("rejects an empty color_family (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.colorFamilyCap,
          subset: { color_family: "" },
        }),
      /color_family|non-empty/
    )
  })

  it("rejects a malformed JSON string (error)", () => {
    assert.throws(() => lib.parseTarget("{"), /json|parse/i)
  })

  it("rejects a JSON array (error)", () => {
    assert.throws(() => lib.parseTarget([EXAMPLES.perDressCode]), /object|structured/)
  })

  it("rejects a JSON string that is a bare number (error)", () => {
    assert.throws(() => lib.parseTarget("3"), /number|structured/)
  })

  it("rejects an unknown layer and an empty dress_code (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          subset: { layer: "cape" },
        }),
      /layer/
    )
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          subset: { dress_code: "" },
        }),
      /dress_code|non-empty/
    )
  })

  it("rejects an empty or two-key subset comparator (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          subset: { formality: {} },
        }),
      /one key|comparator/
    )
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          subset: { formality: { gte: 3, lte: 4 } },
        }),
      /one key|comparator/
    )
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          subset: { formality: { gt: 3 } },
        }),
      /comparator/
    )
  })

  it("rejects a non-finite formality and a string bound (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          subset: { formality: Number.NaN },
        }),
      /formality|finite/
    )
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          bound: "2",
        }),
      /bound|finite/
    )
    assert.throws(
      () =>
        lib.parseTarget({
          ...EXAMPLES.perDressCode,
          group_by: 1,
        }),
      /group_by/
    )
  })

  it("rejects missing comparator, subset, and bound (error)", () => {
    const { comparator: _c, ...noCmp } = EXAMPLES.perDressCode
    assert.throws(() => lib.parseTarget(noCmp), /comparator/)
    const { subset: _s, ...noSubset } = EXAMPLES.perDressCode
    assert.throws(() => lib.parseTarget(noSubset), /subset/)
    const { bound: _b, ...noBound } = EXAMPLES.perDressCode
    assert.throws(() => lib.parseTarget(noBound), /bound/)
  })

  it("folds a dress_code eq object and keeps a formality number (edge)", () => {
    const expr = {
      unit: "count",
      comparator: "eq",
      subset: { dress_code: { eq: "Evening" }, formality: 3 },
      group_by: "formality",
      bound: 1,
    }
    const parsed = lib.parseTarget(expr)
    assert.deepEqual(parsed.subset.dress_code, { eq: "evening" })
    assert.equal(parsed.subset.formality, 3)
    assert.deepEqual(roundTrip(parsed), parsed)
  })

  it("serializeTarget returns json that parseTarget accepts (edge)", () => {
    const raw = lib.serializeTarget(EXAMPLES.eveningFormality)
    assert.equal(typeof raw, "string")
    assert.deepEqual(lib.parseTarget(raw), EXAMPLES.eveningFormality)
  })

  it("parses a JSONRaw-like string() value and a UTF-8 byte array (edge)", () => {
    const raw = {
      string() {
        return JSON.stringify(EXAMPLES.perDressCode)
      },
    }
    assert.deepEqual(lib.parseTarget(raw), EXAMPLES.perDressCode)
    const text = JSON.stringify(EXAMPLES.colorFamilyCap)
    const bytes = []
    for (let i = 0; i < text.length; i++) bytes.push(text.charCodeAt(i))
    assert.deepEqual(lib.parseTarget(bytes), EXAMPLES.colorFamilyCap)
    assert.deepEqual(
      lib.convertStoredTarget({
        string() {
          return "3"
        },
      }),
      lib.wrapLegacyNumber(3)
    )
  })

  it("rejects a broken string() host and a non-json byte array (error)", () => {
    assert.throws(
      () =>
        lib.parseTarget({
          string() {
            throw new Error("boom")
          },
        }),
      /unknown key|unit|structured/
    )
    assert.throws(() => lib.parseTarget([65, 66, 67]), /structured/)
  })

  it("accepts a color_family equality subset (edge)", () => {
    const expr = {
      unit: "count",
      comparator: "lte",
      subset: { color_family: "navy" },
      group_by: null,
      bound: 3,
    }
    assert.deepEqual(roundTrip(expr), expr)
  })
})

describe("wrapLegacyNumber and convertStoredTarget", () => {
  it("wraps a stored number as count/eq with empty subset (expected)", () => {
    const wrapped = lib.wrapLegacyNumber(3)
    assert.deepEqual(wrapped, {
      unit: "count",
      comparator: "eq",
      subset: {},
      group_by: null,
      bound: 3,
    })
    assert.deepEqual(roundTrip(wrapped), wrapped)
  })

  it("convertStoredTarget wraps a number and parses an object (edge)", () => {
    assert.deepEqual(lib.convertStoredTarget(1), lib.wrapLegacyNumber(1))
    assert.deepEqual(lib.convertStoredTarget("3"), lib.wrapLegacyNumber(3))
    assert.deepEqual(
      lib.convertStoredTarget(EXAMPLES.colorFamilyCap),
      EXAMPLES.colorFamilyCap
    )
    assert.deepEqual(
      lib.convertStoredTarget(JSON.stringify(EXAMPLES.colorFamilyCap)),
      EXAMPLES.colorFamilyCap
    )
  })

  it("convertStoredTarget fails closed on a non-number, non-object (error)", () => {
    assert.throws(() => lib.convertStoredTarget("three"), /json|parse|structured/i)
    assert.throws(() => lib.wrapLegacyNumber(Number.NaN), /finite|number/)
    assert.throws(() => lib.wrapLegacyNumber(null), /number/)
  })
})

describe("schema and migration files", () => {
  it("002 declares target as json and 015 exists", () => {
    const two = readFileSync(join(root, "pb/pb_migrations/002_collections.js"), "utf8")
    const block = two.match(
      /define\(app, users, scopes, "quota_targets"[\s\S]*?\n  \]\)/
    )
    assert.ok(block)
    assert.match(block[0], /type:\s*"json",\s*name:\s*"target"/)
    const fifteen = join(root, "pb/pb_migrations/015_quota_target_expression.js")
    assert.equal(existsSync(fifteen), true)
    const src = readFileSync(fifteen, "utf8")
    assert.match(src, /JSONField/)
    assert.match(src, /removeByName\("target"\)/)
    const names = readdirSync(join(root, "pb/pb_migrations"))
    assert.equal(names.includes("014_quota_target_expression.js"), false)
  })
})

describe("live quota_targets.target field", async () => {
  const harnessPath = join(root, "tests/support/harness.js")
  let hasPb = false
  let bootstrap
  let errStatus
  try {
    const harness = await import("file:///" + harnessPath.replace(/\\/g, "/"))
    hasPb = harness.hasPb
    bootstrap = harness.bootstrap
    errStatus = harness.errStatus
  } catch (err) {
    hasPb = false
  }

  describe("when PocketBase is available", { skip: !hasPb }, () => {
    let admin
    let ownerId
    let scopeId
    let packId

    before(async () => {
      const boot = await bootstrap({ prefix: "quota", users: ["kelby"] })
      admin = boot.admin
      ownerId = boot.users.kelby.id
      scopeId = boot.scope.id
      const pack = await admin.collection("attribute_packs").create({
        scope: scopeId,
        created_by: ownerId,
        name: "quota-examples",
        rules: { version: 1 },
      })
      packId = pack.id
    })

    it("quota_targets.target is a required json field", async () => {
      const cols = await admin.collections.getFullList()
      const qt = cols.find((c) => c.name === "quota_targets")
      assert.ok(qt)
      const target = (qt.fields || []).find((f) => f.name === "target")
      assert.ok(target)
      assert.equal(target.type, "json")
      assert.equal(target.required, true)
    })

    it("round-trips the three examples through the collection", async () => {
      const keys = [
        ["evening_formality", EXAMPLES.eveningFormality],
        ["per_dress_code", EXAMPLES.perDressCode],
        ["color_family_cap", EXAMPLES.colorFamilyCap],
      ]
      for (const [key, target] of keys) {
        const row = await admin.collection("quota_targets").create({
          scope: scopeId,
          created_by: ownerId,
          pack: packId,
          key,
          target,
        })
        assert.deepEqual(row.target, target)
        const again = await admin.collection("quota_targets").getOne(row.id)
        assert.deepEqual(again.target, target)
      }
    })

    it("refuses a bare number with 400", async () => {
      await assert.rejects(
        () =>
          admin.collection("quota_targets").create({
            scope: scopeId,
            created_by: ownerId,
            pack: packId,
            key: "bare_number",
            target: 3,
          }),
        (err) => errStatus(err) === 400
      )
    })
  })
})
