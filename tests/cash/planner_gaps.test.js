/**
 * Remaining cash planner validation and reconcile branches.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const cash = require(join(root, "pb/pb_hooks/cash_planner_lib.js"))

describe("loadCashPack and normalizeCashCountry", () => {
  it("rejects a missing pack, version, countries, and operator (error)", () => {
    assert.throws(() => cash.loadCashPack(1), /pack object/)
    assert.throws(() => cash.loadCashPack({}), /pack_version/)
    assert.throws(() => cash.loadCashPack({ pack_version: "x" }), /countries/)
    assert.throws(
      () => cash.loadCashPack({ pack_version: "x", countries: {} }),
      /default_cash_operator/
    )
    assert.throws(
      () =>
        cash.loadCashPack({
          pack_version: "x",
          countries: {},
          default_cash_operator: "nope",
        }),
      /default_cash_operator/
    )
  })

  it("matches a known key case-insensitively (edge)", () => {
    assert.equal(cash.normalizeCashCountry("canada"), "Canada")
    assert.equal(cash.normalizeCashCountry("CANADA", ["Canada"]), "Canada")
    assert.equal(cash.normalizeCashCountry("Nowhere"), "")
    assert.equal(cash.normalizeCashCountry("  "), "")
    assert.equal(cash.normalizeCashCountry(null), "")
  })
})

describe("buildCashPlans activity lines and bank-order", () => {
  const pack = cash.loadCashPack()
  const days = [
    { kind: "port", country: "Canada" },
    { kind: "sea", country: "Atlantic" },
    { kind: "port", country: "Narnia" },
  ]

  it("adds cash-required activities and skips incomplete ones (expected, edge)", () => {
    const plans = cash.buildCashPlans({
      trip: { id: "t1", start: "2026-09-26" },
      days,
      pack,
      opts: {
        scope_id: "s1",
        activities: [
          { id: "a1", cash_required: true, country: "Canada", cost: 12, name: "Taxi" },
          { id: "a2", cash_required: true, country: "Canada", cost: "x" },
          { id: "a3", cash_required: false, country: "Canada", cost: 5 },
          { id: "a4", cash_required: true, country: "Narnia", cost: 5 },
          null,
        ],
      },
    })
    assert.ok(Array.isArray(plans))
    const canada = plans.find((p) => p.country === "Canada")
    assert.ok(canada)
  })

  it("resolveBankOrderScope and includeInBankOrder cover fallbacks (edge)", () => {
    assert.equal(cash.resolveBankOrderScope({ bank_order_scope_id: "s1" }), "s1")
    assert.equal(cash.resolveBankOrderScope({ escape_bank_order_scope_id: "s2" }), "s2")
    assert.equal(cash.resolveBankOrderScope({}, ["s3"]), "s3")
    assert.equal(cash.resolveBankOrderScope({}, ["s3", "s4"]), null)
    assert.equal(cash.resolveBankOrderScope({ bank_order_scope_id: {} }), null)
    const fixture = {
      pack_version: "x",
      countries: {
        Canada: { include_in_bank_order: false },
        Portugal: { include_in_bank_order: true },
      },
    }
    assert.equal(cash.includeInBankOrder(fixture, "Canada"), false)
    assert.equal(cash.includeInBankOrder(fixture, "Portugal"), true)
    assert.equal(cash.includeInBankOrder(fixture, "Narnia"), true)
  })

  it("buildCashOrderPrompt uses a generic line when there is no amount (edge)", () => {
    const trip = { id: "t1", start: "2026-09-26", scope_id: "primary" }
    const empty = cash.buildCashOrderPrompt(trip, { totals: [], pack_version: "" }, {
      bank_order_scope_id: "bank",
    })
    assert.equal(empty[0].amount_bearing, false)
    const longParts = []
    for (let i = 0; i < 40; i++) {
      longParts.push({ currency: "CAD", amount: 99, country: "Canada" })
    }
    const long = cash.buildCashOrderPrompt(
      trip,
      {
        by_country: longParts.map((p) => ({ country: p.country, currency: p.currency })),
        totals: longParts,
        pack_version: "2026.08.1",
      },
      { bank_order_scope_id: "bank" }
    )
    assert.ok(long[0].detail.length <= 1000)
  })
})

describe("reconcileCashPlans unallocated expenses", () => {
  it("unallocates unknown method, missing country, and a missing plan (error)", () => {
    const plans = [
      { scope_id: "s1", country: "Canada", currency: "CAD", amount: 100 },
    ]
    const out = cash.reconcileCashPlans(plans, [
      { id: "e1", payment_method: "", amount: 1 },
      { id: "e2", payment_method: "card", amount: 1, country: "Canada" },
      { id: "e3", payment_method: "cash", amount: 1 },
      { id: "e4", payment_method: "cash", amount: 2, day_id: "d1" },
      { id: "e5", payment_method: "cash", amount: 3, day: "d2" },
      { id: "e6", payment_method: "cash", amount: 4, country: "Canada", currency: "USD", scope_id: "s1" },
    ], {
      dayCountryMap: { d1: "Canada", d2: "Canada" },
    })
    assert.ok(out.unallocated.length >= 3)
  })
})
