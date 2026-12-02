/**
 * C36: `quota_targets.target` was a bare number.
 *
 * A quota that can only be a constant cannot say "one per formal night" or
 * "two, plus one per three port days" - which is what a packing quota is. TDD
 * §5 Plane 7 records that the field must become a structured expression BEFORE
 * the engine is built, because an engine written against a constant would then
 * have to be rewritten, and because rows written against a constant would have
 * to be re-entered.
 *
 * Migration 019 replaces `target` with `target_expr`, backfilling each existing
 * number as the expression that yields it - so nothing is lost and there is one
 * author of the value, not a number and an expression that can disagree.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { deriveCollectionFields } from "../schema/derive_fields.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const quota = require(join(root, "host/pb_hooks/packing/quota_lib.js"))
const attributes = require(join(root, "host/pb_hooks/packing_attributes_pack.js"))
const checks = require(join(root, "host/pb_hooks/shared/after_write_lib.js"))
const catalog = require(join(root, "host/pb_hooks/catalog.js"))

const PROFILE = {
  trip_days: 17,
  port_days: 9,
  sea_days: 6,
  formal_nights: 2,
  party_size: 2,
}

describe("quota_targets schema (C36)", () => {
  const { specs } = deriveCollectionFields()
  const fields = specs.get("quota_targets").fields

  it("carries target_expr and no longer carries target (expected)", () => {
    const expr = fields.find((f) => f.name === "target_expr")
    assert.ok(expr, "quota_targets has no target_expr")
    assert.equal(expr.type, "text")
    assert.equal(
      fields.some((f) => f.name === "target"),
      false,
      "the bare number is still there, so two fields can disagree"
    )
  })

  it("leaves target_expr optional, so one library owns the 400 (expected)", () => {
    const expr = fields.find((f) => f.name === "target_expr")
    // Same shape as the Brief 12 ashore columns: the column allows a shape the
    // rule refuses, so `assertQuotaTarget` is the single author of the refusal
    // and its message is the one a client ever sees.
    assert.notEqual(expr.required, true)
  })
})

describe("the quota grammar (C36)", () => {
  it("declares its variables in the pack, each with a reason (expected)", () => {
    assert.ok(Array.isArray(attributes.quota_variables))
    assert.deepEqual(
      attributes.quota_variables.map((v) => v.id).sort(),
      Object.keys(PROFILE).sort()
    )
    for (const row of attributes.quota_variables) {
      assert.ok(row.why && row.why.length > 20, row.id)
    }
  })

  it("evaluates a constant, which is what every backfilled row holds (expected)", () => {
    assert.equal(quota.evaluate("3", PROFILE), 3)
    assert.equal(quota.evaluate("0", PROFILE), 0)
  })

  it("evaluates the four operators and parentheses (expected)", () => {
    assert.equal(quota.evaluate("2 + 1", PROFILE), 3)
    assert.equal(quota.evaluate("5 - 2", PROFILE), 3)
    assert.equal(quota.evaluate("2 * 3", PROFILE), 6)
    assert.equal(quota.evaluate("6 / 2", PROFILE), 3)
    assert.equal(quota.evaluate("(1 + 2) * 2", PROFILE), 6)
  })

  it("binds multiplication tighter than addition (boundary)", () => {
    assert.equal(quota.evaluate("1 + 2 * 3", PROFILE), 7)
    assert.equal(quota.evaluate("(1 + 2) * 3", PROFILE), 9)
    assert.equal(quota.evaluate("8 - 2 - 3", PROFILE), 3)
    assert.equal(quota.evaluate("8 / 4 / 2", PROFILE), 1)
  })

  it("reads a declared variable (expected)", () => {
    assert.equal(quota.evaluate("formal_nights", PROFILE), 2)
    assert.equal(quota.evaluate("1 + formal_nights", PROFILE), 3)
    assert.equal(quota.evaluate("port_days / 3", PROFILE), 3)
  })

  it("rounds up and never returns a negative (boundary)", () => {
    // Half a shirt is a shirt. A negative quota is not a quota.
    assert.equal(quota.evaluate("port_days / 4", PROFILE), 3)
    assert.equal(quota.evaluate("1 - 5", PROFILE), 0)
  })

  it("refuses an empty expression (error)", () => {
    for (const bad of ["", "   ", null, undefined]) {
      const result = quota.parse(bad)
      assert.equal(result.ok, false)
      assert.match(result.errors.join("|"), /empty/)
    }
  })

  it("refuses an undeclared name (error)", () => {
    const result = quota.parse("moon_phase")
    assert.equal(result.ok, false)
    assert.match(result.errors.join("|"), /moon_phase/)
  })

  it("refuses a run that is neither a number nor a name (error)", () => {
    for (const bad of ["1.2.3", "_x", "3x", "1..2"]) {
      const result = quota.parse(bad)
      assert.equal(result.ok, false, bad + " parsed")
      assert.match(result.errors.join("|"), /unreadable token|unknown quota variable/)
    }
  })

  it("cannot reach a non-finite value, so no guard pretends to (boundary)", () => {
    // The only route to Infinity or NaN is a division by zero: a constant one
    // never gets past parse(), and a variable one throws inside walk(). A
    // profile value that is not a finite number reads as 0.
    assert.throws(() => quota.evaluate("1 / 0", PROFILE), /divides by a constant zero/)
    assert.throws(() => quota.evaluate("1 / party_size", { party_size: 0 }), /divide by zero/)
    assert.equal(quota.evaluate("party_size", { party_size: Infinity }), 0)
    assert.equal(quota.evaluate("party_size", { party_size: NaN }), 0)
    assert.equal(quota.evaluate("party_size", { party_size: "4" }), 0)
  })

  it("names its own variables and its own column width (expected)", () => {
    assert.equal(quota.MAX_LENGTH, 200)
    assert.deepEqual(quota.variableIds().sort(), Object.keys(PROFILE).sort())
  })

  it("refuses a malformed expression (error)", () => {
    for (const bad of ["1 +", "* 2", "(1 + 2", "1 + 2)", "1 2", "1 ** 2", "1 + $"]) {
      const result = quota.parse(bad)
      assert.equal(result.ok, false, bad + " parsed")
      assert.ok(result.errors.length > 0, bad)
    }
  })

  it("refuses a divisor that names no variable and folds to zero (error)", () => {
    // D-18. A divisor built only from constants has the same value on every
    // trip, so a zero there is not "an evaluation that failed on this profile"
    // - it is a row that can never evaluate on any profile. parse() is the ONE
    // author of what is a legal expression, so it is the half that must refuse
    // it; leaving it to the engine accepts curated data at write time that
    // throws months later, on a screen, with nobody left to correct the row.
    for (const bad of ["3 / 0", "3 / (2 - 2)", "1 / (2 * 0)", "3 / (1 / 0)", "1 / 0.0"]) {
      const result = quota.parse(bad)
      assert.equal(result.ok, false, bad + " parsed")
      assert.match(result.errors.join("|"), /divides by a constant zero/)
      assert.equal(result.ast, null, bad + " returned an ast")
    }
  })

  it("still accepts a divisor a profile could make zero (expected)", () => {
    // Only the constant case is decidable at write time. `x / formal_nights`
    // is legitimate curated data - a trip with no formal night is a fact about
    // that trip, not about the row - so it parses, and the throw stays where
    // the profile is known.
    assert.equal(quota.parse("port_days / formal_nights").ok, true)
    assert.equal(quota.parse("port_days / (party_size - 2)").ok, true)
    assert.equal(quota.evaluate("port_days / formal_nights", PROFILE), 5)
  })

  it("refuses a division by zero at evaluation (error)", () => {
    assert.throws(() => quota.evaluate("3 / formal_nights", { formal_nights: 0 }), /divide by zero/)
    assert.throws(() => quota.evaluate("3 / (party_size - 2)", PROFILE), /divide by zero/)
  })

  it("refuses to evaluate an expression it could not parse (error)", () => {
    assert.throws(() => quota.evaluate("1 +", PROFILE), /quota target/)
  })

  it("treats a variable the profile omits as zero (edge)", () => {
    // A trip that has computed no formal nights has none, which is 0 - not a
    // throw, because a partial profile is the normal state while a trip is
    // still being planned.
    assert.equal(quota.evaluate("formal_nights", {}), 0)
    assert.equal(quota.evaluate("2 + party_size", {}), 2)
  })

  it("accepts a decimal and a long expression up to the column width (boundary)", () => {
    assert.equal(quota.evaluate("1.5 * 2", PROFILE), 3)
    const long = new Array(20).fill("1").join(" + ")
    assert.ok(long.length < 200)
    assert.equal(quota.evaluate(long, PROFILE), 20)
  })
})

describe("assertQuotaTarget is the single author of the 400 (C36)", () => {
  // The two PocketBase JSVM globals after_write_lib runs under. `__hooks` is
  // the absolute hooks directory its requires resolve against; BadRequestError
  // is how a check turns a message into a 400.
  globalThis.__hooks = join(root, "host/pb_hooks").split("\\").join("/")
  if (typeof globalThis.BadRequestError !== "function") {
    globalThis.BadRequestError = class BadRequestError extends Error {
      constructor(message) {
        super(message)
        this.name = "BadRequestError"
      }
    }
  }

  const recordWith = (expr) => ({
    get(name) {
      return name === "target_expr" ? expr : undefined
    },
  })

  it("is the registered AFTER_WRITE check for quota_targets (expected)", () => {
    assert.equal(catalog.AFTER_WRITE.quota_targets, "assertQuotaTarget")
  })

  it("passes a legal expression (expected)", () => {
    assert.doesNotThrow(() => checks.assertQuotaTarget({}, recordWith("2 + port_days")))
    assert.doesNotThrow(() => checks.assertQuotaTarget({}, recordWith("3")))
  })

  it("refuses an empty target, which the engine would read as zero (error)", () => {
    assert.throws(
      () => checks.assertQuotaTarget({}, recordWith("")),
      /target_expr.*empty/
    )
  })

  it("refuses an undeclared variable and a malformed expression (error)", () => {
    assert.throws(
      () => checks.assertQuotaTarget({}, recordWith("moon_phase")),
      /unknown quota variable/
    )
    assert.throws(() => checks.assertQuotaTarget({}, recordWith("1 +")), /target_expr/)
  })

  it("refuses a constant divide by zero at write time, not at read time (error)", () => {
    // D-18: the row used to be admitted here and throw whenever the engine
    // first evaluated it.
    assert.throws(
      () => checks.assertQuotaTarget({}, recordWith("3 / 0")),
      /target_expr.*divides by a constant zero/
    )
    assert.doesNotThrow(() =>
      checks.assertQuotaTarget({}, recordWith("port_days / formal_nights"))
    )
  })

  it("refuses an expression longer than the column (boundary)", () => {
    const tooLong = new Array(120).fill("1").join(" + ")
    assert.ok(tooLong.length > 200)
    assert.throws(() => checks.assertQuotaTarget({}, recordWith(tooLong)), /longer than 200/)
  })
})

describe("packing_plans.item_states (S12, step 1.20)", () => {
  const helpers = require(join(repoRoot(), "host/pb_hooks/packing_helpers.js"))
  const packLib = require(join(repoRoot(), "host/pb_hooks/shared/pack_lib.js"))

  it("accepts a map of item id to a declared state (expected)", () => {
    assert.deepEqual(
      helpers.decideItemStates({ item_states: { i1: "packed", i2: "to_buy" } }),
      []
    )
    assert.deepEqual(helpers.PACKING_ITEM_STATES, [
      "owned",
      "to_buy",
      "packed",
      "worn",
    ])
  })

  it("names every item whose state is not one of the four (error)", () => {
    assert.deepEqual(
      helpers.decideItemStates({ item_states: { i1: "left_home", i2: "packed" } }),
      [
        "packing_plans.item_states.i1 is 'left_home', not one of owned, to_buy, packed, worn",
      ]
    )
  })

  it("reads an unset column as no map at all (edge)", () => {
    // PocketBase hands a json column back as an object, as text, or as raw
    // bytes. Every empty shape is "no states", and reading one as "not an
    // object" refused every packing_plans row the seed writes.
    for (const value of [undefined, null, "", "   ", "null", []]) {
      assert.deepEqual(helpers.decideItemStates({ item_states: value }), [], String(value))
    }
    assert.deepEqual(helpers.decideItemStates(null), [])
  })

  it("decodes text and raw bytes before it judges them (boundary)", () => {
    assert.deepEqual(
      helpers.decideItemStates({ item_states: '{"i1":"worn"}' }),
      []
    )
    const bytes = [...'{"i1":"nope"}'].map((c) => c.charCodeAt(0))
    assert.equal(helpers.decideItemStates({ item_states: bytes }).length, 1)
    assert.deepEqual(packLib.normalizeJson('{"a":1}'), { a: 1 })
  })

  it("refuses a value that is not a map at all (error)", () => {
    assert.deepEqual(helpers.decideItemStates({ item_states: "not json" }), [
      "packing_plans.item_states must be an object of item id to state",
    ])
    assert.deepEqual(helpers.decideItemStates({ item_states: [1, "two"] }), [
      "packing_plans.item_states must be an object of item id to state",
    ])
    assert.deepEqual(helpers.decideItemStates({ item_states: "[1,2]" }), [
      "packing_plans.item_states must be an object of item id to state",
    ])
  })
})
