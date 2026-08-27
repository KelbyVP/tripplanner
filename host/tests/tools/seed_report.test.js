/**
 * The seed summary must account for every record it set out to write.
 *
 * The live 2026-08-25 run of host/tools/seed-escape-timeline.mjs printed
 * `ok: true` beside `note: "partial failure: ..."` - the note was an
 * unconditional string, named nothing, and `ok` said nothing about whether
 * anything failed. A summary that reports a failure without naming it is the
 * same defect class as a guard that reads as covered: it looks like an
 * answer and answers nothing.
 *
 * host/tools/lib/seed-report.mjs is the fix held in place: `ok` is true only when
 * zero records failed, every failure carries collection + key + reason, and
 * a summary whose counts do not reconcile (created + updated + failed !=
 * total) THROWS rather than printing - a record the seed lost track of can
 * not be papered over by the report that should have named it.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { buildSeedReport } from "../../tools/lib/seed-report.mjs"

const counts = (total, created, updated) => ({ total, created, updated })

function base(overrides) {
  return {
    trip: "t1",
    scope: "s1",
    days: counts(17, 0, 17),
    occasions: counts(75, 0, 75),
    activities: counts(5, 0, 5),
    failures: [],
    ...overrides,
  }
}

describe("buildSeedReport", () => {
  it("a clean run is ok, exit 0, and carries no failure note (expected)", () => {
    const { report, exitCode } = buildSeedReport(base())
    assert.equal(report.ok, true)
    assert.equal(exitCode, 0)
    assert.equal("note" in report, false, "a clean run must not gesture at failure")
    assert.equal("failed" in report, false)
    assert.equal(report.days.total, 17)
    assert.equal(report.activities.total, 5, "activities must report a total too")
    assert.equal(report.trip, "t1")
    assert.equal(report.scope, "s1")
  })

  it("a failed record turns ok false, exit 1, and is NAMED (expected)", () => {
    const failures = [
      {
        collection: "activities",
        key: "2026-10-03|excursion-ponta|Laurisilva walk",
        reason: "occasion row missing (template 2026-10-03|excursion-ponta was not upserted)",
      },
    ]
    const { report, exitCode } = buildSeedReport(
      base({ activities: counts(6, 0, 5), failures })
    )
    assert.equal(report.ok, false)
    assert.equal(exitCode, 1)
    assert.deepEqual(report.failed, failures)
    assert.match(report.note, /re-run is safe/)
    assert.equal(report.activities.failed, 1)
  })

  it("counts that do not reconcile throw instead of printing (error)", () => {
    // created + updated + failed(occasions) = 74, total = 75: one record the
    // seed lost track of. The report refuses to exist rather than cover it.
    assert.throws(
      () => buildSeedReport(base({ occasions: counts(75, 0, 74) })),
      /occasions: 1 record unaccounted for \(total 75, created 0, updated 74, failed 0\)/
    )
  })

  it("a failure missing its collection, key, or reason throws (error)", () => {
    for (const bad of [
      { key: "k", reason: "r" },
      { collection: "days", reason: "r" },
      { collection: "days", key: "k" },
      { collection: "walks", key: "k", reason: "r" },
    ]) {
      assert.throws(
        () => buildSeedReport(base({ failures: [bad] })),
        /failure must name collection, key and reason|unknown collection/
      )
    }
  })

  it("failures spread over collections reconcile per collection (edge)", () => {
    const failures = [
      { collection: "days", key: "2026-09-27", reason: "save failed: 400" },
      { collection: "occasions", key: "d1|transit|08:00", reason: "day row missing for 2026-09-27" },
      { collection: "occasions", key: "d2|meal|18:00", reason: "save failed: 400" },
    ]
    const { report, exitCode } = buildSeedReport(
      base({ days: counts(17, 0, 16), occasions: counts(75, 0, 73), failures })
    )
    assert.equal(exitCode, 1)
    assert.equal(report.ok, false)
    assert.equal(report.days.failed, 1)
    assert.equal(report.occasions.failed, 2)
    assert.equal(report.failed.length, 3)
  })
})
