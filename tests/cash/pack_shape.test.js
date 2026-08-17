/**
 * Shared pack loader, country normalizer, and prompt builder.
 * Cash and entry both drive the same three functions.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const shapePath = join(root, "pb/pb_hooks/pack_shape_lib.js")
const cash = require(join(root, "pb/pb_hooks/cash_planner_lib.js"))
const entry = require(join(root, "pb/pb_hooks/entry_rules_lib.js"))

describe("shared pack shape", () => {
  it("resolves one loader, one country normalizer, and one prompt builder", () => {
    const shape = require(shapePath)
    assert.equal(typeof shape.loadPack, "function")
    assert.equal(typeof shape.normalizeCountry, "function")
    assert.equal(typeof shape.buildPrompt, "function")
  })

  it("cash and entry drive the same three functions", () => {
    const shape = require(shapePath)
    assert.equal(cash.packShape, shape)
    assert.equal(entry.packShape, shape)
    assert.equal(cash.packShape.loadPack, shape.loadPack)
    assert.equal(entry.packShape.loadPack, shape.loadPack)
    assert.equal(cash.packShape.normalizeCountry, shape.normalizeCountry)
    assert.equal(entry.packShape.normalizeCountry, shape.normalizeCountry)
    assert.equal(cash.packShape.buildPrompt, shape.buildPrompt)
    assert.equal(entry.packShape.buildPrompt, shape.buildPrompt)
  })

  it("keeps cash pack keys and entry regime ids", () => {
    assert.equal(cash.normalizeCashCountry("Canada"), "Canada")
    assert.equal(cash.normalizeCashCountry("gibraltar"), "UK territory")
    assert.equal(entry.normalizeCountry("Canada"), "canada")
    assert.equal(entry.normalizeCountry("gibraltar"), "gibraltar")
  })
})

describe("loadPack", () => {
  it("returns override when it is a valid pack (expected)", () => {
    const shape = require(shapePath)
    const pack = { pack_version: "1", regimes: [] }
    assert.equal(
      shape.loadPack(pack, { pack_version: "0" }, { fields: { regimes: "array" } }),
      pack
    )
  })

  it("falls back when override is missing (expected)", () => {
    const shape = require(shapePath)
    const fallback = { pack_version: "2", countries: {} }
    assert.equal(
      shape.loadPack(null, fallback, { fields: { countries: "object" } }),
      fallback
    )
  })

  it("throws when no pack object is present (error)", () => {
    const shape = require(shapePath)
    assert.throws(() => shape.loadPack(null, null), /pack object required/)
    assert.throws(() => shape.loadPack(1, undefined), /pack object required/)
    assert.throws(() => shape.loadPack("x"), /pack object required/)
  })

  it("throws when pack_version is missing (error)", () => {
    const shape = require(shapePath)
    assert.throws(() => shape.loadPack({ regimes: [] }), /pack_version required/)
  })

  it("throws when a required array, object, or number field is wrong (error)", () => {
    const shape = require(shapePath)
    assert.throws(
      () =>
        shape.loadPack(
          { pack_version: "x" },
          null,
          { name: "loadPack", fields: { regimes: "array" } }
        ),
      /regimes array required/
    )
    assert.throws(
      () =>
        shape.loadPack(
          { pack_version: "x", countries: null },
          null,
          { name: "loadCashPack", fields: { countries: "object" } }
        ),
      /loadCashPack: countries object required/
    )
    assert.throws(
      () =>
        shape.loadPack(
          { pack_version: "x", countries: {}, default_cash_operator: "2" },
          null,
          {
            name: "loadCashPack",
            fields: { countries: "object", default_cash_operator: "number" },
          }
        ),
      /default_cash_operator number required/
    )
    assert.throws(
      () =>
        shape.loadPack(
          { pack_version: "x", n: Number.NaN },
          null,
          { fields: { n: "number" } }
        ),
      /n number required/
    )
    assert.throws(
      () =>
        shape.loadPack(
          { pack_version: "x", n: Number.POSITIVE_INFINITY },
          null,
          { fields: { n: "number" } }
        ),
      /n number required/
    )
  })

  it("accepts 0 as a required number and skips an unknown field rule (edge)", () => {
    const shape = require(shapePath)
    const pack = { pack_version: "x", n: 0, extra: "ok" }
    assert.equal(
      shape.loadPack(pack, null, { fields: { n: "number", extra: "string" } }),
      pack
    )
  })

  it("cash and entry wrappers keep their field checks (expected)", () => {
    assert.throws(() => cash.loadCashPack({ pack_version: "x" }), /countries/)
    assert.throws(
      () => cash.loadCashPack({ pack_version: "x", countries: {} }),
      /default_cash_operator/
    )
    assert.throws(() => entry.loadPack({ pack_version: "x" }), /regimes/)
    assert.ok(cash.loadCashPack().pack_version)
    assert.ok(Array.isArray(entry.loadPack().regimes))
  })
})

describe("normalizeCountry", () => {
  it("maps exact, alias, and case-fold keys (expected)", () => {
    const shape = require(shapePath)
    const map = { Canada: "canada", Portugal: "schengen" }
    const aliases = { gibraltar: "gibraltar" }
    assert.equal(shape.normalizeCountry("Canada", { map: map }), "canada")
    assert.equal(
      shape.normalizeCountry("Gibraltar", { map: map, aliases: aliases }),
      "gibraltar"
    )
    assert.equal(shape.normalizeCountry("CANADA", { map: map }), "canada")
    assert.equal(shape.normalizeCountry("portugal", { map: map }), "schengen")
  })

  it("builds an identity map from knownKeys when map is omitted (expected)", () => {
    const shape = require(shapePath)
    const keys = ["Canada", "UK territory"]
    const aliases = { gibraltar: "UK territory" }
    assert.equal(
      shape.normalizeCountry("Canada", { knownKeys: keys, aliases: aliases }),
      "Canada"
    )
    assert.equal(
      shape.normalizeCountry("gibraltar", { knownKeys: keys, aliases: aliases }),
      "UK territory"
    )
    assert.equal(
      shape.normalizeCountry("canada", { knownKeys: keys, aliases: aliases }),
      "Canada"
    )
  })

  it("prefers map over knownKeys (edge)", () => {
    const shape = require(shapePath)
    assert.equal(
      shape.normalizeCountry("Canada", {
        map: { Canada: "canada" },
        knownKeys: ["Canada"],
      }),
      "canada"
    )
  })

  it("returns empty for null, blank, and unknown values (error)", () => {
    const shape = require(shapePath)
    assert.equal(shape.normalizeCountry(null, { map: { Canada: "canada" } }), "")
    assert.equal(shape.normalizeCountry(undefined), "")
    assert.equal(shape.normalizeCountry("   ", { knownKeys: ["Canada"] }), "")
    assert.equal(shape.normalizeCountry("USA", { map: { Canada: "canada" } }), "")
    assert.equal(shape.normalizeCountry("France", { knownKeys: [] }), "")
    assert.equal(shape.normalizeCountry("France", { knownKeys: "Canada" }), "")
  })
})

describe("buildPrompt", () => {
  it("copies the cash and entry field bags (expected)", () => {
    const shape = require(shapePath)
    const cashPrompt = shape.buildPrompt({
      concern_key: "trip:t1:cash_order",
      deadline: "2026-09-26",
      remediation_days: 14,
      buffer_days: 3,
      title: "Order foreign cash",
      module: "budget",
      source: "trip",
      scope_id: "scopeB",
      detail: "Order foreign cash before sailing.",
      amount_bearing: false,
      pack_version: "2026.08.1",
      trip_id: "t1",
    })
    assert.equal(cashPrompt.module, "budget")
    assert.equal(cashPrompt.amount_bearing, false)
    assert.equal(cashPrompt.trip_id, "t1")

    const entryPrompt = shape.buildPrompt({
      concern_key: "entry:t1:canada:eta:trav1",
      deadline: "2026-09-28",
      remediation_days: 0,
      buffer_days: 0,
      title: "Verify entry requirements",
      module: "entry",
      source: "entry",
      traveler_id: "trav1",
      document_id: null,
      scope_id: "scopeK",
      authority: "check",
      pack_version: "2026.08.1",
      detail: "Checklist only.",
      offset_days: 0,
    })
    assert.equal(entryPrompt.source, "entry")
    assert.equal(entryPrompt.authority, "check")
    assert.equal(entryPrompt.document_id, null)
    assert.equal(entryPrompt.offset_days, 0)
  })

  it("caps detail at 1000 characters (edge)", () => {
    const shape = require(shapePath)
    const long = "x".repeat(1001)
    const prompt = shape.buildPrompt({ concern_key: "k", detail: long })
    assert.equal(prompt.detail.length, 1000)
    assert.equal(prompt.detail, "x".repeat(1000))
    const exact = shape.buildPrompt({ detail: "y".repeat(1000) })
    assert.equal(exact.detail.length, 1000)
  })

  it("leaves a missing or non-string detail unchanged (error)", () => {
    const shape = require(shapePath)
    assert.equal(shape.buildPrompt({ concern_key: "k" }).detail, undefined)
    assert.equal(shape.buildPrompt({ detail: 12 }).detail, 12)
    assert.deepEqual(shape.buildPrompt(), {})
    assert.deepEqual(shape.buildPrompt(null), {})
  })

  it("cash and entry prompt builders emit the shared bag (expected)", () => {
    const shape = require(shapePath)
    const cashPrompts = cash.buildCashOrderPrompt(
      { id: "escape1", scope_id: "scopeA", start: "2026-09-26" },
      { totals: [], by_country: [], pack_version: "2026.08.1" },
      { bank_order_scope_id: "scopeB" }
    )
    assert.equal(cashPrompts.length, 1)
    assert.deepEqual(
      cashPrompts[0],
      shape.buildPrompt({
        concern_key: cashPrompts[0].concern_key,
        deadline: cashPrompts[0].deadline,
        remediation_days: cashPrompts[0].remediation_days,
        buffer_days: cashPrompts[0].buffer_days,
        title: cashPrompts[0].title,
        module: cashPrompts[0].module,
        source: cashPrompts[0].source,
        scope_id: cashPrompts[0].scope_id,
        detail: cashPrompts[0].detail,
        amount_bearing: cashPrompts[0].amount_bearing,
        pack_version: cashPrompts[0].pack_version,
        trip_id: cashPrompts[0].trip_id,
      })
    )

    const entryPrompts = entry.buildEntryPrompts(
      { id: "escape1", scope_id: "scopeTrip", start: "2026-09-26" },
      [],
      [{ id: "trav1", nationality: "" }],
      [],
      entry.loadPack()
    )
    const needed = entryPrompts.find((p) =>
      String(p.concern_key).includes("nationality_needed")
    )
    assert.ok(needed)
    assert.deepEqual(needed, shape.buildPrompt(needed))
  })
})
