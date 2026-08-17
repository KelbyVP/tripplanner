/**
 * Phase 0 step 0.12 / C33: evaluation cron must rethrow, write a last-run
 * record, and deliver-notices must refuse a missing, failed, or stale record.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { run } from "../../tools/deliver-notices.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")
const lastRun = require(join(hooksDir, "reminders_last_run_lib.js"))
const evalLib = require(join(hooksDir, "reminders_eval.pb.js"))

const TODAY = "2026-08-17"

function fakePb(opts) {
  const notices = []
  const lastRunNotices = opts.lastRunNotices || []
  const pb = {
    notices,
    collection(name) {
      if (name === "tasks") {
        return {
          getFullList: async () => opts.tasks || [],
          update: async () => {},
        }
      }
      if (name === "notice_log") {
        return {
          getFullList: async () => lastRunNotices.concat(notices),
          create: async (row) => {
            notices.push(row)
            return { id: "n" + notices.length, ...row }
          },
        }
      }
      throw new Error("unexpected collection " + name)
    },
  }
  return pb
}

describe("eval last-run judge (C33)", () => {
  it("accepts a fresh ok record (expected)", () => {
    const rec = lastRun.buildLastRunRecord({
      outcome: "ok",
      attempted_on: TODAY,
    })
    const verdict = lastRun.judgeLastRun(rec, TODAY)
    assert.equal(verdict.ok, true)
  })

  it("accepts yesterday as not yet older than one day (edge)", () => {
    const rec = lastRun.buildLastRunRecord({
      outcome: "ok",
      attempted_on: "2026-08-16",
    })
    const verdict = lastRun.judgeLastRun(rec, TODAY)
    assert.equal(verdict.ok, true)
  })

  it("rejects a missing record (error)", () => {
    const verdict = lastRun.judgeLastRun(null, TODAY)
    assert.equal(verdict.ok, false)
    assert.match(verdict.reason, /missing/)
  })

  it("rejects a failed record (error)", () => {
    const rec = lastRun.buildLastRunRecord({
      outcome: "failed",
      attempted_on: TODAY,
      detail: "eval exploded",
    })
    const verdict = lastRun.judgeLastRun(rec, TODAY)
    assert.equal(verdict.ok, false)
    assert.match(verdict.reason, /failed/)
  })

  it("rejects a record older than one day (error)", () => {
    const rec = lastRun.buildLastRunRecord({
      outcome: "ok",
      attempted_on: "2026-08-15",
    })
    const verdict = lastRun.judgeLastRun(rec, TODAY)
    assert.equal(verdict.ok, false)
    assert.match(verdict.reason, /stale/)
  })

  it("round-trips through a notice_log row", () => {
    const rec = lastRun.buildLastRunRecord({
      outcome: "failed",
      attempted_on: TODAY,
      detail: "boom",
    })
    const notice = lastRun.noticeLogFields(rec)
    assert.equal(notice.outcome, "failed")
    assert.match(notice.detail, /eval_last_run/)
    const parsed = lastRun.lastRunFromNotice(notice)
    assert.equal(parsed.outcome, "failed")
    assert.equal(parsed.attempted_on, TODAY)
    assert.match(parsed.detail, /boom/)
  })

  it("rejects a record with an unparsable attempted_on (error)", () => {
    const verdict = lastRun.judgeLastRun(
      { outcome: "ok", attempted_on: "nope" },
      TODAY
    )
    assert.equal(verdict.ok, false)
    assert.match(verdict.reason, /missing/)
  })

  it("treats an unparsable today as stale (edge)", () => {
    const rec = lastRun.buildLastRunRecord({
      outcome: "ok",
      attempted_on: TODAY,
    })
    const verdict = lastRun.judgeLastRun(rec, "nope")
    assert.equal(verdict.ok, false)
    assert.match(verdict.reason, /stale/)
  })

  it("builds a failed record when input is missing (edge)", () => {
    const rec = lastRun.buildLastRunRecord()
    assert.equal(rec.outcome, "failed")
    assert.equal(rec.attempted_on, "")
    assert.equal(rec.detail, "")
  })

  it("parses notice rows that omit the prefix or the attempted day (error)", () => {
    assert.equal(lastRun.lastRunFromNotice(null), null)
    assert.equal(lastRun.lastRunFromNotice({ detail: "other" }), null)
    const ok = lastRun.lastRunFromNotice({
      outcome: "sent",
      detail: "eval_last_run:ok",
      attempted_on: TODAY,
    })
    assert.equal(ok.outcome, "ok")
    assert.equal(ok.detail, "")
    const okMsg = lastRun.lastRunFromNotice({
      outcome: "sent",
      detail: "eval_last_run:ok:note",
    })
    assert.equal(okMsg.outcome, "ok")
    assert.equal(okMsg.detail, "note")
    const failedBare = lastRun.lastRunFromNotice({
      outcome: "failed",
      detail: "eval_last_run:failed",
    })
    assert.equal(failedBare.outcome, "failed")
    assert.equal(failedBare.detail, "")
    const forced = lastRun.lastRunFromNotice({
      outcome: "failed",
      detail: "eval_last_run:ok",
    })
    assert.equal(forced.outcome, "failed")
    const fields = lastRun.noticeLogFields({
      outcome: "ok",
      attempted_on: TODAY,
    })
    assert.equal(fields.outcome, "sent")
    assert.equal(fields.detail, "eval_last_run:ok")
    const failedNoDetail = lastRun.noticeLogFields({
      outcome: "failed",
      attempted_on: TODAY,
    })
    assert.equal(failedNoDetail.detail, "eval_last_run:failed")
    const unknown = lastRun.lastRunFromNotice({
      detail: "eval_last_run:weird",
    })
    assert.equal(unknown.outcome, "failed")
    assert.equal(unknown.detail, "weird")
    assert.equal(unknown.attempted_on, "")
    const noDetail = lastRun.lastRunFromNotice({})
    assert.equal(noDetail, null)
    const noDay = lastRun.judgeLastRun({ outcome: "ok" }, TODAY)
    assert.equal(noDay.ok, false)
    assert.match(noDay.reason, /missing/)
  })
})

describe("evaluation cron rethrow (C33)", () => {
  it("rethrows when evaluation raises and writes a failed last-run first", () => {
    const writes = []
    assert.throws(
      () =>
        evalLib.runDailyEvaluation(
          {},
          {
            today: TODAY,
            evaluate() {
              throw new Error("eval exploded")
            },
            writeLastRun(_app, rec) {
              writes.push(rec)
            },
          }
        ),
      /eval exploded/
    )
    assert.equal(writes.length, 1)
    assert.equal(writes[0].outcome, "failed")
    assert.match(String(writes[0].detail), /eval exploded/)
    assert.equal(writes[0].attempted_on, TODAY)
  })

  it("writes an ok last-run after a successful evaluation (expected)", () => {
    const writes = []
    const out = evalLib.runDailyEvaluation(
      {},
      {
        today: TODAY,
        evaluate() {
          return { notices: 0, written: 0 }
        },
        writeLastRun(_app, rec) {
          writes.push(rec)
        },
      }
    )
    assert.equal(out.written, 0)
    assert.equal(writes.length, 1)
    assert.equal(writes[0].outcome, "ok")
    assert.equal(writes[0].attempted_on, TODAY)
  })

  it("still rethrows when the failed last-run write itself raises (edge)", () => {
    assert.throws(
      () =>
        evalLib.runDailyEvaluation(
          {},
          {
            today: TODAY,
            evaluate() {
              throw new Error("eval exploded")
            },
            writeLastRun() {
              throw new Error("notice_log down")
            },
          }
        ),
      /eval exploded/
    )
  })

  it("cron hook no longer swallows a failed evaluation", () => {
    const src = readFileSync(join(hooksDir, "reminders.pb.js"), "utf8")
    assert.match(src, /runDailyEvaluation/)
    assert.doesNotMatch(src, /cron failed/)
  })
})

describe("deliver-notices last-run observer (C33)", () => {
  it("runs when the last-run record is fresh and ok (expected)", async () => {
    const rec = lastRun.buildLastRunRecord({
      outcome: "ok",
      attempted_on: TODAY,
    })
    const pb = fakePb({ lastRunNotices: [lastRun.noticeLogFields(rec)] })
    const summary = await run({ pb, today: TODAY })
    assert.equal(summary.tasks, 0)
    assert.equal(summary.failed, 0)
  })

  it("rejects when the last-run record is missing (error)", async () => {
    const pb = fakePb({ lastRunNotices: [] })
    await assert.rejects(() => run({ pb, today: TODAY }), /missing/)
  })

  it("rejects when the last-run record is failed (error)", async () => {
    const rec = lastRun.buildLastRunRecord({
      outcome: "failed",
      attempted_on: TODAY,
      detail: "eval exploded",
    })
    const pb = fakePb({ lastRunNotices: [lastRun.noticeLogFields(rec)] })
    await assert.rejects(() => run({ pb, today: TODAY }), /failed/)
  })

  it("rejects when the last-run record is older than one day (error)", async () => {
    const rec = lastRun.buildLastRunRecord({
      outcome: "ok",
      attempted_on: "2026-08-15",
    })
    const pb = fakePb({ lastRunNotices: [lastRun.noticeLogFields(rec)] })
    await assert.rejects(() => run({ pb, today: TODAY }), /stale/)
  })
})

function FakeRecord(col) {
  this.collection = col
  this.id = ""
  this._fields = {}
}
FakeRecord.prototype.set = function (name, value) {
  this._fields[name] = value
}
FakeRecord.prototype.get = function (name) {
  return this._fields[name]
}

function jsvmApp(seedTasks) {
  const saved = []
  const tasks = seedTasks ? seedTasks.slice() : []
  const notices = []
  const app = {
    saved,
    tasks,
    notices,
    findFirstRecordByFilter(name, _filter, params) {
      if (name === "tasks" && params && params.k) {
        for (let i = 0; i < tasks.length; i++) {
          if (tasks[i].get("concern_key") === params.k) return tasks[i]
        }
      }
      throw new Error("not found")
    },
    findAllRecords(name) {
      if (name === "scopes") return [{ id: "scope1" }]
      if (name === "users") return [{ id: "user1" }]
      return []
    },
    findCollectionByNameOrId(name) {
      return { name: name }
    },
    save(rec) {
      if (!rec.id) rec.id = "id" + (saved.length + 1)
      saved.push(rec)
      const colName = rec.collection && rec.collection.name
      if (colName === "tasks" && tasks.indexOf(rec) < 0) tasks.push(rec)
      if (colName === "notice_log" && notices.indexOf(rec) < 0) notices.push(rec)
    },
  }
  return app
}

function withRecord(fn) {
  const prev = globalThis.Record
  globalThis.Record = FakeRecord
  try {
    return fn()
  } finally {
    if (prev === undefined) delete globalThis.Record
    else globalThis.Record = prev
  }
}

function plainTask(rec) {
  return {
    id: rec.id,
    state: rec.get("state"),
    concern_key: rec.get("concern_key"),
    scope: rec.get("scope"),
    created_by: rec.get("created_by"),
    title: rec.get("title"),
    fire_date: rec.get("fire_date") || "",
    last_sent_at: rec.get("last_sent_at") || "",
  }
}

function deliverPb(opts) {
  const calls = { scopes: 0, tokens: 0 }
  const notices = []
  const lastRunNotices = opts.lastRunNotices || []
  const fcm = []
  const pb = {
    calls,
    notices,
    fcm,
    collection(name) {
      if (name === "tasks") {
        return { getFullList: async () => opts.tasks || [], update: async () => {} }
      }
      if (name === "notice_log") {
        return {
          getFullList: async () => lastRunNotices.concat(notices),
          create: async (row) => {
            notices.push(row)
            return { id: "n" + notices.length, ...row }
          },
        }
      }
      if (name === "scopes") {
        return {
          getOne: async (id) => {
            calls.scopes += 1
            return { id, members: ["user1"] }
          },
        }
      }
      if (name === "push_tokens") {
        return {
          getFullList: async () => {
            calls.tokens += 1
            return opts.tokens || [
              { id: "tok1", user: "user1", token: "dev1", enabled: true },
            ]
          },
        }
      }
      throw new Error("unexpected collection " + name)
    },
  }
  return pb
}

describe("JSVM last-run writer (C33 review)", () => {
  it("writes a confirmed sentinel and a notice_log row that names it", () => {
    const app = jsvmApp()
    withRecord(() => {
      evalLib.writeEvalLastRun(
        app,
        lastRun.buildLastRunRecord({ outcome: "ok", attempted_on: TODAY })
      )
    })
    assert.equal(app.tasks.length, 1)
    assert.equal(app.tasks[0].get("concern_key"), "system:eval:last_run")
    assert.equal(app.tasks[0].get("state"), "confirmed")
    assert.equal(app.notices.length, 1)
    assert.equal(app.notices[0].get("task"), app.tasks[0].id)
    assert.equal(app.notices[0].get("scope"), "scope1")
    assert.equal(app.notices[0].get("created_by"), "user1")
    assert.match(String(app.notices[0].get("detail")), /eval_last_run/)
  })

  it("repairs a leftover sent sentinel so it is not due or sent", () => {
    const leftover = new FakeRecord({ name: "tasks" })
    leftover.id = "old1"
    leftover.set("concern_key", "system:eval:last_run")
    leftover.set("state", "sent")
    leftover.set("scope", "scope1")
    leftover.set("created_by", "user1")
    leftover.set("title", "Evaluation last run")
    const app = jsvmApp([leftover])
    withRecord(() => {
      evalLib.writeEvalLastRun(
        app,
        lastRun.buildLastRunRecord({ outcome: "ok", attempted_on: TODAY })
      )
    })
    assert.equal(leftover.get("state"), "confirmed")
  })

  it("does not take an app.collection shortcut that omits task", () => {
    const app = jsvmApp()
    let collectionCalled = false
    app.collection = function () {
      collectionCalled = true
      throw new Error("SDK shortcut")
    }
    withRecord(() => {
      evalLib.writeEvalLastRun(
        app,
        lastRun.buildLastRunRecord({ outcome: "ok", attempted_on: TODAY })
      )
    })
    assert.equal(collectionCalled, false)
    assert.ok(app.notices[0].get("task"))
  })

  it("deliver-notices sends no FCM for the written sentinel (expected)", async () => {
    const app = jsvmApp()
    withRecord(() => {
      evalLib.writeEvalLastRun(
        app,
        lastRun.buildLastRunRecord({ outcome: "ok", attempted_on: TODAY })
      )
    })
    const sent = []
    const pb = deliverPb({
      lastRunNotices: [
        {
          outcome: app.notices[0].get("outcome"),
          detail: app.notices[0].get("detail"),
          attempted_on: app.notices[0].get("attempted_on"),
        },
      ],
      tasks: [
        plainTask(app.tasks[0]),
        {
          id: "due1",
          state: "due",
          scope: "scope1",
          created_by: "user1",
          fire_date: "2026-08-01",
          concern_key: "watch:d1:365",
        },
      ],
    })
    const summary = await run({
      pb,
      today: TODAY,
      sendFcm: async (req) => {
        sent.push(req)
        return { outcome: "sent" }
      },
    })
    assert.equal(sent.length, 1)
    assert.equal(summary.sent, 1)
    assert.equal(
      pb.notices.filter((n) => n.task === app.tasks[0].id).length,
      0
    )
  })

  it("skips a sent sentinel even if it sits in the due||sent list (error)", async () => {
    const sent = []
    const pb = deliverPb({
      lastRunNotices: [lastRun.noticeLogFields({
        outcome: "ok",
        attempted_on: TODAY,
      })],
      tasks: [
        {
          id: "sentinel",
          state: "sent",
          concern_key: "system:eval:last_run",
          scope: "scope1",
          created_by: "user1",
          title: "Evaluation last run",
          fire_date: "",
          last_sent_at: "",
        },
      ],
    })
    const summary = await run({
      pb,
      today: TODAY,
      sendFcm: async (req) => {
        sent.push(req)
        return { outcome: "sent" }
      },
    })
    assert.equal(sent.length, 0)
    assert.equal(summary.sent, 0)
    assert.ok(summary.skipped >= 1)
  })

  it("raises when no scope exists to record the last run (error)", () => {
    const app = jsvmApp()
    app.findAllRecords = (name) => (name === "users" ? [{ id: "user1" }] : [])
    withRecord(() => {
      assert.throws(
        () =>
          evalLib.writeEvalLastRun(
            app,
            lastRun.buildLastRunRecord({ outcome: "ok", attempted_on: TODAY })
          ),
        /no scope or user/
      )
    })
  })

  it("raises when no user exists to record the last run (edge)", () => {
    const app = jsvmApp()
    app.findAllRecords = (name) => (name === "scopes" ? [{ id: "scope1" }] : [])
    withRecord(() => {
      assert.throws(
        () =>
          evalLib.writeEvalLastRun(
            app,
            lastRun.buildLastRunRecord({ outcome: "ok", attempted_on: TODAY })
          ),
        /no scope or user/
      )
    })
  })

  it("raises when Record is missing while creating the last-run task (error)", () => {
    const app = jsvmApp()
    assert.throws(
      () =>
        evalLib.writeEvalLastRun(
          app,
          lastRun.buildLastRunRecord({ outcome: "ok", attempted_on: TODAY })
        ),
      /Record constructor unavailable/
    )
  })

  it("raises when Record is missing while writing the last-run notice (error)", () => {
    const leftover = new FakeRecord({ name: "tasks" })
    leftover.id = "old1"
    leftover.set("concern_key", "system:eval:last_run")
    leftover.set("state", "confirmed")
    leftover.set("scope", "scope1")
    leftover.set("created_by", "user1")
    leftover.set("title", "Evaluation last run")
    const app = jsvmApp([leftover])
    assert.throws(
      () =>
        evalLib.writeEvalLastRun(
          app,
          lastRun.buildLastRunRecord({ outcome: "ok", attempted_on: TODAY })
        ),
      /Record constructor unavailable/
    )
  })

  it("reuses a confirmed last-run task (expected)", () => {
    const leftover = new FakeRecord({ name: "tasks" })
    leftover.id = "old1"
    leftover.set("concern_key", "system:eval:last_run")
    leftover.set("state", "confirmed")
    leftover.set("scope", "scope1")
    leftover.set("created_by", "user1")
    leftover.set("title", "Evaluation last run")
    const app = jsvmApp([leftover])
    withRecord(() => {
      evalLib.writeEvalLastRun(
        app,
        lastRun.buildLastRunRecord({ outcome: "ok", attempted_on: TODAY })
      )
    })
    assert.equal(app.tasks.length, 1)
    assert.equal(app.tasks[0].id, "old1")
    assert.equal(app.notices.length, 1)
  })

  it("writes last-run through runDailyEvaluation defaults (expected)", () => {
    const app = jsvmApp()
    app.findAllRecords = (name) => {
      if (name === "scopes") return [{ id: "scope1", get() { return "" } }]
      if (name === "users") return [{ id: "user1", get() { return "" } }]
      return []
    }
    withRecord(() => {
      const out = evalLib.runDailyEvaluation(app, { today: TODAY })
      assert.equal(out.written, 0)
    })
    assert.ok(app.notices.length >= 1)
  })
})
