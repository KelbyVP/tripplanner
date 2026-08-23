/**
 * Review caption rows (Brief 09).
 *
 *   node tools/caption-review.mjs --summary
 *   node tools/caption-review.mjs --list
 *   node tools/caption-review.mjs --approve <id>
 *   node tools/caption-review.mjs --reject <id> --note "<reason>"
 */
import { captionLib as lib } from "./caption-hooks.mjs"
import {
  formatSummary,
  makeReviewCommand,
  parseReviewFlags,
  rejectPayload,
  summarize,
} from "./asset-review-lib.mjs"

/** The review CLI plumbing, from the one place both twins now read it. */
export { formatSummary, parseReviewFlags, rejectPayload, summarize }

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

/**
 * Caption's `--list` returns the rows and nothing else -- there is no image to
 * write out, so it passes no `list` hook at all.
 */
export const reviewCommand = makeReviewCommand({
  collection: "captions",
  canApprove,
})
