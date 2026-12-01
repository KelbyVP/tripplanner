/**
 * Escape cash seed helpers (Brief 04).
 * Plans on bank-order scope + cash_order via shared cutover policy.
 */
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import { upsertTaskByPlan } from "./task-upsert-sdk.mjs"
import { ESCAPE_RESERVATION } from "../../kit/data/trips/reference-trip-data.js"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const util = require(join(root, "host/pb_hooks/reminders_util.js"))
const cash = require(join(root, "host/pb_hooks/cash/cash_planner_lib.js"))

/**
 * Resolve couple bank-order scope for Escape.
 * Prefer ESCAPE_BANK_SCOPE_ID; then exact label "Kelby & Jill"; then 2-member non-primary.
 */
export function resolveEscapeBankScope(scopeList, trip, env = process.env) {
  if (env.ESCAPE_BANK_SCOPE_ID) return env.ESCAPE_BANK_SCOPE_ID
  const tripId = util.asId(trip.id || trip)
  const primary = util.asId(trip.scope)
  const forTrip = scopeList.filter((s) => util.asId(s.trip) === tripId)
  const byLabel = forTrip.find(
    (s) => String(s.label || "").trim() === "Kelby & Jill"
  )
  if (byLabel) return byLabel.id
  const couple = forTrip.find((s) => {
    if (s.id === primary) return false
    const m = Array.isArray(s.members) ? s.members : []
    return m.length === 2
  })
  return couple ? couple.id : ""
}

export async function ensureBudgetModule(pb, bankScopeId) {
  const bankScopeRec = await pb.collection("scopes").getOne(bankScopeId)
  const mods = Array.isArray(bankScopeRec.enabled_modules)
    ? bankScopeRec.enabled_modules.slice()
    : []
  if (!mods.includes("budget")) {
    mods.push("budget")
    await pb.collection("scopes").update(bankScopeId, { enabled_modules: mods })
  }
}

/**
 * Build + upsert cash_plans for bank scope from pack.
 * @returns {Promise<{ plans: object[], upserted: number }>}
 */
export async function upsertEscapeCashPlans(pb, {
  tripPlain,
  days,
  bankScopeId,
  createdBy,
  existingCashPlans,
  forcePack = false,
}) {
  const cashPack = cash.loadCashPack()
  const existingPlanPlains = (existingCashPlans || [])
    .filter((p) => util.asId(p.scope) === bankScopeId)
    .map((p) => ({
      id: p.id,
      trip_id: util.asId(p.trip),
      scope_id: util.asId(p.scope),
      country: p.country,
      currency: p.currency,
      amount: p.amount,
      party_size: p.party_size,
      lines: p.lines,
      denominations: p.denominations,
      reasons: p.reasons,
      guidance: p.guidance,
      pack_version: p.pack_version,
      status: p.status,
      user_edited: p.user_edited === true,
      actual_amount: p.actual_amount,
      notes: p.notes || "",
    }))

  const planDrafts = cash.buildCashPlans({
    trip: tripPlain,
    days,
    pack: cashPack,
    opts: {
      scope_id: bankScopeId,
      party_size: 2,
      existingPlans: existingPlanPlains,
      forcePack,
    },
  })

  let upserted = 0
  const seededPlans = []
  for (const draft of planDrafts) {
    const body = {
      scope: bankScopeId,
      created_by: createdBy,
      trip: tripPlain.id,
      country: draft.country,
      currency: draft.currency,
      amount: draft.amount,
      party_size: draft.party_size,
      lines: draft.lines,
      denominations: draft.denominations,
      reasons: draft.reasons,
      guidance: draft.guidance,
      pack_version: draft.pack_version,
      status: draft.status || "draft",
      user_edited: draft.user_edited === true,
      notes: draft.notes || "",
    }
    if (draft.actual_amount != null) body.actual_amount = draft.actual_amount

    const match = (existingCashPlans || []).find(
      (p) =>
        util.asId(p.scope) === bankScopeId &&
        cash.normalizeCashCountry(p.country) === draft.country
    )
    let saved
    if (match) {
      saved = await pb.collection("cash_plans").update(match.id, body)
    } else {
      saved = await pb.collection("cash_plans").create(body)
    }
    upserted++
    seededPlans.push({
      id: saved.id,
      trip_id: tripPlain.id,
      scope_id: bankScopeId,
      country: draft.country,
      currency: draft.currency,
      amount: draft.amount,
      include_in_bank_order: cash.includeInBankOrder(cashPack, draft.country),
      pack_version: draft.pack_version,
    })
  }

  return {
    plans: seededPlans,
    upserted,
    cashPack,
    cashOpts: {
      bank_order_scope_id: bankScopeId,
      cash_plans: seededPlans,
      pack_version: cashPack.pack_version,
      home_currency: cashPack.home_currency || "USD",
    },
  }
}

/**
 * Upsert all evaluate notices via shared cutover policy.
 */
export async function upsertNotices(pb, notices, { createdBy, tripPrimaryScopeId }) {
  let n = 0
  // One scopes read per scope for the whole run: every notice resolves its
  // author against the scope its task lands in, and a seed walks the same few
  // scopes over and over.
  const scopeMembersCache = new Map()
  for (const notice of notices) {
    const result = await upsertTaskByPlan(pb, notice, {
      createdBy,
      tripPrimaryScopeId,
      scopeMembersCache,
    })
    if (result.wrote) n++
  }
  return n
}

export { ESCAPE_RESERVATION, upsertTaskByPlan }
