/**
 * Brief 04 cash planner integration — K21 cutover + Scope B privacy.
 * Requires live PB via TP_URL / TP_ADMIN_* (verify.ps1 sets these).
 * Uses lightweight fixtures (does not re-seed full reference trip).
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import PocketBase from "pocketbase"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import { DAY_DEFS, PASSWORD } from "../fixtures/reference-trip-data.js"
import { upsertTaskByPlan } from "../../tools/task-upsert-sdk.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const cash = require(join(root, "pb/pb_hooks/cash_planner_lib.js"))
const entry = require(join(root, "pb/pb_hooks/entry_rules_lib.js"))
const { buildTripPromptBundle } = require(
  join(root, "pb/pb_hooks/prompt_bundle_lib.js")
)

const URL = process.env.TP_URL
const EMAIL = process.env.TP_ADMIN_EMAIL
const PASS = process.env.TP_ADMIN_PASSWORD
const hasPb = Boolean(URL && EMAIL && PASS)

function errText(e) {
  return (e?.message || "") + " " + JSON.stringify(e?.response ?? {})
}

describe("cash planner integration (Brief 04)", { skip: !hasPb }, () => {
  /** @type {PocketBase} */
  let pb
  let stamp
  let kelby
  let clint
  let scopeA
  let scopeB
  let scopeC
  let trip

  before(async () => {
    pb = new PocketBase(URL)
    pb.autoCancellation(false)
    await pb.collection("_superusers").authWithPassword(EMAIL, PASS)
    stamp = Math.random().toString(36).slice(2, 10)

    const mkUser = async (key) => {
      try {
        return await pb.collection("users").create({
          email: `cash-${key}-${stamp}@tripplanner.test`,
          password: PASSWORD,
          passwordConfirm: PASSWORD,
          emailVisibility: true,
          verified: true,
          display_name: `Cash ${key}`,
        })
      } catch (e) {
        assert.fail("user create " + key + ": " + errText(e))
      }
    }
    kelby = await mkUser("kelby")
    clint = await mkUser("clint")

    scopeA = await pb.collection("scopes").create({
      label: `cash-trip-${stamp}`,
      members: [kelby.id, clint.id],
      editors: [kelby.id, clint.id],
      owners: [kelby.id],
      enabled_modules: ["timeline", "budget"],
    })
    trip = await pb.collection("trips").create({
      scope: scopeA.id,
      created_by: kelby.id,
      type: "cruise",
      name: `Cash Escape ${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
      reservation: "65851725",
      ship: "Norwegian Escape",
    })
    await pb.collection("scopes").update(scopeA.id, { trip: trip.id })

    scopeB = await pb.collection("scopes").create({
      label: `Kelby & Jill cash ${stamp}`,
      trip: trip.id,
      members: [kelby.id],
      editors: [kelby.id],
      owners: [kelby.id],
      enabled_modules: ["budget", "wardrobe"],
    })
    scopeC = await pb.collection("scopes").create({
      label: `Clint couple cash ${stamp}`,
      trip: trip.id,
      members: [clint.id],
      editors: [clint.id],
      owners: [clint.id],
      enabled_modules: ["wardrobe"],
    })
  })

  it("fields from migration 007 exist on cash_plans and expenses", async () => {
    const plan = await pb.collection("cash_plans").create({
      scope: scopeB.id,
      created_by: kelby.id,
      trip: trip.id,
      country: "Canada",
      currency: "CAD",
      amount: 100,
      party_size: 2,
      lines: [{ id: "taxi", amount: 100 }],
      pack_version: "2026.08.1",
      status: "draft",
      user_edited: false,
    })
    assert.equal(plan.party_size, 2)
    assert.equal(plan.user_edited, false)

    const exp = await pb.collection("expenses").create({
      scope: scopeB.id,
      created_by: kelby.id,
      trip: trip.id,
      amount: 12,
      currency: "EUR",
      payment_method: "cash",
      country: "Spain",
      note: "cash recon smoke",
    })
    assert.equal(exp.payment_method, "cash")
    assert.equal(exp.country, "Spain")
  })

  it("K21: Scope A bare cash_order becomes Scope B with amounts", async () => {
    const concern = `trip:${trip.id}:cash_order`
    await pb.collection("tasks").create({
      scope: scopeA.id,
      created_by: kelby.id,
      trip: trip.id,
      title: "Order foreign cash",
      module: "budget",
      source: "trip",
      concern_key: concern,
      fire_date: "2026-09-09",
      deadline: "2026-09-26",
      remediation_days: 14,
      buffer_days: 3,
      state: "due",
    })

    const pack = cash.loadCashPack()
    const plans = cash.buildCashPlans({
      trip: {
        id: trip.id,
        start: "2026-09-26",
        end: "2026-10-12",
        scope_id: scopeA.id,
      },
      days: DAY_DEFS,
      pack,
      opts: { scope_id: scopeB.id, party_size: 2 },
    })
    for (const draft of plans) {
      const body = {
        scope: scopeB.id,
        created_by: kelby.id,
        trip: trip.id,
        country: draft.country,
        currency: draft.currency,
        amount: draft.amount,
        party_size: draft.party_size,
        lines: draft.lines,
        denominations: draft.denominations,
        reasons: draft.reasons,
        guidance: draft.guidance,
        pack_version: draft.pack_version,
        status: "draft",
        user_edited: false,
      }
      const found = await pb.collection("cash_plans").getList(1, 1, {
        filter: pb.filter("trip = {:t} && country = {:c} && scope = {:s}", {
          t: trip.id,
          c: draft.country,
          s: scopeB.id,
        }),
      })
      if (found.items.length) {
        await pb.collection("cash_plans").update(found.items[0].id, body)
      } else {
        await pb.collection("cash_plans").create(body)
      }
    }

    const sum = cash.summarizeForCashOrder(plans, {
      bank_order_scope_ids: [scopeB.id],
      pack_version: pack.pack_version,
    })
    const prompts = cash.buildCashOrderPrompt(
      { id: trip.id, start: "2026-09-26", scope_id: scopeA.id },
      sum,
      { bank_order_scope_id: scopeB.id }
    )
    assert.equal(prompts.length, 1)
    assert.equal(prompts[0].scope_id, scopeB.id)
    assert.ok(cash.isAmountBearingDetail(prompts[0].detail))

    const notice = {
      ...prompts[0],
      fire_date: "2026-09-09",
      trip_id: trip.id,
      source: "trip",
    }
    // Shared cutover path (same as seed / cron policy)
    const prior = await pb.collection("tasks").getList(1, 5, {
      filter: pb.filter("concern_key = {:k}", { k: concern }),
    })
    assert.equal(prior.items.length, 1)
    assert.equal(prior.items[0].scope, scopeA.id)

    const result = await upsertTaskByPlan(pb, notice, {
      createdBy: kelby.id,
      tripPrimaryScopeId: scopeA.id,
    })
    assert.equal(result.action, "delete_then_create")
    assert.equal(result.wrote, true)

    const after = await pb.collection("tasks").getFullList({
      filter: pb.filter("concern_key = {:k}", { k: concern }),
    })
    assert.equal(after.length, 1)
    assert.equal(after[0].scope, scopeB.id)
    assert.ok(cash.isAmountBearingDetail(after[0].detail))
    assert.ok(/CAD|EUR|GBP/.test(after[0].detail))
    assert.equal(after.filter((t) => t.scope === scopeA.id).length, 0)
  })

  it("Scope C member cannot list Scope B cash_order or cash_plans", async () => {
    const clintPb = new PocketBase(URL)
    clintPb.autoCancellation(false)
    await clintPb
      .collection("users")
      .authWithPassword(clint.email, PASSWORD)

    const concern = `trip:${trip.id}:cash_order`
    const tasks = await clintPb.collection("tasks").getFullList({
      filter: clintPb.filter("concern_key = {:k}", { k: concern }),
    })
    assert.equal(tasks.length, 0)

    const plans = await clintPb.collection("cash_plans").getFullList({
      filter: clintPb.filter("trip = {:t}", { t: trip.id }),
    })
    for (const p of plans) {
      assert.notEqual(p.scope, scopeB.id)
    }
  })

  it("relative prompts exclude cash_order; bundle without cashOpts has none", () => {
    const rel = require(join(root, "pb/pb_hooks/reminders_lib.js")).buildRelativeTripPrompts({
      id: trip.id,
      start: "2026-09-26",
      end: "2026-10-12",
      scope_id: scopeA.id,
    })
    assert.ok(rel.every((p) => !String(p.concern_key).includes("cash_order")))

    const bundle = buildTripPromptBundle(
      {
        id: trip.id,
        start: "2026-09-26",
        end: "2026-10-12",
        scope_id: scopeA.id,
      },
      DAY_DEFS,
      [],
      [],
      entry.loadPack()
    )
    assert.ok(bundle.every((p) => !String(p.concern_key).includes("cash_order")))
  })
})
