/**
 * Production Escape packing upsert (Brief 07).
 * Items + packing_plans on Scope B + pack_suitcase task.
 *
 * Env: TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD
 * Optional: ESCAPE_BANK_SCOPE_ID (couple Scope B)
 * Flags: --force-pack
 *
 * Read before write. 0 create / 1 update / 2+ stop.
 * Does not write outfits. Does not call production unless you run it.
 */
import { resolve } from "node:path"
import { fileURLToPath } from "node:url"
import { connectAdmin } from "./artwork-cli-bootstrap.mjs"
import { findEscapeTrip, resolveAllowlistByPartyKey, resolveEscapePartyEmails } from "./seed-escape-helpers.mjs"
import { resolveEscapeBankScope } from "./seed-escape-cash.mjs"
import { ESCAPE_RESERVATION, ITEM_DEFS } from "../tests/fixtures/reference-trip-data.js"
import {
  itemBodies,
  recommendMappedPlans,
  upsertPackingPlans,
  upsertPackTasks,
  plansForPackTasks,
  asId,
  occasionFilterForDays,
  occasionsForSeededDays,
  rejectGappyDrafts,
} from "./escape-packing.mjs"

const EMAIL = process.env.TP_ADMIN_EMAIL
const PASS = process.env.TP_ADMIN_PASSWORD
const forcePack = process.argv.includes("--force-pack")

async function upsertItems(pb, defs, { scopeId, createdBy, travelerId }) {
  const existing = await pb.collection("items").getFullList({
    filter: pb.filter("scope = {:s} && traveler = {:t}", {
      s: scopeId,
      t: travelerId,
    }),
  })
  const byName = {}
  for (const row of existing) {
    const n = String(row.name || "")
    if (!byName[n]) byName[n] = []
    byName[n].push(row)
  }
  const bodies = itemBodies(defs, { scopeId, createdBy, travelerId })
  let created = 0
  let updated = 0
  const saved = []
  for (const body of bodies) {
    const matches = byName[body.name] || []
    if (matches.length >= 2) {
      const err = new Error(
        "items grain collision " + body.name + ": " + matches.map((m) => m.id).join(", ")
      )
      err.code = "ITEM_DUP"
      err.ids = matches.map((m) => m.id)
      throw err
    }
    if (matches[0]) {
      saved.push(await pb.collection("items").update(matches[0].id, body))
      updated++
    } else {
      saved.push(await pb.collection("items").create(body))
      created++
    }
  }
  return { saved, created, updated }
}

async function main() {
  if (!EMAIL || !PASS) {
    console.error("Set TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD")
    process.exit(2)
  }
  const pb = await connectAdmin()

  const trips = await pb.collection("trips").getFullList()
  const trip = findEscapeTrip(trips, ESCAPE_RESERVATION)
  const createdBy = asId(trip.created_by)
  if (!createdBy) {
    console.error("trip.created_by required")
    process.exit(1)
  }

  const scopes = await pb.collection("scopes").getFullList()
  const bankScopeId = resolveEscapeBankScope(scopes, trip)
  if (!bankScopeId) {
    console.error("couple Scope B not found")
    process.exit(1)
  }

  const users = await pb.collection("users").getFullList()
  const travelers = await pb.collection("travelers").getFullList()
  const partyEmails = resolveEscapePartyEmails(process.env)
  const byKey = resolveAllowlistByPartyKey(users, travelers, partyEmails, asId)
  if (!byKey.kelby || !byKey.jill) {
    console.error("need Kelby and Jill travelers, got", byKey)
    process.exit(1)
  }

  const kelbyItems = await upsertItems(pb, ITEM_DEFS.kelby, {
    scopeId: bankScopeId,
    createdBy,
    travelerId: byKey.kelby,
  })
  const jillItems = await upsertItems(pb, ITEM_DEFS.jill, {
    scopeId: bankScopeId,
    createdBy,
    travelerId: byKey.jill,
  })
  console.log(
    "items kelby created=" +
      kelbyItems.created +
      " updated=" +
      kelbyItems.updated +
      " jill created=" +
      jillItems.created +
      " updated=" +
      jillItems.updated
  )

  const days = await pb.collection("days").getFullList({
    filter: pb.filter("trip = {:id}", { id: trip.id }),
  })
  const occFilter = occasionFilterForDays(pb, days)
  const occLoaded = occFilter
    ? await pb.collection("occasions").getFullList({ filter: occFilter })
    : []
  const occasions = occasionsForSeededDays(occLoaded, days)
  const items = kelbyItems.saved.concat(jillItems.saved)
  const tripPlain = {
    id: trip.id,
    start: trip.start,
    end: trip.end,
    scope: trip.scope,
    name: trip.name,
  }
  const existingPlans = await pb.collection("packing_plans").getFullList({
    filter: pb.filter("trip = {:t} && scope = {:s}", {
      t: trip.id,
      s: bankScopeId,
    }),
  })
  let stateRows = []
  try {
    if (existingPlans.length) {
      const params = {}
      const parts = existingPlans.map((p, i) => {
        params["p" + i] = p.id
        return "packing_plan = {:p" + i + "}"
      })
      stateRows = await pb.collection("packing_item_states").getFullList({
        filter: pb.filter(parts.join(" || "), params),
      })
    }
  } catch {
    stateRows = []
  }
  const drafts = recommendMappedPlans({
    trip: tripPlain,
    days,
    occasions,
    items,
    travelers: [
      { id: byKey.kelby },
      { id: byKey.jill },
    ],
    scopeId: bankScopeId,
    prefs: { laundry: false },
    plans: existingPlans,
    stateRows,
  })
  rejectGappyDrafts(drafts, { forcePack, existing: existingPlans })

  const planResult = await upsertPackingPlans(pb, {
    tripId: trip.id,
    scopeId: bankScopeId,
    createdBy,
    plans: drafts,
    forcePack,
  })
  console.log(
    "packing_plans created=" +
      planResult.log.created +
      " updated=" +
      planResult.log.updated +
      " skipped=" +
      planResult.log.skipped +
      " ids=" +
      planResult.log.ids.join(",")
  )

  const tasks = await upsertPackTasks(pb, {
    tripPlain,
    plans: plansForPackTasks(planResult),
    packScopeId: bankScopeId,
    createdBy,
  })
  console.log("pack tasks wrote=" + tasks)
  console.log("SEED_ESCAPE_PACKING_OK")
}

const isMain =
  process.argv[1] &&
  resolve(process.argv[1]) === fileURLToPath(import.meta.url)

if (isMain) {
  main().catch((err) => {
    console.error(err.message || err)
    if (err.ids) console.error("ids " + err.ids.join(", "))
    process.exit(1)
  })
}

export { upsertItems, main }
