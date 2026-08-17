/**
 * Shared worker queue. Domain tools supply pickRequested, prepare, and runJob.
 */
import {
  reclaimExpired,
  canLease,
  leaseExpiry,
  newLeaseToken,
} from "./lease.mjs"

export function pickRequested(rows, maxItems, pred) {
  const cap = maxItems == null ? 1 : maxItems
  return (rows || [])
    .filter((r) => r && r.status === "requested")
    .filter((r) => typeof pred !== "function" || pred(r))
    .slice()
    .sort((a, b) => String(a.created || "").localeCompare(String(b.created || "")))
    .slice(0, cap)
}

export async function processQueue(opts) {
  const o = opts || {}
  const rows = o.rows || []
  const t = o.now || new Date()
  const updateRow = o.updateRow
  const getRow = o.getRow
  const log = o.log || []
  const pick = typeof o.pickRequested === "function" ? o.pickRequested : pickRequested
  const maxItems = o.maxItems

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
  const held = rows.filter((r) => {
    return (
      r.status === "generating" &&
      r.lease_expires &&
      new Date(r.lease_expires) >= t
    )
  })
  for (const h of held) {
    log.push({ id: h.id, result: "skipped" })
  }
  const batch = pick(rows, maxItems)
  if (batch.length < 1 && held.length < 1 && log.every((l) => l.result !== "reclaimed")) {
    return { ok: true, processed: 0, log }
  }
  let processed = 0
  for (const row of batch) {
    const started = Date.now()
    if (typeof o.prepare === "function") {
      const prep = await o.prepare({
        row,
        now: t,
        updateRow,
        getRow,
        log,
        started,
        opts: o,
      })
      if (prep && prep.skip) {
        log.push({ id: row.id, result: "skipped" })
        continue
      }
      if (prep && prep.failed) {
        processed += 1
        continue
      }
    }
    const current = typeof getRow === "function" ? await getRow(row.id) : row
    if (!canLease(current, t)) {
      log.push({ id: row.id, result: "skipped" })
      continue
    }
    const lease = leaseExpiry(t, o.leaseMinutes, o.fallbackMinutes)
    const token = newLeaseToken()
    const extra =
      typeof o.leaseFields === "function" ? o.leaseFields(row, current) || {} : {}
    await updateRow(row.id, {
      status: "generating",
      lease_expires: lease,
      lease_token: token,
      ...extra,
    })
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
      Object.assign(row, heldRow)
    } else {
      row.status = "generating"
      row.lease_expires = lease
      row.lease_token = token
    }
    const job =
      typeof o.runJob === "function"
        ? await o.runJob({
            row,
            now: t,
            updateRow,
            getRow,
            log,
            started,
            opts: o,
          })
        : { processed: true }
    if (!job || job.processed !== false) processed += 1
  }
  return { ok: true, processed, log }
}
