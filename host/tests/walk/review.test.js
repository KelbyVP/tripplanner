/**
 * Seam: the walk review CLI -> makeCanApprove / makeReviewCommand.
 *
 * The review step is why walk minutes are a pipeline output and not a hand
 * edit. A `git diff` shows "18" becoming "25"; this table shows the minutes,
 * the sentence saying what the walk follows, the method and model that produced
 * them, and - the part a reviewer actually judges - the time they would have to
 * start back. Nine of those, once, is the whole job.
 *
 * The dispatch is not walk's. `--summary`, `--list`, `--approve` behind a gate
 * and `--reject` behind a required note are the same on every asset and come
 * from asset-review-lib.mjs. What is walk's is the gate's content half
 * (`minutesPresent`, the same function the worker checks with) and what
 * `--list` assembles.
 *
 * THERE IS NO `--approve --walk 30`. Correcting a number is `--reject` with a
 * note and then a re-request: an override would put a human-typed minute count
 * on a row whose `basis` and provenance describe a different one.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import { repoRoot } from "../support/repo-root.js"
import {
  canApprove,
  reviewCommand,
  listWalks,
  leaveByFor,
  formatWalkRow,
  EMPTY_CONTENT_ERROR,
  parseReviewFlags,
  summarize,
  formatSummary,
  rejectPayload,
} from "../../tools/walk-review-lib.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const methodPack = require(join(root, "host/pb_hooks/walk_method_pack.js"))

/** Everything walk_lib.PROVENANCE_FIELDS names, so the gate reaches content. */
function provenance(extras = {}) {
  return {
    prompt: "At the cruise port of Halifax, Canada: how long is the walk?",
    prompt_hash: "a".repeat(64),
    prompt_version: 1,
    method_version: methodPack.pack_version,
    provider_id: "fake",
    model_id: "fake",
    seed: 4242,
    params_json: "{}",
    ...extras,
  }
}

function reviewable(id, extras = {}) {
  return {
    id,
    status: "review",
    subject_collection: "days",
    subject_id: "day3",
    subject_key: "days:canada/halifax",
    role: "ashore",
    trip: "trip1",
    place_name: "Halifax",
    country: "Canada",
    walk_min: 18,
    taxi_min: 6,
    basis: "pier road to the town centre along the waterfront",
    attempt: 1,
    ...provenance(),
    ...extras,
  }
}

function fakePb(walks, days = {}) {
  const map = new Map(walks.map((w) => [w.id, { ...w }]))
  const updates = []
  return {
    updates,
    get: (id) => map.get(id),
    collection(name) {
      if (name === "days") {
        return {
          getOne: async (id) => {
            if (!days[id]) throw new Error("sql: no rows in result set")
            return { ...days[id] }
          },
        }
      }
      if (name === "walks") {
        return {
          getFullList: async ({ filter } = {}) => {
            const all = [...map.values()]
            return filter === 'status = "review"'
              ? all.filter((r) => r.status === "review")
              : all
          },
          getOne: async (id) => {
            const row = map.get(id)
            if (!row) throw new Error("sql: no rows in result set")
            return { ...row }
          },
          update: async (id, patch) => {
            updates.push({ id, patch })
            const cur = map.get(id) || { id }
            const next = { ...cur, ...patch }
            map.set(id, next)
            return next
          },
        }
      }
      throw new Error("unexpected collection " + name)
    },
  }
}

const HALIFAX_DAY = { id: "day3", date: "2026-09-28", all_aboard: "16:30" }

describe("canApprove", () => {
  it("a review row with provenance and usable minutes passes (expected)", () => {
    assert.deepEqual(canApprove(reviewable("w1")), { ok: true })
  })

  it("a requested row is refused on status (error)", () => {
    // Provenance deliberately complete: makeCanApprove checks provenance
    // FIRST, so a bare requested row would fail for the other reason.
    const got = canApprove(reviewable("w1", { status: "requested" }))
    assert.equal(got.ok, false)
    assert.match(got.error, /status is requested, not review/)
  })

  it("a blank prompt_hash is refused as incomplete provenance (error)", () => {
    const got = canApprove(reviewable("w1", { prompt_hash: "" }))
    assert.equal(got.ok, false)
    assert.match(got.error, /provenance incomplete/)
    assert.deepEqual(got.missing, ["prompt_hash"])
  })

  it("an empty basis is refused with the walk content error, verbatim (error)", () => {
    const got = canApprove(reviewable("w1", { basis: "" }))
    assert.equal(got.ok, false)
    assert.equal(got.error, EMPTY_CONTENT_ERROR)
  })

  it("fractional, negative and out-of-bounds minutes are all refused (boundary)", () => {
    for (const patch of [
      { walk_min: 12.5 },
      { walk_min: -1 },
      { walk_min: 999 },
      { taxi_min: 61 },
      { walk_min: null },
    ]) {
      const got = canApprove(reviewable("w1", patch))
      assert.equal(got.ok, false, JSON.stringify(patch) + " was approvable")
      assert.equal(got.error, EMPTY_CONTENT_ERROR)
    }
  })

  it("zero minutes both ways is approvable (boundary)", () => {
    assert.equal(canApprove(reviewable("w1", { walk_min: 0, taxi_min: 0 })).ok, true)
  })
})

describe("leaveByFor", () => {
  it("subtracts the walk, its contingency and the buffer (expected)", () => {
    // all aboard 16:30 = 990. walk 18 + contingency 0 + buffer 15 -> 957.
    const got = leaveByFor(reviewable("w1"), 990)
    assert.equal(got.walk, 957)
    // taxi 6 + contingency 5 + buffer 15 -> 964.
    assert.equal(got.taxi, 964)
  })

  it("no all-aboard time means no leave-by, not a guess (edge)", () => {
    const got = leaveByFor(reviewable("w1"), null)
    assert.equal(got.walk, null)
    assert.equal(got.taxi, null)
  })

  it("a walk longer than the day answers null rather than a negative (boundary)", () => {
    const got = leaveByFor(reviewable("w1", { walk_min: 120 }), 100)
    assert.equal(got.walk, null)
  })

  it("midnight all-aboard with zero legs is exactly zero (boundary)", () => {
    const got = leaveByFor(
      reviewable("w1", { walk_min: 0, taxi_min: 0 }),
      0
    )
    assert.equal(got.walk, null)
    const noBuffer = leaveByFor(reviewable("w1", { walk_min: 0 }), 15)
    assert.equal(noBuffer.walk, 0)
  })

  it("a pack with no contingency block at all answers, it does not throw (boundary)", () => {
    const got = leaveByFor(reviewable("w1"), 990, { default_buffer_min: 0 })
    // contingency absent reads as zero on both legs: 990 - 18 and 990 - 6.
    assert.equal(got.walk, 972)
    assert.equal(got.taxi, 984)
    // A missing row is not a throw. walk_lib treats an absent leg as zero
    // minutes (legMinutes), so all that is left is the buffer: 990 - 15.
    assert.equal(leaveByFor(null, 990).walk, 975)
  })
})

describe("formatWalkRow", () => {
  it("names the minutes, the basis, the method and the provider (expected)", () => {
    const lines = formatWalkRow(reviewable("w1"), { walk: 957, taxi: 964 }, 990)
    const text = lines.join("\n")
    assert.match(text, /w1 Halifax, Canada/)
    assert.match(text, /walk 18 min/)
    assert.match(text, /taxi 6 min/)
    assert.match(text, /basis: pier road to the town centre/)
    assert.match(text, new RegExp("method: " + methodPack.pack_version))
    assert.match(text, /provider: fake/)
    assert.match(text, /seed 4242/)
    assert.match(text, /all aboard 990/)
    assert.match(text, /leave by \(walk\): 957/)
    assert.match(text, /leave by \(taxi\): 964/)
  })

  it("an uncomputable leave-by says so rather than printing a number (edge)", () => {
    const text = formatWalkRow(reviewable("w1"), { walk: null, taxi: null }, null).join("\n")
    assert.match(text, /leave by \(walk\): not computable/)
    assert.doesNotMatch(text, /all aboard \d/)
  })

  it("a half-written row prints blanks rather than the word undefined (boundary)", () => {
    const text = formatWalkRow({}, { walk: null, taxi: null }, null).join("\n")
    assert.doesNotMatch(text, /undefined/)
    assert.match(text, /attempt 1/)
    const none = formatWalkRow(null, { walk: null, taxi: null }, null).join("\n")
    assert.doesNotMatch(none, /undefined/)
  })
})

describe("reviewCommand", () => {
  it("--list returns the review rows with their assembled block (expected)", async () => {
    const pb = fakePb(
      [reviewable("w1"), reviewable("w2", { status: "approved" })],
      { day3: HALIFAX_DAY }
    )
    const out = await reviewCommand(pb, parseReviewFlags(["--list"]))
    assert.equal(out.ok, true)
    assert.equal(out.rows.length, 1)
    assert.equal(out.listed.length, 1)
    assert.equal(out.listed[0].allAboardMin, 990)
    assert.equal(out.listed[0].leaveBy.walk, 957)
    assert.match(out.listed[0].lines.join("\n"), /basis:/)
  })

  it("a day the walk row points at that is gone leaves the leave-by blank (edge)", async () => {
    const pb = fakePb([reviewable("w1")], {})
    const out = await reviewCommand(pb, parseReviewFlags(["--list"]))
    assert.equal(out.ok, true)
    assert.equal(out.listed[0].allAboardMin, null)
    assert.equal(out.listed[0].leaveBy.walk, null)
    assert.match(out.listed[0].lines.join("\n"), /not computable/)
  })

  it("a day with no all_aboard yet is the same blank, not a zero (edge)", async () => {
    const pb = fakePb([reviewable("w1")], { day3: { id: "day3", all_aboard: "" } })
    const out = await reviewCommand(pb, parseReviewFlags(["--list"]))
    assert.equal(out.listed[0].allAboardMin, null)
  })

  it("--summary tallies every status through the shared formatter (edge)", async () => {
    const pb = fakePb([
      reviewable("w1"),
      reviewable("w2"),
      reviewable("w3", { status: "approved" }),
      reviewable("w4", { status: "failed" }),
    ])
    const out = await reviewCommand(pb, parseReviewFlags(["--summary"]))
    assert.equal(out.ok, true)
    assert.deepEqual(out.counts, { approved: 1, failed: 1, review: 2 })
    assert.equal(out.text, "approved 1\nfailed 1\nreview 2")
    assert.equal(out.text, formatSummary(summarize(await pb.collection("walks").getFullList())))
  })

  it("--approve on a good row writes approved (expected)", async () => {
    const pb = fakePb([reviewable("w1")])
    const out = await reviewCommand(pb, parseReviewFlags(["--approve", "w1"]))
    assert.equal(out.ok, true)
    assert.equal(out.row.status, "approved")
    assert.deepEqual(pb.updates, [{ id: "w1", patch: { status: "approved" } }])
  })

  it("--approve on a row the gate refuses writes nothing (error)", async () => {
    const pb = fakePb([reviewable("w1", { basis: "" })])
    const out = await reviewCommand(pb, parseReviewFlags(["--approve", "w1"]))
    assert.equal(out.ok, false)
    assert.equal(out.error, EMPTY_CONTENT_ERROR)
    assert.deepEqual(pb.updates, [])
  })

  it("--reject with a note writes the shared reject payload (edge)", async () => {
    const pb = fakePb([reviewable("w1")])
    const out = await reviewCommand(
      pb,
      parseReviewFlags(["--reject", "w1", "--note", "the pier is on the other side"])
    )
    assert.equal(out.ok, true)
    assert.deepEqual(pb.updates, [
      {
        id: "w1",
        patch: {
          status: "rejected",
          review_note: "the pier is on the other side",
        },
      },
    ])
    assert.deepEqual(rejectPayload("the pier is on the other side"), {
      ok: true,
      status: "rejected",
      review_note: "the pier is on the other side",
    })
  })

  it("--reject with no note is refused before any write (error)", async () => {
    const pb = fakePb([reviewable("w1")])
    const out = await reviewCommand(pb, parseReviewFlags(["--reject", "w1"]))
    assert.equal(out.ok, false)
    assert.match(out.error, /note is required/)
    assert.deepEqual(pb.updates, [])
  })

  it("no action at all is a named failure (error)", async () => {
    const pb = fakePb([reviewable("w1")])
    const out = await reviewCommand(pb, parseReviewFlags([]))
    assert.equal(out.ok, false)
    assert.match(out.error, /no review action/)
  })

  it("an empty queue summarises as none and lists nothing (boundary)", async () => {
    const pb = fakePb([])
    const summary = await reviewCommand(pb, parseReviewFlags(["--summary"]))
    assert.equal(summary.ok, true)
    assert.equal(summary.text, "none 0")
    const listed = await reviewCommand(pb, parseReviewFlags(["--list"]))
    assert.equal(listed.ok, true)
    assert.deepEqual(listed.rows, [])
    assert.deepEqual(listed.listed, [])
  })
})

describe("listWalks", () => {
  it("an io.loadDay seam replaces the days read entirely (boundary)", async () => {
    const asked = []
    const out = await listWalks(null, [reviewable("w1")], {
      loadDay: async (pb, row) => {
        asked.push(row.id)
        return { id: "day3", all_aboard: "17:00" }
      },
    })
    assert.deepEqual(asked, ["w1"])
    assert.equal(out.listed[0].allAboardMin, 1020)
    assert.equal(out.listed[0].leaveBy.walk, 987)
  })
})
