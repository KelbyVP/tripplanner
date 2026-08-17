/**
 * Remaining reminder eval, util, cutover, and lib branches.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

globalThis.__hooks = hooksDir

const evalLib = require(join(hooksDir, "reminders_eval_lib.js"))
const wired = require(join(hooksDir, "reminders_eval.pb.js"))
const util = require(join(hooksDir, "reminders_util.js"))
const remLib = require(join(hooksDir, "reminders_lib.js"))
const cutover = require(join(hooksDir, "task_cutover_lib.js"))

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

function asIdUtil() {
  return {
    asId(x) {
      if (x == null) return ""
      if (typeof x === "string") return x
      if (x.id) return String(x.id)
      return String(x)
    },
    asIdList(xs) {
      const out = []
      for (const item of xs || []) {
        const id = this.asId(item)
        if (id) out.push(id)
      }
      return out
    },
  }
}

describe("reminders_lib asId", () => {
  it("returns empty for an object with no id (boundary)", () => {
    assert.equal(remLib.asId({}), "")
    assert.equal(remLib.asId(0), "")
  })
})

describe("task_cutover_lib", () => {
  it("skips a notice with no concern or no scope (error)", () => {
    assert.equal(cutover.planTaskUpsert(null, null).action, "skip")
    assert.equal(cutover.planTaskUpsert(null, {}).reason, "no_concern")
    assert.equal(
      cutover.planTaskUpsert(null, { concern_key: "watch:d:1", scope_id: "" }).reason,
      "no_scope"
    )
  })
})

describe("reminders_util", () => {
  it("todayUTC accepts a Date and rejects a bad value (expected, error)", () => {
    const day = util.todayUTC(new Date(Date.UTC(2026, 0, 2)))
    assert.equal(day, "2026-01-02")
    assert.equal(util.todayUTC("2026-01-02"), "2026-01-02")
    assert.throws(() => util.todayUTC("nope"), /YYYY-MM-DD/)
    assert.throws(() => util.todayUTC({}), /Date or YYYY-MM-DD/)
    const now = util.todayUTC()
    assert.match(now, /^\d{4}-\d{2}-\d{2}$/)
  })

  it("stampLastConfirmedOn, daysBetween, and shouldResend cover the edges (edge)", () => {
    const fields = {}
    const doc = rec("d1", fields)
    assert.equal(util.stampLastConfirmedOn(doc, "2026-01-02"), "2026-01-02")
    assert.equal(fields.last_confirmed_on, "2026-01-02")
    assert.equal(util.stampLastConfirmedOn(null, "2026-01-02"), "2026-01-02")
    assert.equal(util.daysBetween("nope", "2026-01-02"), null)
    assert.equal(util.daysBetween("2026-01-01", "2026-01-04"), 3)
    assert.equal(util.shouldResend({ state: "confirmed" }, "2026-01-02"), false)
    assert.equal(util.shouldResend({ state: "due" }, "2026-01-02"), true)
    assert.equal(util.shouldResend({ state: "other" }, "2026-01-02"), true)
    assert.equal(util.shouldResend({ state: "sent" }, "2026-01-02"), true)
    assert.equal(
      util.shouldResend({ state: "sent", last_sent_at: "nope" }, "2026-01-02"),
      true
    )
    assert.equal(
      util.shouldResend({ state: "sent", last_sent_at: "2026-01-01" }, "2026-01-02"),
      false
    )
    assert.equal(
      util.shouldResend({ state: "sent", last_sent_at: "2025-12-01" }, "2026-01-02"),
      true
    )
    const recLike = {
      get(name) {
        if (name === "state") return "sent"
        if (name === "last_sent_at") return "2026-01-01"
        return null
      },
    }
    assert.equal(util.shouldResend(recLike, "2026-01-05", 3), true)
    assert.equal(util.shouldStampDocumentOnConfirm("watch:d:30"), true)
    assert.equal(util.shouldStampDocumentOnConfirm("entry:x"), false)
    assert.equal(util.statusFromState("confirmed"), "done")
    assert.equal(util.statusFromState("dismissed"), "skipped")
    assert.equal(util.statusFromState("due"), "open")
  })

  it("asIdList accepts a string, a record, and a list (expected)", () => {
    assert.deepEqual(util.asIdList(null), [])
    assert.deepEqual(util.asIdList("u1"), ["u1"])
    assert.deepEqual(util.asIdList(""), [])
    assert.deepEqual(util.asIdList({ id: "u2" }), ["u2"])
    assert.deepEqual(util.asIdList({}), [])
    assert.deepEqual(util.asIdList(["u1", { id: "u2" }, ""]), ["u1", "u2"])
  })

  it("forwards the lib helpers (expected)", () => {
    assert.equal(util.parseUTC("2026-01-02").getUTCDate(), 2)
    assert.equal(util.addDays("2026-01-02", 1), remLib.addDays("2026-01-02", 1))
    const trip = { start: "2026-09-26", end: "2026-10-12", id: "t1" }
    assert.ok(Array.isArray(util.buildRelativeTripPrompts(trip)))
    assert.ok(Array.isArray(util.buildPassportTripPrompts(trip, [])))
    const fields = util.noticeToTaskFields({
      title: "t",
      module: "documents",
      source: "watch",
      concern_key: "watch:d:1",
      fire_date: "2026-01-01",
    })
    assert.equal(fields.concern_key, "watch:d:1")
    assert.equal(util.watchConcernKey("d1", 30), remLib.watchConcernKey("d1", 30))
  })
})

describe("eval_lib snapshot with trips, days, cash, and scopes", () => {
  const u = asIdUtil()

  it("projects a trip party, cash plan, and created_by fallbacks (expected)", () => {
    const snapshot = {
      documents: [
        rec("d1", {
          kind: "passport",
          expires_on: "2027-01-01",
          watch_rule: [30],
          traveler: "t1",
          scope: "s1",
          created_by: "user1",
          issued_on: "2020-01-01",
          issuing_country: "USA",
        }),
      ],
      travelers: [
        rec("t1", {
          user: "user1",
          scope: "s1",
          nationality: "USA",
        }),
      ],
      trips: [
        rec("trip1", {
          scope: "s1",
          start: "2026-09-26",
          end: "2026-10-12",
          reservation: "ESC",
        }),
      ],
      days: [
        rec("day1", {
          trip: "trip1",
          date: "2026-09-29",
          country: "Canada",
          kind: "port",
        }),
        rec("day-orphan", {
          trip: "",
          date: "2026-09-30",
          country: "Canada",
          kind: "port",
        }),
      ],
      scopes: [rec("s1", { members: ["user1"], trip: "trip1" })],
      cash_plans: [
        rec("cp1", {
          trip: "trip1",
          scope: "s1",
          country: "Canada",
          currency: "CAD",
          amount: 100,
          pack_version: "2026.08.1",
        }),
      ],
    }
    const out = evalLib.runEvaluation(snapshot, "2026-08-30")
    assert.ok(Array.isArray(out.notices))
    assert.equal(out.primaryByTrip.trip1, "s1")
    for (const n of out.notices) {
      if (n.trip_id === "trip1") {
        assert.equal(n.trip_primary_scope_id, "s1")
      }
    }

    const fields = {}
    evalLib.applyNoticeToRecord(rec("task", fields), {
      title: "",
      module: "",
      source: "watch",
      concern_key: "watch:d1:30",
      fire_date: "2026-08-30",
      deadline: "2027-01-01",
      traveler_id: "t1",
      document_id: "d1",
      trip_id: "trip1",
    })
    assert.equal(fields.authority, null)
    assert.equal(fields.traveler, "t1")

    assert.equal(
      evalLib.resolveCreatedBy(
        { created_by: "", traveler_id: "t1" },
        { traveler: rec("t1", { user: "", created_by: "ownerT" }) },
        u
      ),
      "ownerT"
    )
    assert.equal(
      evalLib.resolveCreatedBy(
        { created_by: "", scope_id: "s1" },
        { scope: rec("s1", { owners: ["own1"] }) },
        u
      ),
      "own1"
    )
    assert.equal(
      evalLib.resolveCreatedBy(
        { created_by: "", scope_id: "s1" },
        { scope: rec("s1", { owners: [] }) },
        u
      ),
      ""
    )
    const plain = evalLib.recordToPlainDoc(
      rec("d2", {
        kind: "other",
        expires_on: "",
        last_confirmed_on: "",
        watch_rule: [],
        traveler: "t1",
        scope: "s1",
      }),
      u
    )
    assert.equal(plain.expires_on, "")
  })
})

describe("wired eval paths", () => {
  it("skips a notice with no created_by and a notice with no scope (edge)", () => {
    const prev = globalThis.Record
    globalThis.Record = function Record() {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
      this.get = (k) => this._f[k]
    }
    const saved = []
    const app = {
      findAllRecords() {
        return []
      },
      findRecordsByFilter() {
        return []
      },
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save(r) {
        saved.push(r)
      },
    }
    try {
      const skipped = wired.upsertTask(
        app,
        {
          concern_key: "watch:x:1",
          scope_id: "s1",
          fire_date: "2026-01-01",
          source: "watch",
        },
        asIdUtil()
      )
      assert.equal(skipped, null)
      const noScope = wired.upsertTask(
        app,
        { concern_key: "watch:x:1", fire_date: "2026-01-01", source: "watch" },
        asIdUtil()
      )
      assert.equal(noScope, null)
      const out = wired.runEvaluation(app, "2026-01-01")
      assert.equal(out.notices, 0)
    } finally {
      if (prev === undefined) delete globalThis.Record
      else globalThis.Record = prev
    }
  })

  it("skips a terminal existing task (edge)", () => {
    const existing = rec("t1", { scope: "s1", state: "confirmed" })
    const app = {
      findRecordsByFilter() {
        return [existing]
      },
    }
    const out = wired.upsertTask(
      app,
      {
        concern_key: "watch:d:1",
        scope_id: "s1",
        fire_date: "2026-01-01",
        source: "watch",
        created_by: "u1",
      },
      asIdUtil()
    )
    assert.equal(out, existing)
  })

  it("raises when findAllRecords or findRecordsByFilter is missing (error)", () => {
    assert.throws(() => wired.runEvaluation({}, "2026-01-01"), /findAllRecords/)
    assert.throws(
      () =>
        wired.upsertTask(
          {},
          { concern_key: "watch:d:1", scope_id: "s1", created_by: "u1" },
          asIdUtil()
        ),
      /findRecordsByFilter/
    )
    assert.throws(
      () =>
        wired.resolveCreatedBy(
          {},
          { created_by: "", document_id: "d1" },
          asIdUtil()
        ),
      /findRecordsByFilter/
    )
  })

  it("deletes then creates when a cash_order scope mismatches (expected)", () => {
    const prev = globalThis.Record
    globalThis.Record = function Record() {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
      this.get = (k) => this._f[k]
    }
    const existing = rec("old", { scope: "old-scope", state: "due" })
    const deleted = []
    const saved = []
    const app = {
      findRecordsByFilter() {
        return [existing]
      },
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      delete(r) {
        deleted.push(r)
      },
      save(r) {
        saved.push(r)
        return r
      },
    }
    try {
      const out = wired.upsertTask(
        app,
        {
          concern_key: "trip:t1:cash_order",
          scope_id: "new-scope",
          created_by: "u1",
          fire_date: "2026-01-01",
          source: "cash",
          module: "cash",
        },
        asIdUtil()
      )
      assert.equal(deleted[0], existing)
      assert.ok(out)
      assert.equal(saved.length, 1)
    } finally {
      if (prev === undefined) delete globalThis.Record
      else globalThis.Record = prev
    }
  })

  it("returns a raced terminal task instead of overwriting it (edge)", () => {
    const prev = globalThis.Record
    globalThis.Record = function Record() {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
      this.get = (k) => this._f[k]
    }
    let filterCalls = 0
    const raced = rec("raced", { scope: "s1", state: "confirmed" })
    const app = {
      findRecordsByFilter() {
        filterCalls += 1
        if (filterCalls === 1) return []
        return [raced]
      },
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save() {
        throw new Error("UNIQUE constraint failed")
      },
    }
    try {
      const out = wired.upsertTask(
        app,
        {
          concern_key: "watch:d:1",
          scope_id: "s1",
          created_by: "u1",
          fire_date: "2026-01-01",
          source: "watch",
        },
        asIdUtil()
      )
      assert.equal(out, raced)
    } finally {
      if (prev === undefined) delete globalThis.Record
      else globalThis.Record = prev
    }
  })
})
