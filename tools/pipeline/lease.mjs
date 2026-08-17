/**
 * Lease helpers shared by the artwork and caption workers.
 */
import crypto from "node:crypto"

export function newLeaseToken() {
  return crypto.randomBytes(16).toString("hex")
}

export function reclaimExpired(rows, now) {
  const t = now instanceof Date ? now : new Date(now)
  const out = []
  for (const row of rows || []) {
    if (row.status !== "generating") continue
    if (!row.lease_expires) continue
    if (new Date(row.lease_expires) < t) out.push(row)
  }
  return out
}

export function leaseExpiry(now, leaseMinutes, fallbackMinutes) {
  const t = now instanceof Date ? new Date(now.getTime()) : new Date(now)
  t.setUTCMinutes(
    t.getUTCMinutes() + (leaseMinutes || fallbackMinutes || 20)
  )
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

export function shouldContinueLoop(opts) {
  const o = opts || {}
  if (o.stop) return false
  const n = Number(o.intervalSeconds)
  if (!Number.isFinite(n) || n <= 0) return false
  return true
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
