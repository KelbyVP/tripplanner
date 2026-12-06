/**
 * Day spans have one home.
 *
 * WHY THIS EXISTS
 * ---------------
 * reminders_util.js and deliver_plan.js each owned a daysBetween that rounded
 * a UTC midnight difference by 86400000. date_lib.js already owned parseUTC
 * and addDays. The resend backoff and the reminder clock were two copies of
 * the same arithmetic, so a fix to one left the other.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const dates = require(join(root, "host/pb_hooks/shared/date_lib.js"))
const util = require(join(root, "host/pb_hooks/reminders_util.js"))

function src(rel) {
  return readFileSync(join(root, rel), "utf8")
}

describe("day spans live in date_lib", () => {
  it("counts whole UTC days and rejects a bad date (expected)", () => {
    assert.equal(dates.daysBetween("2026-08-08", "2026-08-11"), 3)
    assert.equal(dates.daysBetween("2026-08-11", "2026-08-11"), 0)
    assert.equal(dates.daysBetween("nope", "2026-08-11"), null)
    assert.equal(dates.daysBetween("2026-08-11", "nope"), null)
    assert.equal(util.daysBetween("2026-08-08", "2026-08-11"), 3)
  })

  it("the resend plan and the reminder clock do not keep a second copy (error)", () => {
    const formula = "86400000"
    assert.equal(src("host/pb_hooks/shared/date_lib.js").includes(formula), true)
    for (const rel of ["host/pb_hooks/deliver_plan.js", "host/pb_hooks/reminders_util.js"]) {
      assert.equal(src(rel).includes(formula), false, rel + " still owns the day-span formula")
    }
  })
})
