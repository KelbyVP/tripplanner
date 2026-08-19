/// <reference path="../pb_data/types.d.ts" />
/**
 * Presence of days.segment_time_offset_min.
 * record.get cannot tell omit from 0 after PrepareValue.
 */

function assertOffsetPresent(body, opts) {
  opts = opts || {}
  if (!body || typeof body !== "object") return { ok: true, skipped: true }
  if (!Object.prototype.hasOwnProperty.call(body, "segment_time_offset_min")) {
    if (opts.create) {
      return { ok: false, error: "days.segment_time_offset_min is required" }
    }
    return { ok: true }
  }
  var v = body.segment_time_offset_min
  if (typeof v !== "number" || !isFinite(v)) {
    return { ok: false, error: "days.segment_time_offset_min is required" }
  }
  return { ok: true, value: v }
}

module.exports = {
  assertOffsetPresent: assertOffsetPresent,
}
