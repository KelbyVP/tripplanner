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
const evalLib = require(join(hooksDir, "reminders_eval_lib.js"))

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
