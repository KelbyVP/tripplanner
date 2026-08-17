/**
 * Pure cash planner tests — Brief 04.
 * Expected, edge, and error paths. No live PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import { spawnSync } from "node:child_process"
import { DAY_DEFS } from "../fixtures/reference-trip-data.js"
import {
  comparePacks,
  contentHash,
  loadJsonPack,
  defaultPaths,
} from "../../tools/sync-cash-defaults.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const cash = require(join(root, "pb/pb_hooks/cash_planner_lib.js"))
const entry = require(join(root, "pb/pb_hooks/entry_rules_lib.js"))
const reminders = require(join(root, "pb/pb_hooks/reminders_lib.js"))
const { buildTripPromptBundle } = require(
  join(root, "pb/pb_hooks/prompt_bundle_lib.js")
)
const cutover = require(join(root, "pb/pb_hooks/task_cutover_lib.js"))

const pack = cash.loadCashPack()

const trip = {
  id: "escape1",
  scope_id: "scopeA",
  start: "2026-09-26",
  end: "2026-10-12",
  reservation: "65851725",
}

describe("cash pack twin", () => {
  it("JSON and JS twin match (gate pattern)", () => {
    const { jsonPath, jsPath } = defaultPaths()
    const jsonPack = loadJsonPack(jsonPath)
    const jsPack = require(jsPath)
    const result = comparePacks(jsonPack, jsPack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
    assert.equal(jsonPack.pack_version, cash.ACTIVE_CASH_PACK_VERSION)
    assert.ok(contentHash(jsonPack).length === 64)
  })

  it("sync-cash-defaults exits 0", () => {
    const r = spawnSync(
      process.execPath,
      [join(root, "tools/sync-cash-defaults.mjs")],
      { encoding: "utf8" }
    )
    assert.equal(r.status, 0, r.stderr || r.stdout)
  })
})

describe("normalizeCashCountry (K17)", () => {
  it("maps Gibraltar alias to UK territory", () => {
    assert.equal(cash.normalizeCashCountry("Gibraltar"), "UK territory")
    assert.equal(cash.normalizeCashCountry("gibraltar"), "UK territory")
  })

  it("does not return entry regime ids", () => {
    assert.notEqual(cash.normalizeCashCountry("Canada"), "canada")
    assert.notEqual(cash.normalizeCashCountry("Portugal"), "schengen")
    assert.notEqual(cash.normalizeCashCountry("Gibraltar"), "gibraltar")
    // entry maps to regime ids
    assert.equal(entry.normalizeCountry("Canada"), "canada")
  })
})

describe("port day counts (K18)", () => {
  it("Escape DAY_DEFS expected counts", () => {
    const map = cash.portDaysByCountry(DAY_DEFS)
    assert.equal(map.Canada, 2)
    assert.equal(map.Portugal, 2)
    assert.equal(map["UK territory"], 1)
    assert.equal(map.Spain, 5)
    assert.equal(map.USA == null || map.USA === 0, true)
  })

  it("never counts embark", () => {
    const map = cash.portDaysByCountry([
      { kind: "embark", country: "USA" },
      { kind: "port", country: "Canada" },
    ])
    assert.equal(map.USA, undefined)
    assert.equal(map.Canada, 1)
  })
})

describe("pack knownKeys (C19)", () => {
  function francePack() {
    return {
      ...pack,
      countries: {
        ...pack.countries,
        France: {
          currency: "EUR",
          include_in_bank_order: true,
          denominations_pref: ["20", "10", "5"],
          lines: [
            {
              id: "taxi",
              category: "taxi",
              label: "Taxis",
              unit: "per_port_day",
              unit_amount: 20,
            },
          ],
          guidance: {},
        },
      },
    }
  }

  it("a country added to the cash pack reports nonzero port days", () => {
    const days = [
      { kind: "port", country: "France" },
      { kind: "port", country: "France" },
    ]
    const plans = cash.buildCashPlans({
      trip,
      days,
      pack: francePack(),
      opts: { scope_id: "scopeB", party_size: 1 },
    })
    const france = plans.find((p) => p.country === "France")
    assert.ok(france, "plan for new pack country")
    assert.equal(france.amount, 40)
  })

  it("portDaysByCountry counts a pack-only country when knownKeys is passed", () => {
    const days = [{ kind: "port", country: "France" }]
    assert.equal(cash.portDaysByCountry(days).France, undefined)
    assert.equal(cash.portDaysByCountry(days, ["France"]).France, 1)
  })

  it("KNOWN_COUNTRY_KEYS and pack.countries stay consistent", () => {
    const res = cash.assertCountryMapsConsistent(pack)
    assert.equal(res.ok, true, (res.issues || []).join("; "))
  })

  it("assertCountryMapsConsistent reports a pack country missing from the hardcoded map", () => {
    const res = cash.assertCountryMapsConsistent(francePack())
    assert.equal(res.ok, false)
    assert.ok(
      (res.issues || []).some((issue) => /France/.test(issue)),
      (res.issues || []).join("; ")
    )
  })

  it("assertCountryMapsConsistent reports a hardcoded key missing from the pack", () => {
    const countries = { ...pack.countries }
    delete countries.USA
    const res = cash.assertCountryMapsConsistent({ ...pack, countries })
    assert.equal(res.ok, false)
    assert.ok(
      (res.issues || []).some((issue) => /USA/.test(issue)),
      (res.issues || []).join("; ")
    )
  })
})

describe("allocateDenominations (K20)", () => {
  it("greedy 240 with 20/10/5 sums to 240", () => {
    const d = cash.allocateDenominations(240, ["20", "10", "5"])
    assert.equal(d["20"], 12)
    assert.equal(d["10"] || 0, 0)
    assert.equal(d["5"] || 0, 0)
    const sum =
      (d["20"] || 0) * 20 + (d["10"] || 0) * 10 + (d["5"] || 0) * 5
    assert.equal(sum, 240)
  })

  it("remainder keeps exact sum (unit leftover on 1)", () => {
    const d = cash.allocateDenominations(37, ["20", "10", "5"])
    let sum = 0
    for (const [note, count] of Object.entries(d)) {
      sum += Number(note) * count
    }
    assert.equal(sum, 37)
    assert.equal(d["20"], 1)
    assert.equal(d["10"], 1)
    assert.equal(d["5"], 1)
    assert.equal(d["1"], 2)
  })
})

describe("buildCashPlans", () => {
  it("builds Escape Scope B plans with party size", () => {
    const plans = cash.buildCashPlans({
      trip,
      days: DAY_DEFS,
      pack,
      opts: { scope_id: "scopeB", party_size: 2 },
    })
    const by = Object.fromEntries(plans.map((p) => [p.country, p]))
    assert.ok(by.Canada)
    assert.ok(by.Portugal)
    assert.ok(by["UK territory"])
    assert.ok(by.Spain)
    assert.equal(by.Canada.currency, "CAD")
    assert.equal(by.Canada.scope_id, "scopeB")
    assert.equal(by.Canada.party_size, 2)
    assert.ok(by.Canada.amount > 0)
    assert.equal(by.Canada.pack_version, pack.pack_version)
    // USA embark-only: no plan
    assert.equal(by.USA, undefined)
  })

  it("merge keeps user_edited plans unless forcePack", () => {
    const built = cash.buildCashPlans({
      trip,
      days: DAY_DEFS,
      pack,
      opts: { scope_id: "scopeB", party_size: 2 },
    })
    const canada = built.find((p) => p.country === "Canada")
    const edited = {
      ...canada,
      amount: 999,
      user_edited: true,
      lines: [{ id: "custom", amount: 999, source: "user" }],
    }
    const kept = cash.buildCashPlans({
      trip,
      days: DAY_DEFS,
      pack,
      opts: {
        scope_id: "scopeB",
        party_size: 2,
        existingPlans: [edited],
      },
    })
    const c2 = kept.find((p) => p.country === "Canada")
    assert.equal(c2.amount, 999)
    assert.equal(c2.user_edited, true)

    const forced = cash.buildCashPlans({
      trip,
      days: DAY_DEFS,
      pack,
      opts: {
        scope_id: "scopeB",
        party_size: 2,
        existingPlans: [edited],
        forcePack: true,
      },
    })
    const c3 = forced.find((p) => p.country === "Canada")
    assert.notEqual(c3.amount, 999)
    assert.equal(c3.user_edited, false)
  })

  it("requires scope_id", () => {
    assert.throws(
      () =>
        cash.buildCashPlans({
          trip,
          days: DAY_DEFS,
          pack,
          opts: {},
        }),
      /scope_id/
    )
  })
})

describe("summarizeForCashOrder + filter (K16)", () => {
  it("filters to bank_order_scope_ids only", () => {
    const plans = [
      {
        country: "Canada",
        currency: "CAD",
        amount: 100,
        scope_id: "scopeA",
      },
      {
        country: "Canada",
        currency: "CAD",
        amount: 200,
        scope_id: "scopeB",
      },
    ]
    const sum = cash.summarizeForCashOrder(plans, {
      bank_order_scope_ids: ["scopeB"],
    })
    assert.equal(sum.totals.length, 1)
    assert.equal(sum.totals[0].currency, "CAD")
    assert.equal(sum.totals[0].amount, 200)
  })

  it("rolls EUR PT+ES and omits USD by default", () => {
    const plans = cash.buildCashPlans({
      trip,
      days: DAY_DEFS,
      pack,
      opts: { scope_id: "scopeB", party_size: 2 },
    })
    const sum = cash.summarizeForCashOrder(plans, {
      bank_order_scope_ids: ["scopeB"],
      home_currency: "USD",
    })
    const byCur = Object.fromEntries(sum.totals.map((t) => [t.currency, t.amount]))
    assert.ok(byCur.CAD > 0)
    assert.ok(byCur.EUR > 0)
    assert.ok(byCur.GBP > 0)
    assert.equal(byCur.USD, undefined)
  })
})

describe("buildCashOrderPrompt (K15)", () => {
  it("returns empty without bank_order_scope_id", () => {
    assert.deepEqual(cash.buildCashOrderPrompt(trip, { totals: [] }, {}), [])
  })

  it("sets scope_id to bank scope and concern_key shape", () => {
    const plans = cash.buildCashPlans({
      trip,
      days: DAY_DEFS,
      pack,
      opts: { scope_id: "scopeB", party_size: 2 },
    })
    const sum = cash.summarizeForCashOrder(plans, {
      bank_order_scope_ids: ["scopeB"],
      pack_version: pack.pack_version,
    })
    const prompts = cash.buildCashOrderPrompt(trip, sum, {
      bank_order_scope_id: "scopeB",
    })
    assert.equal(prompts.length, 1)
    assert.equal(prompts[0].concern_key, "trip:escape1:cash_order")
    assert.equal(prompts[0].scope_id, "scopeB")
    assert.equal(prompts[0].module, "budget")
    assert.equal(prompts[0].remediation_days, 14)
    assert.equal(prompts[0].buffer_days, 3)
    assert.ok(prompts[0].detail.length <= 1000)
    assert.equal(prompts[0].amount_bearing, true)
    assert.ok(cash.isAmountBearingDetail(prompts[0].detail))
  })

  it("never puts amounts when bank scope equals trip primary", () => {
    const sum = {
      totals: [{ currency: "CAD", amount: 200 }],
      by_country: [{ country: "Canada", currency: "CAD", amount: 200 }],
    }
    const prompts = cash.buildCashOrderPrompt(trip, sum, {
      bank_order_scope_id: "scopeA", // same as trip.scope_id
    })
    assert.equal(prompts.length, 1)
    assert.equal(prompts[0].scope_id, "scopeA")
    assert.equal(prompts[0].amount_bearing, false)
    assert.equal(cash.isAmountBearingDetail(prompts[0].detail), false)
  })
})

describe("task_cutover_lib", () => {
  it("planTaskUpsert delete_then_create on cash_order scope mismatch", () => {
    const notice = {
      concern_key: "trip:t1:cash_order",
      scope_id: "scopeB",
      detail: "CAD 200",
      amount_bearing: true,
    }
    const plan = cutover.planTaskUpsert(
      { scope_id: "scopeA", state: "due" },
      notice
    )
    assert.equal(plan.action, "delete_then_create")
  })

  it("sanitize strips amount_bearing on trip primary", () => {
    const out = cutover.sanitizeCashOrderNotice(
      {
        concern_key: "trip:t1:cash_order",
        scope_id: "scopeA",
        detail: "CAD 200 (Canada)",
        amount_bearing: true,
      },
      "scopeA"
    )
    assert.equal(out.amount_bearing, false)
    assert.equal(cash.isAmountBearingDetail(out.detail), false)
  })
})

describe("resolveBankOrderScope", () => {
  it("prefers explicit id", () => {
    assert.equal(
      cash.resolveBankOrderScope({ bank_order_scope_id: "B" }, ["A", "C"], trip),
      "B"
    )
  })

  it("uses unique plan scope", () => {
    assert.equal(cash.resolveBankOrderScope({}, ["scopeB", "scopeB"], trip), "scopeB")
  })

  it("returns null when multi plan scopes", () => {
    assert.equal(cash.resolveBankOrderScope({}, ["scopeA", "scopeB"], trip), null)
  })
})

describe("ambiguous bank scope (C33)", () => {
  it("cash-order prompt still appears and names both banks", () => {
    const prompts = cash.buildCashOrderPrompt(
      trip,
      { totals: [] },
      { plan_scope_ids: ["bankA", "bankB"] }
    )
    assert.equal(prompts.length, 1)
    assert.equal(prompts[0].concern_key, "trip:escape1:cash_order")
    assert.match(prompts[0].detail, /bankA/)
    assert.match(prompts[0].detail, /bankB/)
    assert.match(prompts[0].detail, /ambiguous/i)
    assert.equal(prompts[0].amount_bearing, false)
    assert.equal(prompts[0].scope_id, trip.scope_id)
    assert.equal(cash.isAmountBearingDetail(prompts[0].detail), false)
  })

  it("one unique plan scope without bank_order_scope_id still returns empty", () => {
    assert.deepEqual(
      cash.buildCashOrderPrompt(trip, { totals: [] }, {
        plan_scope_ids: ["bankA", "bankA"],
      }),
      []
    )
  })

  it("no plan scopes still returns empty", () => {
    assert.deepEqual(
      cash.buildCashOrderPrompt(trip, { totals: [] }, { plan_scope_ids: [] }),
      []
    )
  })

  it("bundle emits cash_order when bank scope is ambiguous", () => {
    const bundle = buildTripPromptBundle(
      trip,
      DAY_DEFS,
      [],
      [],
      entry.loadPack(),
      {
        plan_scope_ids: ["bankA", "bankB"],
        cash_plans: [
          { country: "Canada", currency: "CAD", amount: 10, scope_id: "bankA" },
          { country: "Spain", currency: "EUR", amount: 20, scope_id: "bankB" },
        ],
      }
    )
    const cashP = bundle.find((p) => String(p.concern_key).includes("cash_order"))
    assert.ok(cashP, "cash_order prompt missing")
    assert.match(cashP.detail, /bankA/)
    assert.match(cashP.detail, /bankB/)
    assert.equal(cashP.amount_bearing, false)
  })
})

describe("reconcileCashPlans", () => {
  it("matches cash expenses by country/currency/scope", () => {
    const plans = [
      {
        country: "Canada",
        currency: "CAD",
        amount: 200,
        scope_id: "scopeB",
      },
    ]
    const expenses = [
      {
        id: "e1",
        payment_method: "cash",
        country: "Canada",
        currency: "CAD",
        amount: 50,
        scope_id: "scopeB",
      },
      {
        id: "e2",
        payment_method: "card",
        country: "Canada",
        currency: "CAD",
        amount: 90,
        scope_id: "scopeB",
      },
    ]
    const r = cash.reconcileCashPlans(plans, expenses, {})
    assert.equal(r.rows.length, 1)
    assert.equal(r.rows[0].actual, 50)
    assert.equal(r.rows[0].delta, -150)
  })

  it("unallocated without country", () => {
    const r = cash.reconcileCashPlans(
      [{ country: "Canada", currency: "CAD", amount: 10, scope_id: "B" }],
      [{ id: "x", payment_method: "cash", amount: 5, currency: "CAD", scope_id: "B" }],
      {}
    )
    assert.equal(r.unallocated.length, 1)
  })
})

describe("relative builder no cash_order", () => {
  it("buildRelativeTripPrompts excludes cash_order", () => {
    const prompts = reminders.buildRelativeTripPrompts(trip)
    assert.ok(prompts.every((p) => !String(p.concern_key).includes("cash_order")))
    assert.ok(prompts.some((p) => p.concern_key.endsWith(":checkin")))
  })
})

describe("buildTripPromptBundle cash order", () => {
  it("order is relative → cash_order → passport → entry when cashOpts set", () => {
    const plans = cash.buildCashPlans({
      trip,
      days: DAY_DEFS,
      pack,
      opts: { scope_id: "scopeB", party_size: 2 },
    })
    const bundle = buildTripPromptBundle(
      trip,
      DAY_DEFS,
      [],
      [],
      entry.loadPack(),
      {
        bank_order_scope_id: "scopeB",
        cash_plans: plans,
        pack_version: pack.pack_version,
      }
    )
    const keys = bundle.map((p) => p.concern_key)
    const cashIdx = keys.findIndex((k) => k.includes("cash_order"))
    const checkinIdx = keys.findIndex((k) => k.endsWith(":checkin"))
    assert.ok(cashIdx >= 0)
    assert.ok(checkinIdx >= 0)
    assert.ok(checkinIdx < cashIdx)
    assert.equal(bundle[cashIdx].scope_id, "scopeB")
  })

  it("without cashOpts emits no cash_order", () => {
    const bundle = buildTripPromptBundle(
      trip,
      DAY_DEFS,
      [],
      [],
      entry.loadPack()
    )
    assert.ok(bundle.every((p) => !String(p.concern_key).includes("cash_order")))
  })
})
