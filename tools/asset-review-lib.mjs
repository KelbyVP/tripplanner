/**
 * One review CLI shape for every asset (invariant I3, asset level).
 *
 * Flag parsing, the status tally, its rendering, and the reject payload were
 * held twice, byte for byte. The dispatch was held twice too. What genuinely
 * differs is `canApprove` -- Brief 09 K7 keeps artwork_prompt_lib.js and
 * caption_lib.js separate, so one side checks an image and the other checks
 * text -- and what `--list` does with the rows.
 */

/** Union of both sides' flags. `--id` is additive; the artwork CLI ignores it. */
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

/**
 * Build the per-side approval gate.
 *
 * Brief 09 K7 keeps artwork_prompt_lib.js and caption_lib.js apart, so the
 * CONTENT check differs: one side wants an image, the other wants text. The
 * provenance check, the "must be in review" check and the shapes of all three
 * error returns never did, yet both twins carried them anyway - a copy the
 * export-name parity check could see only because the names happened to match.
 *
 *   provenanceComplete  (row) -> {ok, missing[]}   the twin's own lib
 *   contentPresent      (row) -> boolean          the asset physics
 *   emptyContentError   the message when contentPresent says no
 */
export function makeCanApprove({
  provenanceComplete,
  contentPresent,
  emptyContentError,
}) {
  return function canApprove(row) {
    const check = provenanceComplete(row || {})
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
    if (!contentPresent(row)) {
      return { ok: false, error: emptyContentError }
    }
    return { ok: true }
  }
}

/**
 * Build the per-side review command.
 *
 *   collection  the PocketBase collection to read and write
 *   canApprove  (row) -> {ok, error?}   the asset's approval gate (K7)
 *   list        async (pb, rows, io) -> extra result fields; artwork writes and
 *               opens temp images, caption returns the rows alone
 */
export function makeReviewCommand({ collection, canApprove, list }) {
  return async function reviewCommand(pb, flags, io) {
    const f = flags || {}
    if (f.summary) {
      const rows = await pb.collection(collection).getFullList()
      const counts = summarize(rows)
      return { ok: true, text: formatSummary(counts), counts }
    }
    if (f.list) {
      const rows = await pb
        .collection(collection)
        .getFullList({ filter: 'status = "review"' })
      const extra =
        typeof list === "function" ? await list(pb, rows, io || {}) : null
      return { ok: true, rows, ...(extra || {}) }
    }
    if (f.approve) {
      const row = await pb.collection(collection).getOne(f.approve)
      const gate = canApprove(row)
      if (!gate.ok) return gate
      const updated = await pb.collection(collection).update(row.id, {
        status: "approved",
      })
      return { ok: true, row: updated }
    }
    if (f.reject) {
      const payload = rejectPayload(f.note)
      if (!payload.ok) return payload
      const updated = await pb.collection(collection).update(f.reject, {
        status: payload.status,
        review_note: payload.review_note,
      })
      return { ok: true, row: updated }
    }
    return { ok: false, error: "no review action" }
  }
}
