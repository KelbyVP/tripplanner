/**
 * Review walk rows.
 *
 *   node host/tools/walk-review.mjs --summary
 *   node host/tools/walk-review.mjs --list
 *   node host/tools/walk-review.mjs --approve <id>
 *   node host/tools/walk-review.mjs --reject <id> --note "<reason>"
 *
 * The review step is the reason walk minutes are a pipeline output rather than
 * a hand-edited JSON file: nine rows, each showing its minutes, the sentence
 * saying what the walk follows, the method and model behind them, and the time
 * a traveler would have to start back.
 *
 * There is deliberately no `--approve --walk 30`. A payload override on the
 * approve path would fork the shared review module for one asset and would put
 * a typed number on a row whose `basis` and provenance describe a different
 * one. Correcting a number is `--reject <id> --note "..."` and a re-request.
 */
import { walkLib as lib, methodPack, ashoreLib, catalog, methodFor } from "./walk-hooks.mjs"
import { makeCanApprove, makeReviewCommand } from "./asset-review-lib.mjs"

/** The review CLI plumbing, from the one place all the twins read it. */
export {
  formatSummary,
  parseReviewFlags,
  rejectPayload,
  summarize,
} from "./asset-review-lib.mjs"

const SPEC = catalog.WALK_OF.days

/**
 * The one message for every unusable answer.
 *
 * `minutesPresent` already names each fault precisely, and the worker logs that
 * detail on the row's `error`. At the approve gate the reviewer does not need
 * the taxonomy - they need to know the row is not approvable and to look at it.
 */
export const EMPTY_CONTENT_ERROR =
  "walk minutes are missing, fractional, out of bounds, or have no basis"

/** Walk's half of the gate: two whole in-bounds minute counts and a basis. */
export const canApprove = makeCanApprove({
  provenanceComplete: (row) => lib.provenanceComplete(row),
  contentPresent: (row) => lib.minutesPresent(row, methodFor(SPEC)).ok,
  emptyContentError: EMPTY_CONTENT_ERROR,
})

/**
 * The minute of the ship day a traveler has to start back, both ways.
 *
 * `leaveByPreview` is one subtraction and returns minutes: no twelve-hour wrap,
 * no AM/PM, no zero pad, no ':' assembly, so this is not a second clock body in
 * the Brief 12 K22 sense. It is a mirror of the arithmetic in
 * features/leave-by/LeaveByEngine.cpp, pinned against that test's own triples
 * by host/tests/walk/preview.test.js - nothing structural ties the two, so a change
 * on the C++ side has to be mirrored by hand and the JS test then fails loudly.
 */
export function leaveByFor(row, allAboardMin, pack) {
  const p = pack || methodPack
  const contingency = p.contingency || {}
  const buffer = p.default_buffer_min
  return {
    walk: lib.leaveByPreview({
      mode: "walk",
      allAboardMin,
      walkMin: row && row.walk_min,
      contingencyWalk: contingency.walk,
      bufferMin: buffer,
    }),
    taxi: lib.leaveByPreview({
      mode: "taxi",
      allAboardMin,
      taxiMin: row && row.taxi_min,
      contingencyTaxi: contingency.taxi,
      bufferMin: buffer,
    }),
  }
}

function leaveByText(label, minutes) {
  return minutes == null
    ? "  leave by (" + label + "): not computable"
    : "  leave by (" + label + "): " + minutes + " min after midnight, ship time"
}

/**
 * One walk row as the block a reviewer reads.
 *
 * Every field goes through `text`, so a half-written row prints a blank rather
 * than the word "undefined". A reviewer reading "walk undefined min" cannot
 * tell a missing answer from a broken formatter, and this table is the last
 * thing anyone looks at before nine numbers ship.
 */
function text(value) {
  return value == null ? "" : String(value)
}

export function formatWalkRow(row, leaveBy, allAboardMin) {
  const r = row || {}
  const lines = [
    text(r.id) +
      " " +
      text(r.place_name) +
      ", " +
      text(r.country) +
      "  walk " +
      text(r.walk_min) +
      " min  taxi " +
      text(r.taxi_min) +
      " min",
    "  basis: " + text(r.basis),
    "  method: " +
      text(r.method_version) +
      "  prompt v" +
      text(r.prompt_version) +
      " " +
      text(r.prompt_hash).slice(0, 8),
    "  provider: " +
      text(r.provider_id) +
      " / " +
      text(r.model_id) +
      "  seed " +
      text(r.seed) +
      "  attempt " +
      (r.attempt || 1),
  ]
  if (allAboardMin != null) {
    lines.push("  all aboard " + allAboardMin + " min after midnight, ship time")
  }
  lines.push(leaveByText("walk", leaveBy.walk))
  lines.push(leaveByText("taxi", leaveBy.taxi))
  return lines
}

/**
 * Walk's `--list`: the row, plus the day's all-aboard time turned into the
 * leave-by a reviewer is really judging.
 *
 * `ashore_lib.parseShipTime` does the HH:MM conversion, rather than a second
 * parser living in a tool. A day that has gone, or one whose call times have
 * not been entered yet, leaves the leave-by blank instead of guessing: a
 * fabricated time is exactly the kind of number this whole pipeline exists to
 * stop shipping.
 */
export async function listWalks(pb, rows, io) {
  const opts = io || {}
  const listed = []
  for (const row of rows || []) {
    let day = null
    try {
      day =
        typeof opts.loadDay === "function"
          ? await opts.loadDay(pb, row)
          : await pb.collection("days").getOne(row.subject_id)
    } catch (err) {
      day = null
    }
    const allAboardMin = day ? ashoreLib.parseShipTime(day.all_aboard) : null
    const leaveBy = leaveByFor(row, allAboardMin)
    listed.push({
      row,
      day,
      allAboardMin,
      leaveBy,
      lines: formatWalkRow(row, leaveBy, allAboardMin),
    })
  }
  return { listed }
}

export const reviewCommand = makeReviewCommand({
  collection: "walks",
  canApprove,
  list: listWalks,
})
