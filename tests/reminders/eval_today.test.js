/**
 * Gap C34: drive runEvaluation against a fixed date with no module patching.
 *
 * reminders_lib.evaluate already takes today. The production callers must
 * pass that date through. A test that replaces todayUTC is the defect.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")
const wired = require(join(hooksDir, "reminders_eval.pb.js"))
const util = require(join(hooksDir, "reminders_util.js"))

/** Far-future fire day so the wall clock cannot emit this notice. */
const FIXED_TODAY = "2099-01-01"
const BEFORE_FIRE = "2098-12-31"
const EXPIRES = "2099-01-31"

function rec(id, fields) {
  return {
    id,
    get(name) {
      return fields[name]
    },
    set(name, value) {
      fields[name] = value
    },
  }
}

function fakeApp() {
  const docs = [
    rec("d1", {
      kind: "other",
      expires_on: EXPIRES,
      watch_rule: [30],
      traveler: "t1",
      scope: "s1",
      created_by: "user1",
    }),
  ]
  return {
    findAllRecords(name) {
      if (name === "documents") return docs
      return []
    },
    findRecordsByFilter(col, _filter) {
      if (col === "documents") return docs
      return []
    },
    findRecordById(col, id) {
      if (col === "documents" && id === "d1") return docs[0]
      throw new Error("missing " + col + " " + id)
    },
    findCollectionByNameOrId() {
      return { name: "tasks" }
    },
    save() {},
    delete() {},
  }
}

describe("runEvaluation threads today (gap C34)", () => {
  it("emits a notice when the injected today reaches the fire date (expected)", () => {
    const clock = util.todayUTC
    const out = wired.runEvaluation(fakeApp(), FIXED_TODAY)
    assert.equal(util.todayUTC, clock, "the test must not patch todayUTC")
    assert.ok(out.notices >= 1, "fixed today must fire the 30-day watch")
  })

  it("emits no notice the day before the fire date (edge)", () => {
    const out = wired.runEvaluation(fakeApp(), BEFORE_FIRE)
    assert.equal(out.notices, 0)
  })

  it("rejects an unparsable today (error)", () => {
    assert.throws(() => wired.runEvaluation(fakeApp(), "nope"), /today/)
  })
})

describe("todayUTC accepts an injected date (gap C34)", () => {
  it("returns a YYYY-MM-DD string unchanged (expected)", () => {
    assert.equal(util.todayUTC(FIXED_TODAY), FIXED_TODAY)
  })

  it("formats a UTC Date the same way (edge)", () => {
    assert.equal(util.todayUTC(new Date(Date.UTC(2099, 0, 1))), FIXED_TODAY)
  })

  it("rejects an unparsable string (error)", () => {
    assert.throws(() => util.todayUTC("nope"), /today/)
  })

  it("rejects a value that is not a Date or a string (error)", () => {
    assert.throws(() => util.todayUTC(123), /today/)
  })
})

describe("confirm stamp threads today (gap C34)", () => {
  it("stamps last_confirmed_on with the injected today (expected)", () => {
    const fields = {}
    const doc = rec("d1", fields)
    util.stampLastConfirmedOn(doc, FIXED_TODAY)
    assert.equal(fields.last_confirmed_on, FIXED_TODAY)
  })

  it("rejects an unparsable today (error)", () => {
    const doc = rec("d1", {})
    assert.throws(() => util.stampLastConfirmedOn(doc, "nope"), /today/)
  })

  it("returns the day when the document is missing (edge)", () => {
    assert.equal(util.stampLastConfirmedOn(null, FIXED_TODAY), FIXED_TODAY)
  })
})

