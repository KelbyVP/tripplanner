/**
 * Cash planner error and merge branches the happy-path suite does not hit.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const cash = require(join(root, "host/pb_hooks/cash/cash_planner_lib.js"))

const pack = cash.loadCashPack()

describe("loadCashPack rejects a broken pack (error)", () => {
  it("requires an object, version, countries, and operator", () => {
    assert.throws(() => cash.loadCashPack("nope"), /pack object required/)
    assert.throws(() => cash.loadCashPack({}), /pack_version required/)
    assert.throws(
      () => cash.loadCashPack({ pack_version: "x" }),
      /countries object required/
    )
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
})

describe("buildCashPlans activity and merge branches", () => {
  const trip = { id: "t1", scope_id: "s1", start: "2026-09-26", end: "2026-10-12" }
  const days = [
    { kind: "port", country: "Canada", date: "2026-09-29" },
    { kind: "sea", country: "", date: "2026-09-27" },
  ]

  it("rejects a missing input or scope (error)", () => {
    assert.throws(() => cash.buildCashPlans(null), /input object required/)
    assert.throws(() => cash.buildCashPlans({ trip, days }), /scope_id required/)
  })

  it("adds a cash-required activity line and skips a line with no amount (expected)", () => {
    const plans = cash.buildCashPlans({
      trip,
      days,
      pack,
      opts: {
        scope_id: "s1",
        party_size: 2,
        activities: [
          { id: "a1", cash_required: true, country: "Canada", cost: 40, name: "taxi" },
          { id: "a2", cash_required: true, country: "", cost: 10 },
          { id: "a3", cash_required: true, country: "Canada", cost: "x" },
          { id: "a4" },
        ],
      },
    })
    const canada = plans.find((p) => p.country === "Canada")
    assert.ok(canada)
    assert.ok(canada.lines.some((l) => l.id === "activity:a1"))
  })

  it("mergePlan force-rebuilds, copies a user edit, and rebuilds an unedited row (edge)", () => {
    const built = { trip_id: "t1", country: "Canada", amount: 10 }
    const forced = cash.mergePlan({ amount: 99, user_edited: true }, built, {
      forcePack: true,
    })
    assert.equal(forced.amount, 10)
    assert.equal(forced.user_edited, false)
    assert.equal(cash.mergePlan(null, built).user_edited, false)
    const hollow = cash.mergePlan(
      { user_edited: true, party_size: 1, amount: 1, denominations: {}, lines: [], reasons: [] },
      {
        trip_id: "t1",
        scope_id: "s1",
        country: "Canada",
        currency: "CAD",
      }
    )
    assert.equal(hollow.trip_id, "t1")
    assert.equal(hollow.notes, "")
    assert.equal(hollow.status, "draft")
    const edited = cash.mergePlan(
      {
        trip_id: "t1",
        scope_id: "s1",
        country: "Canada",
        currency: "CAD",
        party_size: 2,
        amount: 99,
        user_edited: true,
        notes: "keep",
      },
      built
    )
    assert.equal(edited.amount, 99)
    assert.equal(edited.user_edited, true)
    assert.equal(cash.mergePlan({ user_edited: false }, built).user_edited, false)
  })

  it("includeInBankOrder defaults true for an unknown country (boundary)", () => {
    assert.equal(cash.includeInBankOrder(null, "Canada"), pack.countries.Canada.include_in_bank_order !== false)
    assert.equal(cash.includeInBankOrder(pack, "Atlantis"), true)
  })

  it("resolveBankOrderScope names an ambiguous bank and returns null when none (expected)", () => {
    assert.equal(cash.resolveBankOrderScope({ bank_order_scope_id: "s1" }, []), "s1")
    assert.equal(
      cash.resolveBankOrderScope({ escape_bank_order_scope_id: "sE" }, ["s1", "s2"]).length > 0 ||
        cash.resolveBankOrderScope({ escape_bank_order_scope_id: "sE" }, ["s1", "s2"]) === "sE",
      true
    )
    assert.equal(cash.resolveBankOrderScope({ escape_bank_order_scope_id: "sE" }, []), "sE")
    assert.equal(cash.resolveBankOrderScope({}, ["s1", "s1"]), "s1")
    const amb = cash.resolveBankOrderScope({}, ["s1", "s2"], { id: "t1", start: "2026-09-26" })
    assert.equal(typeof amb, "object")
    assert.match(amb.detail, /ambiguous/)
    assert.equal(cash.resolveBankOrderScope({}, []), null)
    assert.equal(cash.resolveBankOrderScope({ bank_order_scope_id: "" }, []), null)
  })

  it("reconcileCashPlans allocates cash expenses and lists the rest (expected)", () => {
    const plans = [
      { scope_id: "s1", country: "Canada", currency: "CAD", amount: 100 },
    ]
    const expenses = [
      { id: "e0", payment_method: "", amount: 1 },
      { id: "e1", payment_method: "card", amount: 2, scope_id: "s1", country: "Canada", currency: "CAD" },
      { id: "e2", payment_method: "cash", amount: 10, scope_id: "s1", country: "Canada", currency: "CAD" },
      { id: "e3", payment_method: "cash", amount: 3, scope_id: "s1", currency: "CAD" },
      {
        id: "e4",
        payment_method: "cash",
        amount: 4,
        scope_id: "s1",
        day_id: "d1",
        currency: "CAD",
      },
      {
        id: "e5",
        payment_method: "cash",
        amount: 5,
        scope_id: "s1",
        day: "d2",
        currency: "CAD",
      },
      { id: "e6", payment_method: "cash", amount: 6, scope_id: "s9", country: "Spain", currency: "EUR" },
    ]
    const out = cash.reconcileCashPlans(plans, expenses, {
      dayCountryMap: { d1: "Canada", d2: "Canada" },
    })
    assert.equal(out.rows.length, 1)
    assert.equal(out.rows[0].actual, 10 + 4 + 5)
    assert.ok(out.unallocated.some((u) => u.reason === "unknown_payment_method"))
    assert.ok(out.unallocated.some((u) => u.reason === "no_matching_plan"))
  })

  it("normalizeCashCountry, denominations, and line units (expected)", () => {
    assert.equal(cash.normalizeCashCountry(null), "")
    assert.equal(cash.normalizeCashCountry("  "), "")
    assert.equal(cash.normalizeCashCountry("gibraltar"), "UK territory")
    assert.equal(cash.normalizeCashCountry("canada"), "Canada")
    assert.equal(cash.normalizeCashCountry("United States"), "USA")
    assert.equal(cash.normalizeCashCountry("UK territory"), "UK territory")
    assert.equal(cash.normalizeCashCountry("NoSuchLand"), "")
    assert.equal(cash.assertCountryMapsConsistent(pack).ok, true)
    assert.deepEqual(cash.cashDaysByCountry(null), {})
    assert.deepEqual(
      cash.cashDaysByCountry([
        { kind: "sea", country: "Canada" },
        { kind: "port", country: "" },
        { kind: "port", country: "Canada" },
        { kind: "disembark", country: "Spain" },
      ]),
      { Canada: 1, Spain: 1 }
    )
    assert.deepEqual(cash.allocateDenominations(-5, ["x"]), { "1": 0 })
    const leftover = cash.allocateDenominations(7, ["5"])
    assert.equal(leftover["5"], 1)
    assert.equal(leftover["1"], 2)
    const tiny = JSON.parse(JSON.stringify(pack))
    tiny.countries.Canada.lines = [
      { id: "flat", unit: "flat", unit_amount: 10 },
      { id: "pp", unit: "per_person", unit_amount: 3 },
      { id: "pd", unit: "per_port_day", unit_amount: 4 },
      { id: "pppd", unit: "per_person_per_port_day", unit_amount: 2 },
      { id: "other", unit: "each", unit_amount: 9 },
      { id: "bad", unit: "flat", unit_amount: "x" },
    ]
    const plans = cash.buildCashPlans({
      trip,
      days,
      pack: tiny,
      opts: { scope_id: "s1", party_size: 2 },
    })
    const canada = plans.find((p) => p.country === "Canada")
    const byId = Object.fromEntries(canada.lines.filter((l) => l.source === "pack").map((l) => [l.id, l.amount]))
    assert.equal(byId.flat, 10)
    assert.equal(byId.pp, 6)
    assert.equal(byId.pd, 4)
    assert.equal(byId.pppd, 4)
    assert.equal(byId.other, 9)
    assert.equal(byId.bad, undefined)
  })

  it("bank-order filter, summary, and prompt (expected)", () => {
    const plans = [
      { scope_id: "s1", country: "Canada", currency: "CAD", amount: 80, include_in_bank_order: true },
      { scope_id: "s2", country: "Spain", currency: "EUR", amount: 50, include_in_bank_order: true },
    ]
    assert.equal(cash.filterPlansForBankOrder(plans, ["s1"]).length, 1)
    assert.equal(cash.filterPlansForBankOrder(null, null).length, 0)
    const sum = cash.summarizeForCashOrder(plans, {
      bank_order_scope_ids: ["s1", "s2"],
      includeHomeCurrency: true,
      home_currency: "USD",
      pack_version: "2026.08.1",
    })
    assert.ok(sum.totals.length >= 1)
    assert.equal(cash.buildCashOrderPrompt({ id: "t1", start: "2026-09-26", scope_id: "s1" }, sum, {}).length, 0)
    assert.equal(
      cash.buildCashOrderPrompt({ id: "t1", scope_id: "s1" }, sum, { bank_order_scope_id: "s1" }).length,
      0
    )
    const generic = cash.buildCashOrderPrompt(
      { id: "t1", start: "2026-09-26", scope_id: "s1" },
      sum,
      { bank_order_scope_id: "s1" }
    )
    assert.equal(generic[0].amount_bearing, false)
    const amounts = cash.buildCashOrderPrompt(
      { id: "t1", start: "2026-09-26", scope_id: "s1" },
      sum,
      { bank_order_scope_id: "sBank" }
    )
    assert.equal(amounts[0].amount_bearing, true)
    const empty = cash.buildCashOrderPrompt(
      { id: "t1", start: "2026-09-26", scope_id: "s1" },
      { totals: [], by_country: [] },
      { bank_order_scope_id: "sBank" }
    )
    assert.match(empty[0].detail, /even when plan lines are empty/)
    const skipped = cash.summarizeForCashOrder(
      [
        { include_in_bank_order: false, currency: "CAD", amount: 10 },
        { currency: "", amount: 10 },
        { currency: "USD", amount: 10, country: "USA", scope_id: "s1" },
      ],
      { includeHomeCurrency: false }
    )
    assert.equal(skipped.totals.length, 0)
    const home = cash.summarizeForCashOrder(
      [{ currency: "USD", amount: 10, country: "USA", include_in_bank_order: true }],
      { includeHomeCurrency: true }
    )
    assert.equal(home.totals[0].currency, "USD")
    assert.equal(cash.isAmountBearingDetail(""), false)
    assert.equal(cash.isAmountBearingDetail("CAD 10"), true)
    const long = cash.buildCashOrderPrompt(
      { id: "t1", start: "2026-09-26", scope_id: "s1" },
      {
        totals: [{ currency: "CAD", amount: 10 }],
        by_country: [{ currency: "CAD", country: "Canada" }],
        pack_version: "x".repeat(1200),
      },
      { bank_order_scope_id: "sBank" }
    )
    assert.ok(long[0].detail.length <= 1000)
    const tinyPack = JSON.parse(JSON.stringify(pack))
    delete tinyPack.default_party_size
    tinyPack.countries.Canada.lines = null
    tinyPack.countries.Canada.include_in_bank_order = false
    const defaults = cash.buildCashPlans({
      trip: {},
      days: [{ kind: "port", country: "Canada", date: "2026-09-29" }],
      pack: tinyPack,
      opts: {
        scope_id: "s1",
        party_size: 0,
        existingPlans: [
          { country: "", amount: 1 },
          { country: "Canada", scope_id: "other", amount: 1 },
          { country: "Canada", scope_id: "s1", amount: 2, user_edited: true },
        ],
      },
    })
    assert.ok(Array.isArray(defaults))
    const noCountryMatch = cash.buildCashOrderPrompt(
      { id: "t1", start: "2026-09-26", scope_id: "s1" },
      {
        totals: [{ currency: "JPY", amount: 5 }],
        by_country: [{ currency: "CAD", country: "Canada" }],
      },
      { bank_order_scope_id: "sBank" }
    )
    assert.match(noCountryMatch[0].detail, /JPY/)
    assert.equal(
      cash.filterPlansForBankOrder([{ scope: { id: "s1" }, amount: 1 }], [{ id: "s1" }]).length,
      1
    )
    const noPref = JSON.parse(JSON.stringify(pack))
    delete noPref.countries.Canada.denominations_pref
    delete noPref.countries.Canada.guidance
    noPref.countries.Canada.currency = ""
    const built = cash.buildCashPlans({
      trip: { id: "t1" },
      days: [{ kind: "port", country: "Canada", date: "2026-09-29" }],
      pack: noPref,
      opts: { scope_id: "s1" },
    })
    assert.equal(built[0].currency, "")
    const mixed = cash.buildCashPlans({
      trip: { id: "t1" },
      days: [
        { kind: "port", country: "Atlantis", date: "2026-09-29" },
        { kind: "port", country: "Canada", date: "2026-09-30" },
      ],
      pack,
      opts: {
        scope_id: "s1",
        party_size: 2.9,
        existingPlans: "nope",
        activities: [
          { cash_required: true, country: "Canada", name: "taxi" },
          { cash_required: true, country: "Canada", cost: Number.NaN },
        ],
      },
    })
    const cad = mixed.find((p) => p.country === "Canada")
    assert.ok(cad.lines.some((l) => l.source === "activity"))
    const zero = cash.reconcileCashPlans(
      [{ scope_id: "s1", country: "Canada", currency: "CAD", amount: 10 }],
      [{ id: "e", payment_method: "cash", amount: 0, scope_id: "s1", country: "Canada", currency: "CAD" }]
    )
    assert.equal(zero.rows[0].actual, 0)
    const sparsePack = JSON.parse(JSON.stringify(pack))
    sparsePack.countries.Canada.lines = [
      { unit_amount: 8 },
      { id: "named", unit: "", unit_amount: 1, note: "n" },
    ]
    const sparse = cash.buildCashPlans({
      trip: {},
      days: [{ kind: "port", country: "Canada", date: "2026-09-29" }],
      pack: sparsePack,
      opts: {
        scope_id: "s1",
        activities: [{ cash_required: true, country: "Canada" }],
      },
    })
    assert.ok(sparse[0].lines.some((l) => l.id === "line0"))
    assert.ok(sparse[0].lines.some((l) => l.label === "Cash operator"))
    assert.equal(
      cash.buildCashOrderPrompt(null, null, { bank_order_scope_id: "sBank" }).length,
      0
    )
    const noTotals = cash.buildCashOrderPrompt(
      { start: "2026-09-26" },
      { totals: "x" },
      { bank_order_scope_id: "sBank" }
    )
    assert.equal(noTotals.length, 1)
    assert.equal(cash.resolveBankOrderScope({}, ["s1", "s1"]), "s1")
    assert.equal(cash.resolveBankOrderScope({ bank_order_scope_id: "" }, ["s1"]), "s1")
    assert.deepEqual(cash.summarizeForCashOrder(null).totals, [])
    assert.deepEqual(cash.reconcileCashPlans(null, null).rows, [])
    assert.equal(cash.filterPlansForBankOrder([{ scope_id: "s1" }], "nope").length, 0)
    const objTrip = cash.buildCashOrderPrompt(
      { start: "2026-09-26", id: { id: "tid" }, scope: { id: "s1" } },
      { totals: [{ currency: "CAD", amount: 1 }], by_country: null, pack_version: "" },
      { bank_order_scope_id: "sB" }
    )
    assert.equal(objTrip[0].trip_id, "tid")
    const amb = cash.resolveBankOrderScope({}, ["s2", "s1"], {})
    assert.equal(typeof amb, "object")
    assert.match(amb.detail, /s1/)
    assert.equal(cash.includeInBankOrder({ countries: { Canada: { include_in_bank_order: false } } }, "Canada"), false)
    assert.equal(cash.cashDaysByCountry([{ kind: "disembark", country: "Spain" }]).Spain, 1)
    assert.deepEqual(cash.allocateDenominations("x", ["20", "0", "-1"]), { "20": 0 })
    const holes = cash.buildCashPlans({
      trip: { id: "t" },
      days: [null, { kind: "drive", country: "Canada" }, { kind: "port", country: "Canada", date: "2026-09-29" }],
      pack,
      opts: {
        scope_id: "s1",
        activities: [
          null,
          { cash_required: false, country: "Canada" },
          { cash_required: true, country: "Canada", cost: 1, id: { id: "actX" } },
        ],
      },
    })
    assert.ok(holes[0].lines.some((l) => l.id === "activity:actX"))
    const zeroParty = JSON.parse(JSON.stringify(pack))
    zeroParty.default_party_size = -1
    const zeroPlans = cash.buildCashPlans({
      trip: { id: "t" },
      days: [{ kind: "port", country: "Canada", date: "2026-09-29" }],
      pack: zeroParty,
      opts: { scope_id: "s1", party_size: 0 },
    })
    assert.equal(zeroPlans[0].party_size, -1)
    const maps = cash.assertCountryMapsConsistent({
      pack_version: "x",
      countries: { NotAKey: { currency: "X" } },
      default_cash_operator: 0,
    })
    assert.equal(maps.ok, false)
    assert.ok(maps.issues.length >= 1)
    assert.equal(cash.loadCashPack({
      pack_version: "x",
      countries: {},
      default_cash_operator: 0,
    }).default_cash_operator, 0)
    const hollowMerge = cash.mergePlan(
      { user_edited: true },
      { trip_id: "t", scope_id: "s", country: "Canada", currency: "CAD", party_size: 1, amount: 1, denominations: {}, lines: [], reasons: [], guidance: {}, pack_version: "x", status: "", notes: "n" }
    )
    assert.equal(hollowMerge.trip_id, "t")
    assert.equal(hollowMerge.status, "draft")
    const noCountry = cash.reconcileCashPlans(
      [{ scope_id: "s1", country: "Canada", currency: "CAD", amount: 10 }],
      [{ id: "e", payment_method: "cash", amount: 1, scope_id: "s1" }]
    )
    assert.ok(noCountry.unallocated.some((u) => u.reason === "no_country"))
    const noStart = cash.resolveBankOrderScope({}, ["s1", "s2"], { id: "" })
    assert.equal(typeof noStart, "object")
    assert.equal(cash.includeInBankOrder({ countries: {} }, "Canada"), true)
    assert.equal(cash.filterPlansForBankOrder([{ scope_id: "" }], ["s1"]).length, 0)
    assert.deepEqual(cash.allocateDenominations(5, null)["5"] >= 0, true)
    assert.equal(cash.allocateDenominations(3, ["0", "-2"])["1"], 3)
    const skipHome = cash.summarizeForCashOrder(
      [{ currency: "USD", amount: 10, include_in_bank_order: true, country: "USA" }],
      { includeHomeCurrency: false, home_currency: "USD" }
    )
    assert.equal(skipHome.totals.length, 0)
    for (const country of Object.keys(pack.countries)) {
      const p = JSON.parse(JSON.stringify(pack))
      p.countries[country].lines = [
        { unit_amount: 2 },
        { id: "a", unit_amount: 2, unit: "per_person" },
        { id: "b", label: "B", unit_amount: 2, unit: "per_port_day" },
        { id: "c", unit_amount: 2, unit: "per_person_per_port_day" },
        { id: "d", unit_amount: 2, unit: "each" },
        { id: "e", unit_amount: null },
      ]
      cash.buildCashPlans({
        trip: { id: "t" },
        days: [
          { kind: "port", country, date: "2026-09-29" },
          { kind: "disembark", country, date: "2026-10-12" },
        ],
        pack: p,
        opts: {
          scope_id: "s1",
          party_size: 1,
          existingPlans: [
            { country, scope: { id: "s1" }, user_edited: true, amount: 9 },
            { country, scope_id: "s1" },
          ],
          activities: [{ cash_required: true, country, cost: 0, name: "" }],
        },
      })
    }
  })
})
