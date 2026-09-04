/**
 * Shared Escape packing seed helpers (Brief 07).
 * Fixture and production seed both use these functions.
 */
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import { ITEM_DEFS, ISOLATION_ITEM_DEFS } from "../tests/fixtures/reference-trip-data.js"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const packing = require(join(root, "host/pb_hooks/packing_lib.js"))
const util = require(join(root, "host/pb_hooks/reminders_util.js"))

export { ITEM_DEFS, ISOLATION_ITEM_DEFS, packing }

export function asId(v) {
  return util.asId(v)
}

export function occasionsForSeededDays(occasions, days) {
  const ids = {}
  for (const d of days || []) {
    const id = asId(d.id)
    if (id) ids[id] = true
  }
  const out = []
  for (const occ of occasions || []) {
    const dayRef = occ.day && occ.day.id ? occ.day.id : occ.day
    if (ids[asId(dayRef)]) out.push(occ)
  }
  return out
}

export function occasionFilterForDays(pb, days) {
  const ids = (days || []).map((d) => asId(d.id)).filter(Boolean)
  if (!ids.length) return null
  const params = {}
  const parts = ids.map((id, i) => {
    params["d" + i] = id
    return "day = {:d" + i + "}"
  })
  return pb.filter(parts.join(" || "), params)
}

export function rejectGappyDrafts(drafts, opts) {
  opts = opts || {}
  const log = opts.log || console.error
  const forcePack = opts.forcePack === true
  const skip = {}
  if (!forcePack && Array.isArray(opts.existing)) {
    for (const row of opts.existing) {
      if (row && row.user_edited === true) {
        skip[asId(row.traveler || row.traveler_id)] = true
      }
    }
  }
  let gappy = false
  for (const d of drafts || []) {
    const tid = asId(d.traveler_id || d.traveler)
    if (skip[tid]) continue
    const gaps = Array.isArray(d.gaps) ? d.gaps : []
    if (gaps.length) {
      log(
        "gaps for traveler " + d.traveler_id + ": " + JSON.stringify(gaps)
      )
      gappy = true
    }
  }
  if (gappy && !forcePack) {
    const err = new Error("draft packing plan has gaps")
    err.code = "SEED_PACKING_GAPS"
    throw err
  }
  return gappy
}

export function buildKeyToIdMap(days, occasions) {
  const dayById = {}
  for (const d of days || []) {
    const id = asId(d.id)
    if (id) dayById[id] = d
  }
  const map = {}
  for (const occ of occasions || []) {
    const day = dayById[asId(occ.day)] || { date: occ.date }
    map[packing.occasionNaturalKey(occ, day)] = occ.id
  }
  return map
}

/**
 * A wardrobe row body.
 *
 * It carries NO `state` since migration 020 (TDD step 1.20, gap S12): the state
 * is per (trip, traveler) and lives on `packing_plans.item_states`. Writing it
 * here as well would put two authors on one value, and the wardrobe one would
 * be the wrong one - it said the same thing for every trip.
 */
export function itemBodies(defs, { scopeId, createdBy, travelerId }) {
  return (defs || []).map((d) => ({
    scope: scopeId,
    created_by: createdBy,
    traveler: travelerId,
    category: d.category,
    name: d.name,
    attributes: d.attributes || {},
  }))
}

/**
 * The `item_states` map for one traveler's plan: saved row id -> state.
 *
 * The definition carries the state a wardrobe starts a trip in, the saved row
 * carries the id, and the two are joined by name because that is the grain
 * `upsertItems` already upserts on.
 */
export function itemStatesFrom(saved, defs) {
  const stateByName = {}
  for (const d of defs || []) stateByName[String(d.name)] = String(d.state || "owned")
  const map = {}
  for (const row of saved || []) {
    const name = String(row && row.name)
    map[String(row && row.id)] = stateByName[name] || "owned"
  }
  return map
}

export function recommendMappedPlans({
  trip,
  days,
  occasions,
  items,
  itemStates,
  travelers,
  scopeId,
  prefs,
  keyToIdMap,
}) {
  // The recommender reads `state` off an item VIEW, and this is the one place
  // that view is built: the wardrobe row plus the trip's own state for it. An
  // item the plan says nothing about is owned, which is what a wardrobe row
  // with no plan entry means.
  const states = itemStates || {}
  const viewed = (items || []).map((it) => ({
    ...it,
    state: states[String(it && it.id)] || "owned",
  }))
  const result = packing.recommendPacking({
    trip,
    days,
    occasions,
    items: viewed,
    travelers,
    scope_id: scopeId,
    prefs: prefs || { laundry: false },
  })
  const map = keyToIdMap || buildKeyToIdMap(days, occasions)
  return result.plans.map((plan) => packing.mapOccasionKeysToIds(plan, map))
}

/**
 * Read-before-write upsert. 0 create, 1 merge+update, 2+ throw with ids.
 */
export async function upsertPackingPlans(pb, {
  tripId,
  scopeId,
  createdBy,
  plans,
  itemStates,
  forcePack = false,
}) {
  const existing = await pb.collection("packing_plans").getFullList({
    filter: pb.filter("trip = {:t} && scope = {:s}", { t: tripId, s: scopeId }),
  })
  const byTrav = {}
  for (const row of existing) {
    const tid = asId(row.traveler)
    if (!byTrav[tid]) byTrav[tid] = []
    byTrav[tid].push(row)
  }

  const log = { created: 0, updated: 0, skipped: 0, ids: [] }
  const saved = []
  for (const draft of plans) {
    const tid = asId(draft.traveler_id || draft.traveler)
    const matches = byTrav[tid] || []
    if (matches.length >= 2) {
      const ids = matches.map((r) => r.id)
      const err = new Error(
        "packing_plans grain collision for traveler " + tid + ": " + ids.join(", ")
      )
      err.code = "PACKING_PLAN_DUP"
      err.ids = ids
      throw err
    }
    if (matches[0] && matches[0].user_edited === true && !forcePack) {
      log.skipped++
      log.ids.push(matches[0].id)
      saved.push(matches[0])
      continue
    }
    const merged = packing.mergePackingPlan(
      matches[0]
        ? {
            trip_id: asId(matches[0].trip),
            scope_id: asId(matches[0].scope),
            traveler_id: asId(matches[0].traveler),
            status: matches[0].status,
            user_edited: matches[0].user_edited === true,
            engine_version: matches[0].engine_version,
            climate_pack_version: matches[0].climate_pack_version,
            prefs: matches[0].prefs,
            lines: matches[0].lines,
            leave_out: matches[0].leave_out,
            gaps: matches[0].gaps,
            stats: matches[0].stats,
            notes: matches[0].notes || "",
          }
        : null,
      draft,
      { forcePack }
    )
    const body = {
      scope: scopeId,
      created_by: createdBy,
      trip: tripId,
      traveler: tid,
      status: merged.status || "draft",
      user_edited: merged.user_edited === true,
      engine_version: merged.engine_version,
      climate_pack_version: merged.climate_pack_version,
      prefs: merged.prefs || {},
      item_states: (itemStates || {})[tid] || {},
      lines: merged.lines || [],
      leave_out: merged.leave_out || [],
      gaps: merged.gaps || [],
      stats: merged.stats || {},
      notes: merged.notes || "",
    }
    if (matches[0]) {
      const rec = await pb.collection("packing_plans").update(matches[0].id, body)
      log.updated++
      log.ids.push(rec.id)
      saved.push(rec)
    } else {
      const rec = await pb.collection("packing_plans").create(body)
      log.created++
      log.ids.push(rec.id)
      saved.push(rec)
    }
  }
  return { saved, log }
}

/**
 * Pack tasks follow the stored plan, not the refused engine draft.
 */
export function plansForPackTasks(planResult) {
  return planResult && Array.isArray(planResult.saved) ? planResult.saved : []
}

export async function upsertPackTasks(pb, {
  tripPlain,
  plans,
  packScopeId,
  createdBy,
}) {
  const { upsertTaskByPlan } = await import("./task-upsert-sdk.mjs")
  const sum = packing.summarizeForPackTask(plans, {
    engine_version: packing.ACTIVE_PACKING_ENGINE_VERSION,
    climate_pack_version: packing.ACTIVE_CLIMATE_PACK_VERSION,
  })
  const suitcase = packing.buildPackSuitcasePrompt(tripPlain, sum, {
    pack_scope_id: packScopeId,
  })
  const gaps = packing.buildPackingGapsPrompt(tripPlain, plans, {
    pack_scope_id: packScopeId,
  })
  let n = 0
  for (const notice of suitcase.concat(gaps)) {
    const result = await upsertTaskByPlan(pb, notice, {
      createdBy,
      tripPrimaryScopeId: asId(tripPlain.scope || tripPlain.scope_id),
    })
    if (result.wrote) n++
  }
  return n
}
