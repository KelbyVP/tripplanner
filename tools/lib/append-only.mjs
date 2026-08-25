/**
 * Growth class of a production collection, in code.
 *
 * A content manifest pins every collection to an exact row count and an exact
 * sha256 of its sorted ids. That is the right assertion for a curated table and
 * the wrong one for a table that gains rows during normal operation: the pin is
 * scheduled to go red the first time the app does its job. `notice_log` grew
 * 106 -> 130 -> 142 with nothing wrong.
 *
 * An append-only collection is NOT skipped by the probe. Its pinned pair is
 * re-read as the BASELINE PREFIX - the rows with `created <= cutoff` - and must
 * still match exactly, plus a floor that the live total never falls below the
 * baseline count. Deleting a baseline row still fails, which is the guarantee
 * the equality check provided.
 *
 * This table is the one home for the class. `tools/content-manifest-lib.mjs`
 * stamps it into the manifest and `tools/verify-prod.mjs` cross-checks the
 * manifest against it, so a hand-edited manifest cannot declare a pinned
 * collection append-only and silence its own gate.
 *
 * Membership is a claim about the tree, enforced by
 * `tests/tools/append_only_table.test.js`: a name here must have a create site
 * and no delete site under `tools/` or `pb/pb_hooks/`. Write a purge tool and
 * the gate fails, which puts the decision back in the open.
 */

export const PINNED = "pinned"
export const APPEND_ONLY_CLASS = "append-only"

export const APPEND_ONLY = Object.freeze({
  notice_log:
    "tools/deliver-notices.mjs:107,129 create only; no update or delete site",
  artworks:
    "tools/artwork-request-lib.mjs:172 creates; workers and exporters only update; no delete site",
  captions:
    "tools/caption-request-lib.mjs:181 creates; workers and exporters only update; no delete site",
})

export function growthClass(name) {
  return Object.prototype.hasOwnProperty.call(APPEND_ONLY, String(name))
    ? APPEND_ONLY_CLASS
    : PINNED
}

export function isGrowthClass(value) {
  return value === PINNED || value === APPEND_ONLY_CLASS
}
