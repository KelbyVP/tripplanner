/**
 * Review caption rows (Brief 09).
 *
 *   node tools/caption-review.mjs --summary
 *   node tools/caption-review.mjs --list
 *   node tools/caption-review.mjs --approve <id>
 *   node tools/caption-review.mjs --reject <id> --note "<reason>"
 */
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "..")
const lib = require(join(root, "pb", "pb_hooks", "caption_lib.js"))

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

export function canApprove(row) {
  const check = lib.provenanceComplete(row || {})
  if (!check.ok) {
    return {
      ok: false,
      error: "provenance incomplete: " + check.missing.join(", "),
      missing: check.missing,
    }
  }
  if (!row || row.status !== "review") {
    return { ok: false, error: "status is " + (row && row.status) + ", not review" }
  }
  if (!row.text || !String(row.text).trim()) {
    return { ok: false, error: "text is empty" }
  }
  return { ok: true }
}

export function rejectPayload(note) {
  const text = note == null ? "" : String(note).trim()
  if (!text) return { ok: false, error: "reject note is required" }
  return { ok: true, status: "rejected", review_note: text }
}

export function reproduceCheck(row, rebuiltPrompt) {
  if (!row) return { ok: false, error: "row is missing" }
  const expected = lib.sha256Hex(String(rebuiltPrompt || ""))
  const stored = row.prompt_hash || ""
  if (expected !== stored) {
    return { ok: false, expected, stored }
  }
  return { ok: true, expected, stored }
}

export function rebuildPrompt(row, context, voice, ledger) {
  const built = lib.buildWriterPrompt([], context || {}, voice, ledger || [])
  return built.prompt
}

export async function reviewCommand(pb, flags) {
  const f = flags || {}
  if (f.summary) {
    const rows = await pb.collection("captions").getFullList()
    const counts = summarize(rows)
    return { ok: true, text: formatSummary(counts), counts }
  }
  if (f.list) {
    const rows = await pb
      .collection("captions")
      .getFullList({ filter: 'status = "review"' })
    return { ok: true, rows }
  }
  if (f.approve) {
    const row = await pb.collection("captions").getOne(f.approve)
    const gate = canApprove(row)
    if (!gate.ok) return gate
    const updated = await pb.collection("captions").update(row.id, {
      status: "approved",
    })
    return { ok: true, row: updated }
  }
  if (f.reject) {
    const payload = rejectPayload(f.note)
    if (!payload.ok) return payload
    const updated = await pb.collection("captions").update(f.reject, {
      status: payload.status,
      review_note: payload.review_note,
    })
    return { ok: true, row: updated }
  }
  return { ok: false, error: "no review action" }
}
