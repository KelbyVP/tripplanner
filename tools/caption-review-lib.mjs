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
import {
  parseReviewFlags,
  summarize,
  formatSummary,
  rejectPayload,
} from "./pipeline/review.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "..")
const lib = require(join(root, "pb", "pb_hooks", "caption_lib.js"))

export { parseReviewFlags, summarize, formatSummary, rejectPayload }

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
