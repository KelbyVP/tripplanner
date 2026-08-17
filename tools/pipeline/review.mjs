/**
 * Shared review CLI helpers. Domain tools keep canApprove and reviewCommand.
 */

export function parseReviewFlags(argv) {
  const flags = {}
  const args = Array.isArray(argv) ? argv : []
  for (let i = 0; i < args.length; i++) {
    if (args[i] === "--summary") flags.summary = true
    else if (args[i] === "--list") flags.list = true
    else if (args[i] === "--approve") flags.approve = args[++i]
    else if (args[i] === "--reject") flags.reject = args[++i]
    else if (args[i] === "--note") flags.note = args[++i]
    else if (args[i] === "--id") flags.id = args[++i]
  }
  return flags
}

export function summarize(rows) {
  const counts = {}
  for (const row of rows || []) {
    const s = row.status || "unknown"
    counts[s] = (counts[s] || 0) + 1
  }
  return counts
}

export function formatSummary(counts) {
  const keys = Object.keys(counts || {}).sort()
  if (!keys.length) return "none 0"
  return keys.map((k) => k + " " + counts[k]).join("\n")
}

export function rejectPayload(note) {
  const text = note == null ? "" : String(note).trim()
  if (!text) return { ok: false, error: "reject note is required" }
  return { ok: true, status: "rejected", review_note: text }
}
