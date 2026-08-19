/**
 * Shared caption worker test helpers (Brief 09).
 */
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

export function requestedCaption(id, extras = {}) {
  return {
    id,
    status: "requested",
    subject_collection: "days",
    subject_id: "day3",
    subject_key: "days:2026-09-28",
    role: "hero",
    trip: "trip1",
    prompt: "Write one handwritten journal sentence.",
    prompt_hash: "phash",
    prompt_source: "derived",
    prompt_version: 1,
    voice_version: "2026.08.1",
    facts_hash: "abc",
    facts_json: "{}",
    seed: 1,
    attempt: 1,
    provider_fails: 0,
    created: "2026-08-14 10:00:0" + String(id).slice(-1),
    params_json: JSON.stringify({
      max_tokens: 24,
      stop: ["\n"],
      temperature: 0.7,
      timeout_ms: 15000,
    }),
    ...extras,
  }
}

export function halifaxSnapshot(hash) {
  return {
    facts_hash: hash || "abc",
    context: {
      facts_hash: hash || "abc",
      slot: "port",
      kind: "port",
      date: "2026-09-28",
      day_index: 3,
      climate: ["wet"],
      distinctive: "",
      occasions: [],
      place_tokens: ["halifax", "canada"],
    },
    day: {
      id: "day3",
      date: "2026-09-28",
      kind: "port",
      place_name: "Halifax",
      country: "Canada",
      currency: "CAD",
      segment_time_offset_min: -180,
    },
  }
}
