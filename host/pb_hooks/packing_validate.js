/**
 * Plan draft validate and private-key walk (Brief 07).
 * No database, no network, no clock, no filesystem.
 */

var PRIVATE_KEY_RE = /neckline/i

function walkPrivate(value, hits) {
  if (value == null) return
  if (typeof value !== "object") return
  if (Array.isArray(value)) {
    for (var i = 0; i < value.length; i++) walkPrivate(value[i], hits)
    return
  }
  var keys = Object.keys(value)
  for (var k = 0; k < keys.length; k++) {
    if (PRIVATE_KEY_RE.test(keys[k])) hits.push(keys[k])
    walkPrivate(value[keys[k]], hits)
  }
}

function assertNoPrivateLeak(plan) {
  var hits = []
  walkPrivate(plan, hits)
  if (hits.length) {
    throw new Error("neckline private key leaked: " + hits.join(", "))
  }
}

function reasonMissing(value) {
  return String(value == null ? "" : value).trim() === ""
}

function validatePlanDraft(plan, opts) {
  var errors = []
  var p = plan || {}
  var lines = Array.isArray(p.lines) ? p.lines : []
  for (var i = 0; i < lines.length; i++) {
    var line = lines[i] || {}
    if (line.decision && line.decision !== "include") continue
    if (!Array.isArray(line.covers_occasion_ids) || !line.covers_occasion_ids.length) {
      errors.push("include line missing covers_occasion_ids: " + (line.name || i))
    }
    if (reasonMissing(line.reason)) {
      errors.push("include line missing reason: " + (line.name || i))
    }
  }
  var leaveOut = Array.isArray(p.leave_out) ? p.leave_out : []
  for (var j = 0; j < leaveOut.length; j++) {
    var left = leaveOut[j] || {}
    if (reasonMissing(left.reason)) {
      errors.push("leave-out missing reason: " + (left.name || j))
    }
  }
  var gaps = Array.isArray(p.gaps) ? p.gaps : []
  for (var g = 0; g < gaps.length; g++) {
    var gap = gaps[g] || {}
    if (reasonMissing(gap.reason)) {
      errors.push("gap missing reason: " + (gap.id || gap.kind || g))
    }
  }
  try {
    assertNoPrivateLeak(p)
  } catch (err) {
    // assertNoPrivateLeak throws an Error and nothing else can reach here, so
    // there is no `|| err` fallback: a branch no input can take is a branch no
    // test can honestly cover.
    errors.push(String(err.message))
  }
  if (opts && opts.throwIfInvalid && errors.length) {
    throw new Error(errors.join("; "))
  }
  return { ok: errors.length === 0, errors: errors }
}

module.exports = {
  walkPrivate: walkPrivate,
  assertNoPrivateLeak: assertNoPrivateLeak,
  validatePlanDraft: validatePlanDraft,
}
