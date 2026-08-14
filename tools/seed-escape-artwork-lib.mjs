/**
 * Request Escape trip artwork rows (Brief 08).
 * Live duplicates are cache hits. Does not run the worker.
 */
import { requestArtwork } from "./artwork-request-lib.mjs"

const LIVE_DUP = /live artwork already exists/

export function formatSeedArtworkLog(counts) {
  const created = counts && counts.created
  const skipped = counts && counts.skipped
  return (
    "OK seed-escape-artwork created " +
    Number(created || 0) +
    " skipped " +
    Number(skipped || 0)
  )
}

export async function seedTripArtwork(pb, opts) {
  const options = opts || {}
  const createdBy = options.createdBy
  const requestFn = options.requestFn || requestArtwork
  if (!createdBy) {
    return { ok: false, error: "created_by required" }
  }
  const result = await requestFn(pb, { trip: options.tripId }, createdBy)
  if (!result) {
    return { ok: false, error: "request failed" }
  }
  if (result.ok) {
    const rows = Array.isArray(result.rows) ? result.rows : []
    const skippedRows = Array.isArray(result.skipped) ? result.skipped : []
    return {
      ok: true,
      created: rows.length,
      skipped: skippedRows.length,
      rows,
      skippedRows,
    }
  }
  const error = String(result.error || "request failed")
  if (LIVE_DUP.test(error)) {
    return {
      ok: true,
      created: 0,
      skipped: 1,
      rows: [],
      skippedRows: [{ id: result.id, error }],
    }
  }
  return { ok: false, error }
}
