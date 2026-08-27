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
 * re-read as the BASELINE PREFIX - the `count` OLDEST rows by `(created, id)`,
 * which are exactly the rows the capture saw - and must still match exactly,
 * plus a floor that the live total never falls below the baseline count.
 * Deleting a baseline row still fails, which is the guarantee the equality
 * check provided. The prefix is cardinality, never a wall-clock cutoff: a
 * cutoff has to be measured at the instant of capture, cannot be recovered
 * afterwards, and if it is off in either direction the probe reports a
 * deletion that never happened.
 *
 * This table is the one home for the class. `host/tools/content-manifest-lib.mjs`
 * stamps it into the manifest and `host/tools/verify-prod.mjs` cross-checks the
 * manifest against it, so a hand-edited manifest cannot declare a pinned
 * collection append-only and silence its own gate.
 *
 * Membership is a claim about the tree, enforced by
 * `host/tests/tools/append_only_table.test.js`: a name here must have a create site
 * and no delete site under `host/tools/` or `host/pb_hooks/`. Write a purge tool and
 * the gate fails, which puts the decision back in the open.
 *
 * The census is FILE-scoped, not line-scoped, because neither real delete idiom
 * names its collection on the delete line: a tool binds the collection to a
 * variable first (`const log = pb.collection("notice_log")` ... `log.delete(id)`)
 * and a hook deletes the record object (`app.delete(existingRec)`). A line-level
 * check passes a working purge tool, so `deleteOffenders` intersects at file
 * scope: any file that both names an append-only collection and calls delete is
 * an offender until `DELETE_ALLOW` cites why its delete targets something else.
 */

export const PINNED = "pinned"
export const APPEND_ONLY_CLASS = "append-only"

export const APPEND_ONLY = Object.freeze({
  notice_log:
    "host/tools/deliver-notices.mjs:107,129 create only; no update or delete site",
  artworks:
    "host/tools/artwork-request-lib.mjs:172 creates; workers and exporters only update; no delete site",
  captions:
    "host/tools/caption-request-lib.mjs:181 creates; workers and exporters only update; no delete site",
})

export function growthClass(name) {
  return Object.prototype.hasOwnProperty.call(APPEND_ONLY, String(name))
    ? APPEND_ONLY_CLASS
    : PINNED
}

export function isGrowthClass(value) {
  return value === PINNED || value === APPEND_ONLY_CLASS
}

// Any delete call shape: `x.delete(`, `app.delete(`, `col . delete (`.
const DELETE_CALL = /\.\s*delete\s*\(/

// Prose is not a call site: this very file documents `log.delete(id)` as the
// shape it hunts. Block comments and whole-line `//` comments come out before
// the census; a `//` in the middle of a code line is left alone, so a trailing
// comment can never swallow a delete that follows it on the same line.
function stripComments(text) {
  return String(text)
    .replace(/\/\*[\s\S]*?\*\//g, " ")
    .split(/\r?\n/)
    .filter((line) => !/^\s*\/\//.test(line))
    .join("\n")
}

// Files whose delete provably targets a collection other than the append-only
// one they mention. Each entry must cite why. Empty today: the tree's only two
// delete sites (host/tools/task-upsert-sdk.mjs, host/pb_hooks/reminders_eval_io.js)
// delete `tasks` and name no append-only collection at all.
export const DELETE_ALLOW = Object.freeze({})

// `files` is [{ path, text }]. Returns one line per offending file, sorted.
export function deleteOffenders(files, allow) {
  const list = Array.isArray(files) ? files : []
  const exempt = allow || DELETE_ALLOW
  const names = Object.keys(APPEND_ONLY)
  const out = []
  for (const file of list) {
    const path = String((file && file.path) || "")
    const text = stripComments((file && file.text) || "")
    if (!DELETE_CALL.test(text)) continue
    const named = names.filter((name) => text.includes(name))
    if (named.length < 1) continue
    if (Object.prototype.hasOwnProperty.call(exempt, path)) continue
    out.push(path + " deletes and names " + named.sort().join(", "))
  }
  return out.sort()
}
