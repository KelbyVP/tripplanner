/**
 * C46: the pipeline comparators have no deterministic tiebreak.
 *
 * WHY THIS EXISTS
 * ---------------
 * 012_autodate.js adds the autodate pair to a data dir built before it, and
 * backfills `created = updated = '1970-01-01 00:00:00.000Z'` for every row that
 * was already there -- PocketBase adds an autodate column as
 * `TEXT DEFAULT '' NOT NULL` and does not backfill, so without that UPDATE every
 * legacy row would keep `created = ''`.
 *
 * The sentinel fixes legacy-vs-NEW. It does not fix legacy-vs-LEGACY: two rows
 * written before the migration carry the SAME instant, every comparison returns
 * 0, and V8's stable sort hands the decision to whatever order PocketBase
 * happened to return. That is the same silent failure the autodate defect had --
 * a stale published caption can keep the `subject_key|role` slot and the
 * regenerated one is superseded, with no error -- only now it needs two legacy
 * rows instead of any two rows.
 *
 * tests/caption/export_republish.test.js is the sibling: it covers legacy-vs-new
 * and is green. This file covers legacy-vs-legacy, and the mixed case that a
 * careless fix would break.
 *
 * THE KEY
 * -------
 * docs/tdd-01-architecture.md:554 names the shape: `host/tools/lib/row-order.mjs`,
 * `byFifo` = created asc + id asc, `byRecency` = created desc + id desc. The
 * sort key is `created`, NOT `updated || created`, because the exporter's own
 * status writes bump `updated`. PocketBase ids are monotonic, so id is a sound
 * final tiebreak -- and only a final one: it must never override a genuine
 * difference in `created`, which is what the mixed cases below pin down.
 *
 * WHICH IMPLEMENTATIONS
 * ---------------------
 * The doc says Phase 2.4 collapsed this to two call sites. It did not. The
 * shared engine (host/tools/asset-lease-lib.mjs, host/tools/asset-export-lib.mjs) is
 * authored but NOT wired: nothing under host/tools/ imports it. host/tools/artwork-worker.mjs
 * and host/tools/caption-worker.mjs still call the copies in artwork-worker-lib.mjs
 * and caption-worker-lib.mjs, and the two bundle exporters still hold their own
 * pickPublishSet. So a fix applied only to the shared engine would leave the
 * defect live in every path production runs. Each table below therefore names
 * every implementation the tree still has.
 *
 * Fixtures fabricate nothing: assertRowShape holds every key to the field set
 * derived by replaying host/pb_migrations, so a field can only appear here because
 * a migration writes it.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"

import { byFifo, byRecency } from "../../tools/lib/row-order.mjs"
import { pickRequested as sharedPickRequested } from "../../tools/asset-lease-lib.mjs"
import { pickPublishSet as sharedPickPublishSet } from "../../tools/asset-export-lib.mjs"
import { pickRequested as captionPickRequested } from "../../tools/caption-worker-lib.mjs"
import { pickRequested as artworkPickRequested } from "../../tools/artwork-worker-lib.mjs"
import { pickPublishSet as captionPickPublishSet } from "../../tools/export-caption-bundle-lib.mjs"
import { pickPublishSet as artworkPickPublishSet } from "../../tools/export-artwork-bundle-lib.mjs"
import { assertRowShape } from "../schema/row_shape.js"

/** What 012_autodate.js writes onto a row that predates it. */
const SENTINEL = "1970-01-01 00:00:00.000Z"

/** A row created after 012 ran, so it carries a real instant. */
const REAL_EARLY = "2026-08-22 09:15:00.000Z"
const REAL_LATE = "2026-08-22 11:40:00.000Z"

const SUBJECT_KEY = "days:2026-09-30"

/**
 * PocketBase ids are monotonic, so the lexicographically lower id was created
 * first. LOW and HIGH are two legacy rows for the same subject: HIGH is the
 * later one, and it is the one that must win a recency contest.
 */
const CAP_LOW = "cap00000000001a"
const CAP_HIGH = "cap00000000002b"
const ART_LOW = "art00000000001a"
const ART_HIGH = "art00000000002b"

function captionRow(id, extras = {}) {
  return assertRowShape("captions", {
    id,
    collectionName: "captions",
    subject_collection: "days",
    subject_id: "day00000000006",
    subject_key: SUBJECT_KEY,
    role: "hero",
    status: "published",
    text: "We sat on the rail.",
    prompt_source: "derived",
    attempt: 1,
    created: SENTINEL,
    updated: SENTINEL,
    ...extras,
  })
}

function artworkRow(id, extras = {}) {
  return assertRowShape("artworks", {
    id,
    collectionName: "artworks",
    subject_collection: "days",
    subject_id: "day00000000006",
    subject_key: SUBJECT_KEY,
    role: "hero",
    status: "published",
    prompt_source: "derived",
    attempt: 1,
    created: SENTINEL,
    updated: SENTINEL,
    ...extras,
  })
}

/**
 * A queue row. The caption worker skips rows that already carry text
 * (Brief 09 K25), so a claimable caption has none.
 */
function captionQueued(id, extras = {}) {
  return captionRow(id, { status: "requested", text: "", ...extras })
}

function artworkQueued(id, extras = {}) {
  return artworkRow(id, { status: "requested", ...extras })
}

/** Every pickPublishSet the tree still has, with the row shape each one sees. */
const PUBLISH_IMPLS = [
  ["asset-export-lib (shared engine)", sharedPickPublishSet, captionRow],
  ["export-caption-bundle-lib (wired)", captionPickPublishSet, captionRow],
  ["export-artwork-bundle-lib (wired)", artworkPickPublishSet, artworkRow],
]

/** Every pickRequested the tree still has. */
const REQUEST_IMPLS = [
  ["asset-lease-lib (shared engine)", sharedPickRequested, captionQueued],
  ["caption-worker-lib (wired)", captionPickRequested, captionQueued],
  ["artwork-worker-lib (wired)", artworkPickRequested, artworkQueued],
]

describe("C46 row-order: the comparators themselves", () => {
  it("byFifo and byRecency are exact inverses on distinct rows (expected)", () => {
    const a = { id: CAP_LOW, created: REAL_EARLY }
    const b = { id: CAP_HIGH, created: REAL_LATE }
    assert.equal(byFifo(a, b), -1)
    assert.equal(byFifo(b, a), 1)
    assert.equal(byRecency(a, b), 1)
    assert.equal(byRecency(b, a), -1)
  })

  it("the id tiebreak runs only when created is equal (expected)", () => {
    const low = { id: CAP_LOW, created: SENTINEL }
    const high = { id: CAP_HIGH, created: SENTINEL }
    assert.equal(byFifo(low, high), -1)
    assert.equal(byRecency(low, high), 1)
    // The SAME row compared with itself is the only legal 0.
    assert.equal(byFifo(low, { ...low }), 0)
    assert.equal(byRecency(low, { ...low }), 0)
  })

  it("a row with no created is oldest, and still not a tie (boundary)", () => {
    const blank = { id: CAP_HIGH }
    const dated = { id: CAP_LOW, created: SENTINEL }
    assert.equal(byFifo(blank, dated), -1, "no recorded creation time is oldest")
    assert.equal(byRecency(blank, dated), 1)

    const nulled = { id: CAP_LOW, created: null }
    const empty = { id: CAP_HIGH, created: "" }
    // Both normalise to "", so the id decides -- never 0.
    assert.equal(byFifo(nulled, empty), -1)
    assert.equal(byRecency(nulled, empty), 1)
  })

  it("null and id-less rows do not throw and do not tie (error)", () => {
    assert.equal(byFifo(null, { id: CAP_LOW, created: SENTINEL }), -1)
    assert.equal(byRecency(null, { id: CAP_LOW, created: SENTINEL }), 1)
    assert.equal(byFifo({ id: CAP_LOW, created: SENTINEL }, null), 1)
    assert.equal(byRecency({ id: CAP_LOW, created: SENTINEL }, null), -1)
    assert.equal(byFifo(null, null), 0)
    assert.equal(byRecency(null, null), 0)
    assert.equal(byFifo({ created: SENTINEL }, { id: null, created: SENTINEL }), 0)
    assert.equal(byRecency({ created: SENTINEL }, { id: null, created: SENTINEL }), 0)
  })
})

describe("C46 pickPublishSet: two legacy rows must not tie", () => {
  for (const [label, pickPublishSet, row] of PUBLISH_IMPLS) {
    const lowId = row === artworkRow ? ART_LOW : CAP_LOW
    const highId = row === artworkRow ? ART_HIGH : CAP_HIGH

    it(label + ": the later legacy row wins, in both input orders (expected)", () => {
      const older = () => row(lowId)
      const newer = () => row(highId)

      const forward = pickPublishSet([older(), newer()], "hero")
      assert.equal(
        forward.publish[0].id,
        highId,
        "with both rows on the 012 sentinel the later id must take the " +
          "subject_key|role slot"
      )
      assert.deepEqual(
        forward.supersede.map((r) => r.id),
        [lowId]
      )

      const reversed = pickPublishSet([newer(), older()], "hero")
      assert.equal(
        reversed.publish[0].id,
        highId,
        "the winner must not depend on the order getFullList happened to return"
      )
      assert.deepEqual(
        reversed.supersede.map((r) => r.id),
        [lowId]
      )
    })

    it(label + ": a real timestamp still beats the sentinel, whatever the ids (edge)", () => {
      // The sentinel row carries the HIGHER id, so an id-only sort would hand
      // it the slot. `created` must decide first; id is only the tiebreak.
      const legacy = () => row(highId)
      const fresh = () =>
        row(lowId, { created: REAL_EARLY, updated: REAL_EARLY })

      for (const rows of [
        [legacy(), fresh()],
        [fresh(), legacy()],
      ]) {
        const out = pickPublishSet(rows, "hero")
        assert.equal(
          out.publish[0].id,
          lowId,
          "a row created after 012 is genuinely newer than a sentinel row; " +
            "the id tiebreak must not override that"
        )
      }
    })

    it(label + ": two real timestamps are decided by created, not by id (edge)", () => {
      const earlier = () =>
        row(highId, { created: REAL_EARLY, updated: REAL_EARLY })
      const later = () => row(lowId, { created: REAL_LATE, updated: REAL_LATE })

      for (const rows of [
        [earlier(), later()],
        [later(), earlier()],
      ]) {
        assert.equal(
          pickPublishSet(rows, "hero").publish[0].id,
          lowId,
          "created decides; the lower id here is the later row"
        )
      }
    })
  }
})

describe("C46 pickRequested: two legacy rows must not tie", () => {
  for (const [label, pickRequested, row] of REQUEST_IMPLS) {
    const lowId = row === artworkQueued ? ART_LOW : CAP_LOW
    const highId = row === artworkQueued ? ART_HIGH : CAP_HIGH

    it(label + ": the earlier legacy row is leased first, in both orders (expected)", () => {
      const older = () => row(lowId, { subject_key: "days:2026-09-30" })
      const newer = () => row(highId, { subject_key: "days:2026-10-01" })

      assert.deepEqual(
        pickRequested([older(), newer()], 2).map((r) => r.id),
        [lowId, highId],
        "the queue is oldest-first; with both rows on the 012 sentinel the " +
          "lower id must be leased first"
      )
      assert.deepEqual(
        pickRequested([newer(), older()], 2).map((r) => r.id),
        [lowId, highId],
        "lease order must not depend on the order getFullList returned"
      )
      assert.deepEqual(
        pickRequested([newer(), older()], 1).map((r) => r.id),
        [lowId],
        "a cap of one must take the same row every pass, or a worker starves " +
          "one subject and re-leases the other"
      )
    })

    it(label + ": a sentinel row is leased before a post-012 row (edge)", () => {
      // The sentinel row carries the HIGHER id. FIFO must still take it first,
      // because 1970 really is older than 2026 -- id is only the tiebreak.
      const legacy = () => row(highId, { subject_key: "days:2026-09-30" })
      const fresh = () =>
        row(lowId, {
          subject_key: "days:2026-10-01",
          created: REAL_EARLY,
          updated: REAL_EARLY,
        })

      for (const rows of [
        [legacy(), fresh()],
        [fresh(), legacy()],
      ]) {
        assert.deepEqual(
          pickRequested(rows, 2).map((r) => r.id),
          [highId, lowId],
          "created decides the queue; the id tiebreak must not reorder a " +
            "genuine difference"
        )
      }
    })

    it(label + ": two real timestamps are decided by created, not by id (edge)", () => {
      const earlier = () =>
        row(highId, {
          subject_key: "days:2026-09-30",
          created: REAL_EARLY,
          updated: REAL_EARLY,
        })
      const later = () =>
        row(lowId, {
          subject_key: "days:2026-10-01",
          created: REAL_LATE,
          updated: REAL_LATE,
        })

      for (const rows of [
        [earlier(), later()],
        [later(), earlier()],
      ]) {
        assert.deepEqual(
          pickRequested(rows, 2).map((r) => r.id),
          [highId, lowId],
          "created decides; the higher id here is the earlier row"
        )
      }
    })
  }
})
