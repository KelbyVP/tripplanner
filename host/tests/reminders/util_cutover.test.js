/**
 * Reminder util wrappers, cutover skips, and the deliver stamp catch.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

globalThis.__hooks = hooksDir

const util = require(join(hooksDir, "reminders_util.js"))
const rem = require(join(hooksDir, "reminders/reminders_lib.js"))
const cutover = require(join(hooksDir, "reminders/task_cutover_lib.js"))

describe("reminders_util wrappers", () => {
  it("forwards date helpers through loadLib (expected)", () => {
    assert.equal(util.addDays("2026-08-11", 1), "2026-08-12")
    const trip = { id: "trip1", start: "2026-09-26", end: "2026-10-12", scope_id: "s1" }
    assert.ok(Array.isArray(util.buildRelativeTripPrompts(trip)))
    assert.ok(
      Array.isArray(
        util.buildPassportTripPrompts(trip, [
          { id: "d1", kind: "passport", traveler_id: "t1", expires_on: "2027-08-11" },
        ])
      )
    )
    const fields = util.noticeToTaskFields({
      title: "x",
      module: "documents",
      source: "watch",
      concern_key: "watch:d1:30",
      fire_date: "2026-08-11",
      deadline: "2026-09-10",
    })
    assert.equal(fields.concern_key, "watch:d1:30")
    assert.equal(util.watchConcernKey("d1", 30), "watch:d1:30")
  })

  it("asIdList accepts a string, a record, and mixed lists (edge)", () => {
    assert.deepEqual(util.asIdList(null), [])
    assert.deepEqual(util.asIdList(""), [])
    assert.deepEqual(util.asIdList("u1"), ["u1"])
    assert.deepEqual(util.asIdList({ id: "u2" }), ["u2"])
    assert.deepEqual(util.asIdList({ name: "nope" }), [])
    assert.deepEqual(util.asIdList(["u1", { id: "u2" }, ""]), ["u1", "u2"])
  })

  it("asId returns empty for a non-id object (boundary)", () => {
    assert.equal(rem.asId(null), "")
    assert.equal(rem.asId({ name: "nope" }), "")
    assert.equal(rem.asId({ id: "u1" }), "u1")
  })

  it("shouldResend covers every engine state (expected)", () => {
    assert.equal(util.shouldResend({ state: "confirmed" }, "2026-08-11"), false)
    assert.equal(util.shouldResend({ state: "dismissed" }, "2026-08-11"), false)
    assert.equal(util.shouldResend({ state: "due" }, "2026-08-11"), true)
    assert.equal(util.shouldResend({ state: "open" }, "2026-08-11"), true)
    assert.equal(util.shouldResend({ state: "" }, "2026-08-11"), true)
    assert.equal(util.shouldResend({ state: "other" }, "2026-08-11"), true)
    assert.equal(util.shouldResend({ state: "sent" }, "2026-08-11"), true)
    assert.equal(
      util.shouldResend({ state: "sent", last_sent_at: "nope" }, "2026-08-11"),
      true
    )
    assert.equal(
      util.shouldResend({ state: "sent", last_sent_at: "2026-08-10" }, "2026-08-11", 3),
      false
    )
    assert.equal(
      util.shouldResend({ state: "sent", last_sent_at: "2026-08-01" }, "2026-08-11"),
      true
    )
    const rec = {
      get(name) {
        if (name === "state") return "sent"
        if (name === "last_sent_at") return "2026-08-01T00:00:00Z"
        return ""
      },
    }
    assert.equal(util.shouldResend(rec, "2026-08-11", 3), true)
    assert.equal(util.daysBetween("nope", "2026-08-11"), null)
    assert.ok(/^\d{4}-\d{2}-\d{2}$/.test(util.todayUTC()))
  })

  it("evaluate covers watches, trip prompts, and dedupe (expected)", () => {
    assert.equal(rem.addDays("nope", 1), null)
    assert.equal(rem.addDays("2026-08-11", "x"), null)
    assert.equal(rem.computeFireDate("2026-09-26", "x", "y"), "2026-09-26")
    const out = rem.evaluate({
      today: "2026-08-11",
      documents: [
        { id: "d0" },
        { id: "d1", expires_on: "not-a-date", kind: "passport" },
        {
          id: "d2",
          expires_on: "2026-09-10",
          watch_rule: [30, 30, -1, "x"],
          traveler_id: "t1",
          scope_id: "s1",
          last_confirmed_on: "2026-08-12",
        },
        {
          id: "d3",
          expires_on: "2027-08-11",
          kind: "mystery",
          traveler: { id: "t1" },
        },
      ],
      trips: [
        {
          id: "trip1",
          scope_id: "s1",
          prompts: [
            null,
            { deadline: "nope" },
            { deadline: "2026-12-01", title: "future" },
            {
              deadline: "2026-08-01",
              concern_key: "entry:trip1:x",
              traveler: "t1",
              document: "d2",
              authority: "check",
              pack_version: "2026.08.1",
              detail: "x",
            },
            {
              deadline: "2026-08-01",
              concern: "checkin",
              title: "Check in",
            },
            {
              deadline: "2026-07-01",
              concern_key: "entry:trip1:x",
              source: "entry",
            },
          ],
        },
        { id: "trip2", prompts: "nope" },
      ],
    })
    assert.ok(Array.isArray(out))
    const tied = rem.evaluate({
      today: "2026-08-11",
      trips: [
        {
          id: "trip1",
          prompts: [
            { deadline: "2026-08-01", concern_key: "trip:trip1:b", title: "B" },
            { deadline: "2026-08-01", concern_key: "trip:trip1:a", title: "A" },
          ],
        },
      ],
    })
    assert.equal(tied[0].concern_key < tied[1].concern_key, true)
    const fields = rem.noticeToTaskFields({
      title: "t",
      module: "documents",
      source: "watch",
      concern_key: "watch:d:1",
      fire_date: "2026-08-11",
      deadline: "2026-09-01",
    })
    assert.equal(fields.module, "documents")
    assert.deepEqual(rem.parseUTC(null), null)
    assert.ok(rem.formatUTC(new Date(Date.UTC(2026, 0, 2))).startsWith("2026-01-02"))
    assert.deepEqual(rem.watchOffsets(null), rem.DEFAULT_WATCH.other)
    assert.deepEqual(rem.watchOffsets({ kind: "visa" }), rem.DEFAULT_WATCH.visa)
    assert.deepEqual(rem.buildRelativeTripPrompts({}), [])
    assert.equal(rem.buildRelativeTripPrompts({ start: "2026-09-26" })[0].concern_key, "trip:t:checkin")
    assert.deepEqual(rem.buildPassportTripPrompts({ start: "nope" }, []), [])
    assert.deepEqual(rem.buildPassportTripPrompts({ start: "2026-09-26" }, null), [])
    const pass = rem.buildPassportTripPrompts(
      { start: "2026-09-26", end: "2026-10-12", scope: "s1" },
      [
        { kind: "visa", id: "v1" },
        { kind: "passport" },
        { kind: "passport", id: "p1", traveler_id: "t1" },
      ]
    )
    assert.ok(pass.some((p) => p.document_id === "p1"))
    const bare = rem.noticeToTaskFields({
      source: "watch",
      concern_key: "watch:x:1",
      fire_date: "2026-08-11",
      deadline: "2026-09-01",
    })
    assert.equal(bare.title, "A document needs attention")
    assert.equal(bare.authority, null)
  })
})

describe("task_cutover_lib", () => {
  it("sanitizes an amount-bearing cash_order on the trip primary (expected)", () => {
    const out = cutover.sanitizeCashOrderNotice(
      {
        concern_key: "trip:t1:cash_order",
        scope_id: "s1",
        trip_primary_scope_id: "s1",
        detail: "CAD 100 (Canada)",
      },
      "s1"
    )
    assert.equal(out.amount_bearing, false)
    assert.match(out.detail, /Open cash plans/)
  })

  it("infers amount_bearing from detail when the flag is omitted (edge)", () => {
    const out = cutover.sanitizeCashOrderNotice({
      concern_key: "trip:t1:cash_order",
      scope_id: "s2",
      trip_primary_scope_id: "s1",
      detail: "CAD 40 (Canada)",
    })
    assert.equal(out.amount_bearing, true)
  })

  it("skips a notice with no concern or no scope (error)", () => {
    assert.equal(cutover.planTaskUpsert(null, null).reason, "no_concern")
    assert.equal(cutover.planTaskUpsert(null, { concern_key: "" }).reason, "no_concern")
    assert.equal(
      cutover.planTaskUpsert(null, { concern_key: "watch:d1:30", scope_id: "" }).reason,
      "no_scope"
    )
  })
})
