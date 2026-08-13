/**
 * Shared worker test helpers (Brief 08).
 */
import crypto from "node:crypto"

export function store(rows) {
  const map = new Map(rows.map((r) => [r.id, { ...r }]))
  return {
    rows: () => [...map.values()],
    updateRow: async (id, patch) => {
      const cur = map.get(id) || { id }
      map.set(id, { ...cur, ...patch })
    },
    attachFile: async (id, _bytes, fields) => {
      if (fields) {
        const cur = map.get(id) || { id }
        map.set(id, { ...cur, ...fields })
      }
    },
    get: (id) => map.get(id),
  }
}

export function hashOf(bytes) {
  return crypto.createHash("sha256").update(bytes).digest("hex")
}

export function requested(id, extras = {}) {
  return {
    id,
    status: "requested",
    subject_key: "days:canada/halifax",
    role: "postcard",
    prompt: "Halifax",
    negative: "text",
    seed: 1,
    attempt: 1,
    created: "2026-08-13 10:00:0" + String(id).slice(-1),
    provider_id: "",
    model_id: "",
    prompt_hash: "h",
    prompt_version: 1,
    style_version: "2026.08.1",
    ...extras,
  }
}

export function resultOrStatus(s, id) {
  const row = s.get(id)
  return row.status === "requested" || row.status === "review"
}
