/**
 * Shared walk worker test helpers.
 *
 * Not a *.test.js file on purpose: tools/verify.ps1 names test FILES, and a
 * helper that ran as a test file would report zero assertions.
 */
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()

export const methodPack = require(join(root, "host/pb_hooks/walk_method_pack.js"))
export const METHOD = methodPack.methods["pier-to-centre-2026.08"]

export function store(rows) {
  const map = new Map(rows.map((r) => [r.id, { ...r }]))
  return {
    rows: () => [...map.values()],
    updateRow: async (id, patch) => {
      const cur = map.get(id) || { id }
      map.set(id, { ...cur, ...patch })
    },
    get: (id) => map.get(id),
    getRow: async (id) => {
      const cur = map.get(id)
      return cur ? { ...cur } : null
    },
  }
}

/** A walk row as the request tool leaves it: a question, no answer. */
export function requestedWalk(id, extras = {}) {
  return {
    id,
    status: "requested",
    subject_collection: "days",
    subject_id: "day3",
    subject_key: "days:canada/halifax",
    role: "ashore",
    trip: "trip1",
    place_name: "Halifax",
    country: "Canada",
    prompt:
      "At the cruise port of Halifax, Canada: how many whole minutes does it " +
      "take an unhurried adult to walk from where a large cruise ship berths " +
      "to the centre of town?",
    prompt_source: "derived",
    prompt_hash: "a".repeat(64),
    prompt_version: 1,
    method_version: methodPack.pack_version,
    seed: 4242,
    attempt: 1,
    params_json: "{}",
    created: "2026-08-24 10:00:0" + String(id).slice(-1),
    ...extras,
  }
}
