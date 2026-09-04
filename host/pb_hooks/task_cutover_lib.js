/// <reference path="../pb_data/types.d.ts" />
/**
 * Pure task upsert cutover policy (Brief 04 K21).
 * No DB. Seed and cron apply the plan with their own I/O.
 *
 * concern_key unique + scope immutable after create → cash_order scope change
 * requires delete-then-create. Amount-bearing detail never lands on trip primary.
 */

var cash = require("./cash_planner_lib.js")
var policy = require("./task_policy_lib.js")

function asId(v) {
  return cash.asId(v)
}

/**
 * TDD step 2b.5 (gap S34): this was `indexOf(":cash_order") >= 0`, a policy
 * keyed on a substring in code. The namespace and its scope_bound flag are
 * pack rows now, so a second amount-bearing namespace is a row rather than a
 * second literal in this file - and the name no longer claims there can only
 * ever be one.
 */
function isScopeBoundConcern(ckey) {
  return policy.isScopeBound(ckey)
}

/**
 * Sanitize cash_order notice before any write.
 * Prefer notice.amount_bearing flag; never leave amount_bearing true on trip primary.
 *
 * @param {object} notice
 * @param {string} [tripPrimaryScopeId]
 * @returns {object} shallow copy of notice (possibly with detail stripped)
 */
function sanitizeCashOrderNotice(notice, tripPrimaryScopeId) {
  if (!notice || !isScopeBoundConcern(notice.concern_key)) {
    return notice
  }
  var out = Object.assign({}, notice)
  var scope = asId(out.scope_id)
  var primary = asId(tripPrimaryScopeId || out.trip_primary_scope_id)
  var amountBearing =
    out.amount_bearing === true ||
    (out.amount_bearing !== false && cash.isAmountBearingDetail(out.detail))

  if (amountBearing && primary && scope === primary) {
    out.detail = cash.genericCashOrderDetail()
    out.amount_bearing = false
  } else if (out.amount_bearing == null) {
    out.amount_bearing = amountBearing
  }
  return out
}

/**
 * Decide how to upsert a task given existing row (if any).
 *
 * @param {object|null} existing { scope_id|scope, state }
 * @param {object} notice  must already be sanitized
 * @returns {{ action: 'skip'|'create'|'update'|'delete_then_create', notice: object, reason?: string }}
 */
function planTaskUpsert(existing, notice) {
  if (!notice || !notice.concern_key) {
    return { action: "skip", notice: notice, reason: "no_concern" }
  }
  if (!asId(notice.scope_id)) {
    return { action: "skip", notice: notice, reason: "no_scope" }
  }

  if (!existing) {
    return { action: "create", notice: notice }
  }

  var state = String(existing.state || "")
  if (state === "confirmed" || state === "dismissed") {
    return { action: "skip", notice: notice, reason: "terminal_state" }
  }

  var existScope = asId(existing.scope_id || existing.scope)
  var wantScope = asId(notice.scope_id)

  var boundId = policy.scopeBoundIdOf(notice.concern_key)
  if (boundId && existScope && wantScope && existScope !== wantScope) {
    return {
      action: "delete_then_create",
      notice: notice,
      reason: boundId + "_scope_mismatch",
    }
  }

  return { action: "update", notice: notice }
}

module.exports = {
  isScopeBoundConcern: isScopeBoundConcern,
  sanitizeCashOrderNotice: sanitizeCashOrderNotice,
  planTaskUpsert: planTaskUpsert,
  asId: asId,
}
