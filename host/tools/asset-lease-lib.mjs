/**
 * One lease/claim/queue engine for every asset worker (invariant I3, asset level).
 *
 * The artwork worker and the caption worker held byte-identical copies of the
 * claim protocol: reclaim expired leases, skip held leases, re-check that the
 * row is still leasable, write a lease with a random token, then re-read and
 * verify the token won the race. Two copies of a state machine drift silently
 * -- that is the shape that let `captions` miss the autodate fields `artworks`
 * got.
 *
 * The asset PHYSICS stay separate and are injected: what a row needs before it
 * may be leased (`preflight`), what extra fields go on the lease write
 * (`leaseExtra`), and the per-asset generation body (`processRow`). Artwork
 * renders once and attaches a binary; caption runs a uniqueness-gated loop
 * (Brief 09 K25/K26). Forcing those two together would need union flags, which
 * is the merge CLAUDE.md forbids.
 */
import crypto from "node:crypto"
import { byFifo } from "./lib/row-order.mjs"

/** Statuses a worker must never overwrite: someone already decided this row. */
export const TERMINAL = {
  rejected: true,
  failed: true,
  superseded: true,
  published: true,
}

/** Caption and walk also refuse to overwrite a person's `approved`. */
export function withTerminal(extra) {
  return Object.assign({}, TERMINAL, extra || {})
}

export function newLeaseToken() {
  return crypto.randomBytes(16).toString("hex")
}

/** Generating rows whose lease ran out, so another worker may take them. */
export function reclaimExpired(rows, now) {
  const t = now instanceof Date ? now : new Date(now)
  const out = []
  for (const row of rows || []) {
    if (!row) continue
    if (row.status !== "generating") continue
    if (!row.lease_expires) continue
    if (new Date(row.lease_expires) < t) out.push(row)
  }
  return out
}

export function leaseExpiry(now, leaseMinutes, fallbackMinutes = 20) {
  const t = now instanceof Date ? new Date(now.getTime()) : new Date(now)
  t.setUTCMinutes(t.getUTCMinutes() + (leaseMinutes || fallbackMinutes))
  return t.toISOString()
}

export function canLease(row, now) {
  if (!row) return false
  if (row.status === "requested") return true
  const t = now instanceof Date ? now : new Date(now)
  return (
    row.status === "generating" &&
    Boolean(row.lease_expires) &&
    new Date(row.lease_expires) < t
  )
}

export function claimableFilter(now) {
  const t = now instanceof Date ? now : new Date(now)
  return (
    'status = "requested" || (status = "generating" && lease_expires < "' +
    t.toISOString() +
    '")'
  )
}

export function parseParamsJson(row) {
  const raw = row && row.params_json
  if (raw == null || raw === "") return {}
  if (typeof raw === "object" && !Array.isArray(raw)) return raw
  try {
    const parsed = JSON.parse(String(raw))
    if (parsed && typeof parsed === "object" && !Array.isArray(parsed)) return parsed
    return {}
  } catch (err) {
    return {}
  }
}

export function shouldContinueLoop(opts) {
  const o = opts || {}
  if (o.stop) return false
  const n = Number(o.intervalSeconds)
  if (!Number.isFinite(n) || n <= 0) return false
  return true
}

/**
 * The claimable batch, oldest request first. `eligible` is the asset-side
 * filter: the caption queue skips override rows and rows that already carry
 * text (Brief 09 K25); artwork has no such filter.
 *
 * The order is `byFifo` -- created ascending with id as the final tiebreak
 * (defect C46). Two rows back-filled by 012_autodate.js share the sentinel
 * `created`, so a timestamp-only comparator ties on them and the cap takes
 * whichever row PocketBase happened to return first; on the next pass it can
 * take the other, and one subject starves while the other is re-leased.
 */
export function pickRequested(rows, cap, eligible = () => true) {
  const n = cap == null ? 1 : cap
  return (rows || [])
    .filter((r) => r && r.status === "requested")
    .filter((r) => eligible(r))
    .slice()
    .sort(byFifo)
    .slice(0, n)
}

/** The status as STORED, not as remembered, so a concurrent decision wins. */
export async function storedStatus(getRow, row) {
  if (typeof getRow === "function") {
    const cur = await getRow(row.id)
    return cur && cur.status
  }
  return row && row.status
}

export async function failRow({
  updateRow,
  row,
  error,
  log,
  getRow,
  terminal = TERMINAL,
  patch = {},
}) {
  const status = await storedStatus(getRow, row)
  if (terminal[status]) {
    log.push({
      id: row.id,
      subject_key: row.subject_key,
      result: "skipped",
      error: "already " + status,
      seconds: 0,
    })
    return
  }
  await updateRow(row.id, {
    status: "failed",
    error,
    lease_expires: "",
    lease_token: "",
    ...patch,
  })
  log.push({
    id: row.id,
    subject_key: row.subject_key,
    result: "failed",
    error,
    seconds: 0,
  })
}

/**
 * The claim protocol, once.
 *
 *   rows, now, max, leaseMinutes, updateRow, getRow  -- the queue and its store
 *   eligible    (row) -> boolean         extra pickRequested filter
 *   preflight   (row) -> {ok, error?, patch?}  !ok fails the row WITHOUT
 *                                        leasing it, merging `patch` into the
 *                                        failed write (artwork bumps `attempt`)
 *   leaseExtra  (row, current) -> fields merged into the generating patch
 *   processRow  async (row, ctx) -> {processed?}   the per-asset body
 *
 * ctx carries { log, started, pre, leased, lease, token, now }. `leased` is the
 * row as re-read after the lease write, or null when there is no getRow.
 * processRow returning nothing counts as one processed row.
 */
export async function runQueue({
  rows,
  now,
  max,
  leaseMinutes,
  updateRow,
  getRow,
  eligible,
  preflight,
  leaseExtra,
  processRow,
}) {
  const t = now || new Date()
  const log = []
  for (const expired of reclaimExpired(rows, t)) {
    await updateRow(expired.id, {
      status: "requested",
      attempt: (expired.attempt || 1) + 1,
      lease_expires: "",
      lease_token: "",
      error: "lease expired",
    })
    expired.status = "requested"
    expired.attempt = (expired.attempt || 1) + 1
    log.push({ id: expired.id, result: "reclaimed" })
  }
  // A lease that is still held belongs to another worker. Say so and move on.
  const held = (rows || []).filter((r) => {
    return (
      r &&
      r.status === "generating" &&
      r.lease_expires &&
      new Date(r.lease_expires) >= t
    )
  })
  for (const h of held) {
    log.push({ id: h.id, result: "skipped" })
  }
  const batch = pickRequested(rows, max, eligible)
  if (
    batch.length < 1 &&
    held.length < 1 &&
    log.every((l) => l.result !== "reclaimed")
  ) {
    return { ok: true, processed: 0, log }
  }
  let processed = 0
  for (const row of batch) {
    const started = Date.now()
    let pre = { ok: true }
    if (typeof preflight === "function") {
      pre = await preflight(row)
      if (!pre.ok) {
        await failRow({
          updateRow,
          row,
          error: pre.error,
          log,
          getRow,
          patch: pre.patch || {},
        })
        processed += 1
        continue
      }
    }
    const current = typeof getRow === "function" ? await getRow(row.id) : row
    if (!canLease(current, t)) {
      log.push({ id: row.id, result: "skipped" })
      continue
    }
    const lease = leaseExpiry(t, leaseMinutes)
    const token = newLeaseToken()
    const extra =
      typeof leaseExtra === "function" ? leaseExtra(row, current) || {} : {}
    await updateRow(row.id, {
      status: "generating",
      lease_expires: lease,
      lease_token: token,
      ...extra,
    })
    let leased = null
    if (typeof getRow === "function") {
      const heldRow = await getRow(row.id)
      if (
        !heldRow ||
        heldRow.status !== "generating" ||
        String(heldRow.lease_token || "") !== token
      ) {
        log.push({ id: row.id, result: "skipped" })
        continue
      }
      leased = heldRow
    }
    const outcome = await processRow(row, {
      log,
      started,
      pre,
      leased,
      lease,
      token,
      now: t,
    })
    processed += outcome && outcome.processed != null ? outcome.processed : 1
  }
  return { ok: true, processed, log }
}
