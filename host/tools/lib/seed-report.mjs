/**
 * The seed run summary, built so a partial failure cannot go unnamed.
 *
 * The 2026-08-25 live run of host/tools/seed-escape-timeline.mjs printed
 * `ok: true` beside `note: "partial failure: re-run is safe"` - a
 * contradiction, because the note was an unconditional string pasted from the
 * file header and `ok` was a literal. This module owns the summary now:
 *
 * - `ok` is true only when zero records failed.
 * - Every failure names its collection, its natural key, and its reason.
 * - The counts must reconcile: created + updated + failed === total for each
 *   collection, or the builder THROWS. A record the seed lost track of makes
 *   the report refuse to exist rather than print beside it.
 * - The exit code follows `ok`, so a caller (host/tools/run-local.ps1, an
 *   operator's shell) sees the partial failure without parsing JSON.
 */

// K-12. `segments` joined the list when the Escape seed started writing the
// trip's sailing leg: 021 moves `trips.ship` onto the segments of a trip that
// HAS segments, and nothing under host/tools/ used to create one.
const COLLECTIONS = ["days", "occasions", "activities", "segments"]

/** A collection this run wrote nothing to. Not a skip: it still reconciles. */
const NONE = Object.freeze({ total: 0, created: 0, updated: 0 })

/**
 * @param {object} input
 * @param {string} input.trip
 * @param {string} input.scope
 * @param {{total:number,created:number,updated:number}} input.days
 * @param {{total:number,created:number,updated:number}} input.occasions
 * @param {{total:number,created:number,updated:number}} input.activities
 * @param {{total:number,created:number,updated:number}} [input.segments]
 * @param {{collection:string,key:string,reason:string}[]} input.failures
 * @returns {{report: object, exitCode: number}}
 */
export function buildSeedReport({ trip, scope, days, occasions, activities, segments, failures }) {
  if (!Array.isArray(failures)) {
    throw new Error("seed report: failures must be a list")
  }
  const failedBy = { days: 0, occasions: 0, activities: 0, segments: 0 }
  for (const f of failures) {
    if (!f || !f.collection || !f.key || !f.reason) {
      throw new Error(
        "seed report: a failure must name collection, key and reason: " + JSON.stringify(f)
      )
    }
    if (!(f.collection in failedBy)) {
      throw new Error("seed report: unknown collection '" + f.collection + "'")
    }
    failedBy[f.collection]++
  }

  const byName = { days, occasions, activities, segments: segments || NONE }
  const report = { ok: failures.length === 0, trip, scope }
  for (const name of COLLECTIONS) {
    const c = byName[name]
    const accounted = c.created + c.updated + failedBy[name]
    if (accounted !== c.total) {
      throw new Error(
        "seed report: " + name + ": " + Math.abs(c.total - accounted) +
          " record" + (Math.abs(c.total - accounted) === 1 ? "" : "s") +
          " unaccounted for (total " + c.total + ", created " + c.created +
          ", updated " + c.updated + ", failed " + failedBy[name] + ")"
      )
    }
    report[name] = { total: c.total, created: c.created, updated: c.updated }
    if (failedBy[name] > 0) report[name].failed = failedBy[name]
  }

  if (failures.length > 0) {
    report.failed = failures
    report.note =
      "partial failure: the records above did not land; re-run is safe (idempotent natural keys)"
  }
  return { report, exitCode: failures.length === 0 ? 0 : 1 }
}
