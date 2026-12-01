/// <reference path="../../pb_data/types.d.ts" />
/**
 * Pure coalescing. Given the live rows for one subject key, what should the
 * engine do?
 *
 * The two policies are opposites, and that is deliberate:
 *
 *   skip-if-live            Brief 08. A finished postcard is a cache hit, so
 *                           approved and published are live and a second row
 *                           is never created.
 *   restamp-and-supersede   Brief 09 K25. A finished sentence must refresh, so
 *                           only pending rows are live: a moved facts_hash
 *                           restamps the pending row, or supersedes last-good.
 *
 * An engine that defaulted either way would silently break the other asset
 * type, so the policy is a descriptor slot and an unknown one raises.
 *
 * No app, no clock, no console.
 */

/**
 * Does this row hold the key the subject is asking for?
 *
 * `partitionField` is the extra column that narrows the key space. Artwork has
 * none: a stop key is unique on its own. A caption key is a calendar date, and
 * a date repeats across trips, so Brief 09 K6 makes the live key
 * (trip, subject_key, role). A row with no partition value still matches, the
 * way the old sameKey did, so a half-written row is never treated as free.
 */
function matches(row, ctx) {
  if (!row) return false
  if (row.subject_key !== ctx.subjectKey) return false
  if (row.role !== ctx.role) return false
  var field = ctx.partitionField
  if (!field || !ctx.partition) return true
  if (!row[field]) return true
  return row[field] === ctx.partition
}

/** The first row in one of these statuses that holds the key, or null. */
function findByStatus(rows, ctx, statuses) {
  var list = Array.isArray(rows) ? rows : []
  var wanted = statuses || []
  var c = ctx || {}
  for (var i = 0; i < list.length; i++) {
    var row = list[i]
    if (!matches(row, c)) continue
    if (wanted.indexOf(row.status) >= 0) return row
  }
  return null
}

/** Brief 08's cache-hit test, kept as its own name because it reads as one. */
function liveDuplicateExists(rows, subjectKey, role, statuses, ctx) {
  if (!Array.isArray(rows) || !subjectKey) return false
  var c = ctx || {}
  return !!findByStatus(
    rows,
    {
      subjectKey: subjectKey,
      role: role,
      partitionField: c.partitionField,
      partition: c.partition,
    },
    statuses
  )
}

function decide(rows, policy, ctx) {
  var c = ctx || {}
  var list = Array.isArray(rows) ? rows : []
  if (policy === "skip-if-live") {
    return findByStatus(list, c, c.liveStatuses)
      ? { action: "noop" }
      : { action: "create" }
  }
  if (policy === "restamp-and-supersede") {
    var pending = findByStatus(list, c, c.liveStatuses)
    if (pending) {
      return pending.facts_hash === c.factsHash
        ? { action: "noop", id: pending.id }
        : { action: "restamp", id: pending.id }
    }
    var lastGood = findByStatus(list, c, c.lastGoodStatuses)
    if (!lastGood) return { action: "create" }
    return lastGood.facts_hash === c.factsHash
      ? { action: "noop", id: lastGood.id }
      : { action: "create", supersedes: lastGood.id }
  }
  throw new Error("pipeline: unknown coalescePolicy " + policy)
}

/**
 * One request decision for every asset type.
 *
 * `skip-if-live` answers a cache hit as `LIVE_DUPLICATE` so a caller can
 * branch on the code. A caption noop is a facts match, not a duplicate, and
 * stays `ok`.
 */
function requestAsset(descriptor, subject) {
  var desc = descriptor || {}
  var sub = subject || {}
  var ctx = {
    subjectKey: sub.subjectKey,
    role: sub.role,
    partitionField: desc.partitionField,
    partition: sub.partition || "",
    liveStatuses: desc.liveStatuses,
    lastGoodStatuses: desc.lastGoodStatuses,
    factsHash: String(sub.factsHash || ""),
  }
  var decision = decide(sub.rows, desc.coalescePolicy, ctx)
  if (decision.action === "noop" && desc.coalescePolicy === "skip-if-live") {
    var hit = findByStatus(sub.rows, ctx, desc.liveStatuses)
    return {
      ok: false,
      code: "LIVE_DUPLICATE",
      id: hit && hit.id,
      subject_key: sub.subjectKey,
      decision: decision,
    }
  }
  return { ok: true, code: decision.action, decision: decision }
}

module.exports = {
  matches: matches,
  findByStatus: findByStatus,
  liveDuplicateExists: liveDuplicateExists,
  decide: decide,
  requestAsset: requestAsset,
}
