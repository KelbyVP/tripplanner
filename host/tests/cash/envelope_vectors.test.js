/**
 * Golden cash envelopes. The same vectors.json is what the Qt money model
 * asserts, so a country total that drifts on one side fails here.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { validatePack as validateRates } from "../../tools/sync-currency-rates.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const cash = require(join(root, "host/pb_hooks/cash/cash_planner_lib.js"))
const vectors = JSON.parse(readFileSync(join(root, "kit/data/cash_defaults/vectors.json"), "utf8"))
const rates = require(join(root, "host/pb_hooks/currency_rates_pack.js"))

function linesOf(plan) {
  const out = {}
  for (const line of plan.lines || []) {
    out[line.category] = (out[line.category] || 0) + Number(line.amount)
  }
  return out
}

function foreignPlans(days) {
  const plans = cash.buildCashPlans({
    trip: { id: "vector" },
    days,
    opts: { scope_id: "vector", party_size: vectors.party_size },
  })
  return plans.filter((plan) => plan.currency !== "USD" && plan.amount !== 0)
}

describe("cash envelope vectors", () => {
  for (const item of vectors.cases) {
    it(item.id + " matches the pack lines (expected)", () => {
      const plans = foreignPlans(item.days)
      assert.equal(plans.length, item.envelopes.length, item.id)
      for (const want of item.envelopes) {
        const got = plans.find((plan) => plan.country === want.country)
        assert.ok(got, item.id + " " + want.country)
        assert.equal(got.currency, want.currency)
        assert.equal(got.amount, want.amount)
        assert.deepEqual(linesOf(got), want.lines)
      }
      const totals = {}
      for (const plan of plans) totals[plan.currency] = (totals[plan.currency] || 0) + plan.amount
      assert.deepEqual(totals, item.currency_totals)
    })
  }

  it("refuses a quote that names both rates (error)", () => {
    const pack = JSON.parse(JSON.stringify(rates))
    pack.quotes.CAD = { per_usd: 1.35, usd_per_unit: 0.7 }
    assert.match(validateRates(pack).issues.join("|"), /needs one positive/)
    assert.equal(validateRates(rates).ok, true, validateRates(rates).issues.join("; "))
  })

  it("refuses a tip with no mode (boundary)", () => {
    const pack = JSON.parse(JSON.stringify(rates))
    pack.tipping.USD.taxi = { etiquette: "none" }
    assert.match(validateRates(pack).issues.join("|"), /has no mode/)
    assert.deepEqual(validateRates(null).issues, ["missing pack"])
  })
})
