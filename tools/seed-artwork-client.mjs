/**
 * Seed the artwork-client editor user (Brief 06b).
 * Creates artwork-client@tripplanner.local if missing. Adds that user to
 * members and editors of the Escape trip scope. Idempotent.
 *
 * Env: TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD, TP_ARTWORK_PASSWORD
 * Optional: TP_ARTWORK_EMAIL (default artwork-client@tripplanner.local)
 *
 * Does not run the worker. Does not approve rows.
 */
import PocketBase from "pocketbase"
import { resolve } from "node:path"
import { fileURLToPath } from "node:url"
import {
  findEscapeTrip,
  ESCAPE_RESERVATION,
} from "./seed-escape-helpers.mjs"
import {
  DEFAULT_ARTWORK_EMAIL,
  planSeed,
} from "./seed-artwork-client-lib.mjs"

export { DEFAULT_ARTWORK_EMAIL, planSeed }

const URL = process.env.TP_URL || "http://100.102.12.105:8091"
const EMAIL = process.env.TP_ADMIN_EMAIL
const PASS = process.env.TP_ADMIN_PASSWORD

function asId(value) {
  if (!value) return ""
  if (typeof value === "string") return value
  return value.id || ""
}

function listIds(rel) {
  if (!Array.isArray(rel)) return []
  return rel.map(asId).filter(Boolean)
}

async function main() {
  if (!EMAIL || !PASS) {
    console.error("Set TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD")
    process.exit(2)
  }
  const password = process.env.TP_ARTWORK_PASSWORD
  if (!password) {
    console.error("Set TP_ARTWORK_PASSWORD")
    process.exit(2)
  }
  const email = String(
    process.env.TP_ARTWORK_EMAIL || DEFAULT_ARTWORK_EMAIL
  ).trim()

  const pb = new PocketBase(URL)
  pb.autoCancellation(false)
  await pb.collection("_superusers").authWithPassword(EMAIL, PASS)

  const trips = await pb.collection("trips").getFullList()
  const trip = findEscapeTrip(trips, ESCAPE_RESERVATION)
  const scopeId = asId(trip.scope)
  if (!scopeId) {
    console.error("trip.scope required")
    process.exit(1)
  }

  const scope = await pb.collection("scopes").getOne(scopeId)
  const users = await pb.collection("users").getFullList()
  const plan = planSeed(users, [scope], email)
  if (!plan.ok) {
    console.error("FAIL seed-artwork-client: " + plan.error)
    process.exit(1)
  }

  let userId = plan.userId
  if (plan.createUser) {
    const created = await pb.collection("users").create({
      email: plan.email,
      password,
      passwordConfirm: password,
      emailVisibility: true,
      verified: true,
      display_name: "Artwork Client",
    })
    userId = created.id
  } else {
    await pb.collection("users").update(userId, {
      password,
      passwordConfirm: password,
    })
  }

  for (const update of plan.scopeUpdates) {
    if (!update.addMember && !update.addEditor) continue
    const current =
      update.id === scope.id
        ? scope
        : await pb.collection("scopes").getOne(update.id)
    const members = listIds(current.members)
    const editors = listIds(current.editors)
    if (update.addMember && !members.includes(userId)) members.push(userId)
    if (update.addEditor && !editors.includes(userId)) editors.push(userId)
    await pb.collection("scopes").update(update.id, { members, editors })
  }

  const addedMembers = plan.scopeUpdates.filter((u) => u.addMember).length
  const addedEditors = plan.scopeUpdates.filter((u) => u.addEditor).length
  const verb = plan.createUser ? "created" : "existing"
  console.log(
    "OK seed-artwork-client " +
      verb +
      " " +
      plan.email +
      " members " +
      addedMembers +
      " editors " +
      addedEditors
  )
}

const isMain =
  process.argv[1] &&
  resolve(process.argv[1]) === fileURLToPath(import.meta.url)

if (isMain) {
  main().catch((err) => {
    console.error(err.message || err)
    process.exit(1)
  })
}

export { main }
