/**
 * Review caption rows (Brief 09).
 *
 *   node host/tools/caption-review.mjs --summary
 *   node host/tools/caption-review.mjs --list
 *   node host/tools/caption-review.mjs --approve <id>
 *   node host/tools/caption-review.mjs --reject <id> --note "<reason>"
 */
import { captionLib as lib } from "./caption-hooks.mjs"
import { makeCanApprove, makeReviewCommand } from "./asset-review-lib.mjs"

/** The review CLI plumbing, from the one place both twins now read it. */
export {
  formatSummary,
  parseReviewFlags,
  rejectPayload,
  summarize,
} from "./asset-review-lib.mjs"

/** Caption's half of the gate: written text (K7). */
export const canApprove = makeCanApprove({
  provenanceComplete: (row) => lib.provenanceComplete(row),
  contentPresent: (row) => !!(row.text && String(row.text).trim()),
  emptyContentError: "text is empty",
})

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
