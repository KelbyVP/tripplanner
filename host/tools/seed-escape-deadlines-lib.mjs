/**
 * Pure inputs for the Escape deadline seed.
 * Nationality is whatever the traveler row already stores. Document rows go
 * through reminders_eval_lib.recordToPlainDoc so watch_rule is read once.
 */
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const evalLib = require(join(root, "host/pb_hooks/reminders/reminders_eval_lib.js"))
const util = require(join(root, "host/pb_hooks/reminders_util.js"))

function field(rec, name) {
  if (typeof rec.get === "function") return rec.get(name)
  return rec[name]
}

function storedNationality(rec) {
  const raw = field(rec, "nationality")
  return raw == null ? "" : raw
}

function toPlainTraveler(row) {
  const user = util.asId(field(row, "user"))
  const scope = util.asId(field(row, "scope"))
  const plain = {
    id: row.id,
    user,
    user_id: user,
    scope,
    scope_id: scope,
  }
  const nationality = storedNationality(row)
  if (String(nationality).trim()) plain.nationality = nationality
  return plain
}

/**
 * Plain travelers for selectTripParty / the prompt bundle.
 * Does not write a nationality. A needed traveler with none is an error
 * that names that traveler id.
 */
export function plainTravelersForPlanner(travelers, neededIds) {
  const rows = Array.isArray(travelers) ? travelers : []
  const needed = new Set()
  for (const id of neededIds || []) {
    const key = util.asId(id)
    if (key) needed.add(key)
  }
  for (const id of needed) {
    const row = rows.find((t) => util.asId(t.id) === id)
    if (!row || !String(storedNationality(row)).trim()) {
      throw new Error("traveler " + id + " has empty nationality")
    }
  }
  return rows.map(toPlainTraveler)
}

/**
 * PocketBase JS records expose fields as properties and have no get().
 * A json collection is only for text. The byte decoder turns a stored
 * array such as [50] into the number 2.
 */
function recordForPlainDoc(doc) {
  if (typeof doc.get === "function") return doc
  const shim = {
    id: doc.id,
    get(name) {
      return doc[name]
    },
  }
  if (typeof doc.watch_rule !== "string") return shim
  shim.collection = function () {
    return {
      name: "documents",
      fields: {
        // recordToPlainDoc asks for watch_rule only. A branch on the name
        // would be a range nothing calls.
        getByName() {
          return { name: "watch_rule", type: "json" }
        },
      },
    }
  }
  return shim
}

export function plainDocsForDeadlines(docs) {
  const rows = Array.isArray(docs) ? docs : []
  return rows.map((doc) => evalLib.recordToPlainDoc(recordForPlainDoc(doc), util))
}
