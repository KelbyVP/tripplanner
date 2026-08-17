/**
 * Phase 0 step 0.10 / S16 / C32.
 *
 * The pure half of reminders_eval_lib.js takes a snapshot and today.
 * It has no app handle, no clock, and no console. A failed record load
 * must raise. It must not create a duplicate task.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")
const evalLib = require(join(hooksDir, "reminders_eval_lib.js"))
const wired = require(join(hooksDir, "reminders_eval.pb.js"))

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
      const list = xs || []
      for (let i = 0; i < list.length; i++) {
        const id = this.asId(list[i])
        if (id) out.push(id)
      }
      return out
    },
  }
}

function watchSnapshot() {
  return {
    documents: [
      rec("d1", {
        kind: "other",
        expires_on: EXPIRES,
        watch_rule: [30],
        traveler: "t1",
        scope: "s1",
        created_by: "user1",
      }),
    ],
    travelers: [
      rec("t1", {
        user: "user1",
        scope: "s1",
      }),
    ],
    trips: [],
    days: [],
    scopes: [],
    cash_plans: [],
  }
}

function noticeBag(over) {
  return Object.assign(
    {
      title: "plain",
      module: "documents",
      source: "watch",
      concern_key: "watch:d1:30",
      fire_date: FIXED_TODAY,
      deadline: EXPIRES,
      remediation_days: 1,
      buffer_days: 0,
      offset_days: 30,
      scope_id: "s1",
      created_by: "user1",
    },
    over || {}
  )
}

describe("reminders_eval_lib is a pure half (S16)", () => {
  it("evaluates a snapshot with no app handle, no clock, and no console (expected)", () => {
    const clock = Date
    const out = evalLib.runEvaluation(watchSnapshot(), FIXED_TODAY)
    assert.equal(Date, clock, "the test must not patch the clock")
    assert.ok(Array.isArray(out.notices), "pure runEvaluation returns the notice list")
    assert.ok(out.notices.length >= 1, "fixed today must fire the 30-day watch")
    assert.equal(out.notices[0].concern_key, "watch:d1:30")
  })

  it("emits no notice the day before the fire date (edge)", () => {
    const out = evalLib.runEvaluation(watchSnapshot(), BEFORE_FIRE)
    assert.equal(out.notices.length, 0)
  })

  it("rejects a missing snapshot or a missing today (error)", () => {
    assert.throws(() => evalLib.runEvaluation(null, FIXED_TODAY), /snapshot/)
    assert.throws(() => evalLib.runEvaluation(watchSnapshot()), /today/)
    assert.throws(() => evalLib.runEvaluation(watchSnapshot(), "nope"), /today/)
  })

  it("the lib source has no app I/O, no console, and no clock (expected)", () => {
    const src = readFileSync(join(hooksDir, "reminders_eval_lib.js"), "utf8")
    assert.doesNotMatch(src, /\bfindAllRecords\b/)
    assert.doesNotMatch(src, /\bfindRecordById\b/)
    assert.doesNotMatch(src, /\bfindFirstRecordByFilter\b/)
    assert.doesNotMatch(src, /\bfindRecordsByFilter\b/)
    assert.doesNotMatch(src, /\bfindCollectionByNameOrId\b/)
    assert.doesNotMatch(src, /\bapp\.save\b/)
    assert.doesNotMatch(src, /\bapp\.delete\b/)
    assert.doesNotMatch(src, /\bconsole\./)
    assert.doesNotMatch(src, /\bnew Date\b/)
    assert.doesNotMatch(src, /\btodayUTC\b/)
  })
})

describe("resolveCreatedBy reads lookups, not app (S16)", () => {
  const u = asIdUtil()

  it("prefers notice.created_by (expected)", () => {
    const id = evalLib.resolveCreatedBy(
      noticeBag({ created_by: "owner1", document_id: "d1" }),
      { document: rec("d1", { created_by: "other" }) },
      u
    )
    assert.equal(id, "owner1")
  })

  it("falls through a missing document lookup to the traveler (edge)", () => {
    const id = evalLib.resolveCreatedBy(
      noticeBag({
        created_by: "",
        document_id: "d-missing",
        traveler_id: "t1",
      }),
      { traveler: rec("t1", { user: "user1" }) },
      u
    )
    assert.equal(id, "user1")
  })

  it("returns empty when every lookup is absent (error)", () => {
    const id = evalLib.resolveCreatedBy(
      noticeBag({ created_by: "", document_id: "d1", traveler_id: "t1", scope_id: "s1" }),
      {},
      u
    )
    assert.equal(id, "")
  })
})

describe("applyNoticeToRecord stays on the pure half (S16)", () => {
  it("writes the notice fields onto a plain record (expected)", () => {
    const fields = {}
    evalLib.applyNoticeToRecord(rec("task1", fields), noticeBag({ authority: "check" }))
    assert.equal(fields.concern_key, "watch:d1:30")
    assert.equal(fields.authority, "check")
    assert.equal(fields.state, "due")
  })
})

describe("wired evaluation fails closed on load (C32)", () => {
  it("raises when the existing-task load fails rather than creating a duplicate (error)", () => {
    const saved = []
    const app = {
      findRecordsByFilter() {
        throw new Error("db down")
      },
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save(rec) {
        saved.push(rec)
        return rec
      },
      delete() {},
    }
    assert.throws(
      () => wired.upsertTask(app, noticeBag({ concern_key: "watch:load-fail:30" }), asIdUtil()),
      /db down/
    )
    assert.equal(saved.length, 0, "a failed load must not create a task")
  })

  it("raises when a collection load fails rather than evaluating an empty set (error)", () => {
    const saved = []
    const app = {
      findAllRecords(name) {
        if (name === "documents") throw new Error("documents load failed")
        return []
      },
      findRecordsByFilter() {
        return []
      },
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save(rec) {
        saved.push(rec)
        return rec
      },
    }
    assert.throws(() => wired.runEvaluation(app, FIXED_TODAY), /documents load failed/)
    assert.equal(saved.length, 0)
  })

  it("treats an empty findRecordsByFilter list as a miss, not a failure (edge)", () => {
    const prevRecord = globalThis.Record
    globalThis.Record = function Record() {
      this._fields = {}
      this.set = function (k, v) {
        this._fields[k] = v
      }
      this.get = function (k) {
        return this._fields[k]
      }
    }
    const saved = []
    const app = {
      findRecordsByFilter() {
        return []
      },
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save(rec) {
        saved.push(rec)
        return rec
      },
      delete() {},
    }
    try {
      const out = wired.upsertTask(app, noticeBag(), asIdUtil())
      assert.ok(out)
      assert.equal(saved.length, 1)
    } finally {
      if (prevRecord === undefined) delete globalThis.Record
      else globalThis.Record = prevRecord
    }
  })

  it("raises when a created_by lookup fails rather than swallowing (error)", () => {
    const app = {
      findRecordsByFilter(col) {
        if (col === "tasks") return []
        throw new Error("documents lookup failed")
      },
    }
    assert.throws(
      () =>
        wired.resolveCreatedBy(
          app,
          noticeBag({ created_by: "", document_id: "d1" }),
          asIdUtil()
        ),
      /documents lookup failed/
    )
  })

  it("raises when a race delete fails rather than swallowing (error)", () => {
    const prevRecord = globalThis.Record
    globalThis.Record = function Record() {
      this._fields = {}
      this.set = function (k, v) {
        this._fields[k] = v
      }
      this.get = function (k) {
        return this._fields[k]
      }
    }
    let filterCalls = 0
    const raced = rec("raced", {
      scope: "other-scope",
      state: "due",
    })
    const app = {
      findRecordsByFilter() {
        filterCalls++
        if (filterCalls === 1) return []
        return [raced]
      },
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save() {
        throw new Error("UNIQUE constraint failed: tasks.concern_key")
      },
      delete() {
        throw new Error("delete failed")
      },
    }
    try {
      assert.throws(
        () =>
          wired.upsertTask(
            app,
            noticeBag({
              concern_key: "trip:t1:cash_order",
              module: "cash",
              source: "cash",
              scope_id: "s1",
              trip_primary_scope_id: "s1",
            }),
            asIdUtil()
          ),
        /delete failed/
      )
    } finally {
      if (prevRecord === undefined) delete globalThis.Record
      else globalThis.Record = prevRecord
    }
  })
})
