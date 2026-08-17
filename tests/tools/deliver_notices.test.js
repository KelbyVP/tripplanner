/**
 * Gap C15 / S17: deliver-notices must export run() and abort when a
 * scopes fetch throws. Caching [] on that throw hides every later task
 * in the same scope for the rest of the run.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { run } from "../../tools/deliver-notices.mjs"

const TODAY = "2026-08-17"

function dueTask(over) {
  return {
    id: "task1",
    state: "due",
    scope: "scope1",
    created_by: "author1",
    fire_date: "2026-08-01",
    ...over,
  }
}

function fakePb(opts) {
  const calls = { scopes: 0, travelers: 0, tokens: 0, notices: 0 }
  const notices = []
  const updates = []
  const lastRunNotices =
    opts.lastRunNotices !== undefined
      ? opts.lastRunNotices
      : [
          {
            outcome: "sent",
            detail: "eval_last_run:ok",
            attempted_on: TODAY,
          },
        ]
  const pb = {
    calls,
    notices,
    updates,
    collection(name) {
      if (name === "tasks") {
        return {
          getFullList: async () => opts.tasks || [],
          update: async (id, data) => {
            updates.push({ id, data })
          },
        }
      }
      if (name === "scopes") {
        return {
          getOne: async (id) => {
            calls.scopes += 1
            if (opts.throwOn === "scopes") throw new Error("scopes down")
            const row = opts.scopes && opts.scopes[id]
            if (!row) throw new Error("missing scope " + id)
            return row
          },
        }
      }
      if (name === "travelers") {
        return {
          getOne: async (id) => {
            calls.travelers += 1
            if (opts.throwOn === "travelers") throw new Error("travelers down")
            const row = opts.travelers && opts.travelers[id]
            if (!row) throw new Error("missing traveler " + id)
            return row
          },
        }
      }
      if (name === "push_tokens") {
        return {
          getFullList: async () => {
            calls.tokens += 1
            if (opts.throwOn === "tokens") throw new Error("tokens down")
            return opts.tokens || []
          },
        }
      }
      if (name === "notice_log") {
        return {
          getFullList: async () => lastRunNotices.concat(notices),
          create: async (row) => {
            calls.notices += 1
            if (opts.throwOn === "notice_log") throw new Error("notice_log down")
            notices.push(row)
            return { id: "n" + calls.notices, ...row }
          },
        }
      }
      throw new Error("unexpected collection " + name)
    },
  }
  return pb
}

describe("deliver-notices run (gap C15)", () => {
  it("exports run and delivers when scopes resolve (expected)", async () => {
    assert.equal(typeof run, "function")
    const pb = fakePb({
      tasks: [dueTask()],
      scopes: { scope1: { id: "scope1", members: ["user1"] } },
      tokens: [{ id: "tok1", user: "user1", token: "dev1", enabled: true }],
    })
    const sent = []
    const summary = await run({
      pb,
      today: TODAY,
      sendFcm: async (req) => {
        sent.push(req)
        return { outcome: "sent" }
      },
    })
    assert.equal(summary.sent, 1)
    assert.equal(summary.failed, 0)
    assert.equal(pb.calls.scopes, 1)
    assert.equal(sent.length, 1)
    assert.equal(pb.updates.length, 1)
    assert.equal(pb.updates[0].data.state, "sent")
  })

  it("skips a future fire_date without fetching scopes (edge)", async () => {
    const pb = fakePb({
      tasks: [dueTask({ fire_date: "2026-09-01" })],
      scopes: { scope1: { id: "scope1", members: ["user1"] } },
    })
    const summary = await run({ pb, today: TODAY })
    assert.equal(summary.skipped, 1)
    assert.equal(pb.calls.scopes, 0)
  })

  it("aborts when the scopes fetch throws and does not cache [] (error)", async () => {
    const pb = fakePb({
      tasks: [dueTask({ id: "t1" }), dueTask({ id: "t2" })],
      throwOn: "scopes",
      tokens: [{ id: "tok1", user: "user1", token: "dev1", enabled: true }],
    })
    await assert.rejects(() => run({ pb, today: TODAY }), /scopes down/)
    assert.equal(pb.calls.scopes, 1)
    assert.equal(pb.notices.length, 0)
    assert.equal(pb.updates.length, 0)

    const recovered = fakePb({
      tasks: [dueTask()],
      scopes: { scope1: { id: "scope1", members: ["user1"] } },
      tokens: [{ id: "tok1", user: "user1", token: "dev1", enabled: true }],
    })
    const summary = await run({
      pb: recovered,
      today: TODAY,
      sendFcm: async () => ({ outcome: "sent" }),
    })
    assert.equal(summary.sent, 1)
    assert.equal(recovered.calls.scopes, 1)
  })

  it("aborts when the traveler fetch throws (error)", async () => {
    const pb = fakePb({
      tasks: [dueTask({ traveler: "trav1" })],
      scopes: { scope1: { id: "scope1", members: ["user1"] } },
      throwOn: "travelers",
    })
    await assert.rejects(() => run({ pb, today: TODAY }), /travelers down/)
    assert.equal(pb.calls.travelers, 1)
    assert.equal(pb.notices.length, 0)
  })

  it("aborts when the tokens fetch throws (error)", async () => {
    const pb = fakePb({
      tasks: [dueTask()],
      scopes: { scope1: { id: "scope1", members: ["user1"] } },
      throwOn: "tokens",
    })
    await assert.rejects(() => run({ pb, today: TODAY }), /tokens down/)
    assert.equal(pb.calls.tokens, 1)
    assert.equal(pb.notices.length, 0)
  })

  it("aborts when the skipped notice_log create throws (error)", async () => {
    const pb = fakePb({
      tasks: [dueTask()],
      scopes: { scope1: { id: "scope1", members: ["user1"] } },
      tokens: [],
      throwOn: "notice_log",
    })
    await assert.rejects(() => run({ pb, today: TODAY }), /notice_log down/)
    assert.equal(pb.calls.notices, 1)
  })
})

describe("deliver-notices run (gap C21)", () => {
  it("rejects the run when failed is set so the process exits nonzero (error)", async () => {
    const pb = fakePb({
      tasks: [dueTask()],
      scopes: { scope1: { id: "scope1", members: ["user1"] } },
      tokens: [{ id: "tok1", user: "user1", token: "dev1", enabled: true }],
    })
    await assert.rejects(
      () =>
        run({
          pb,
          today: TODAY,
          sendFcm: async () => ({ outcome: "failed", detail: "fcm down" }),
        }),
      /failed/
    )
    assert.equal(pb.notices.length, 1)
    assert.equal(pb.notices[0].outcome, "failed")
    assert.equal(pb.updates.length, 0)
  })

  it("rejects when any send failed even if another sent (edge)", async () => {
    const pb = fakePb({
      tasks: [dueTask()],
      scopes: { scope1: { id: "scope1", members: ["user1"] } },
      tokens: [
        { id: "tok1", user: "user1", token: "dev1", enabled: true },
        { id: "tok2", user: "user1", token: "dev2", enabled: true },
      ],
    })
    let n = 0
    await assert.rejects(
      () =>
        run({
          pb,
          today: TODAY,
          sendFcm: async () => {
            n += 1
            if (n === 1) return { outcome: "sent" }
            return { outcome: "failed", detail: "boom" }
          },
        }),
      /failed/
    )
    assert.equal(n, 2)
    assert.equal(pb.updates.length, 1)
  })

  it("aborts when TP_URL is missing rather than defaulting (error)", async () => {
    await assert.rejects(
      () =>
        run({
          env: {
            TP_ADMIN_EMAIL: "admin@x",
            TP_ADMIN_PASSWORD: "secret",
          },
        }),
      /TP_URL/
    )
  })

  it("aborts when TP_URL is empty rather than defaulting (edge)", async () => {
    await assert.rejects(
      () =>
        run({
          env: {
            TP_URL: "",
            TP_ADMIN_EMAIL: "admin@x",
            TP_ADMIN_PASSWORD: "secret",
          },
        }),
      /TP_URL/
    )
  })
})

describe("deliver-notices run threads today (gap C34)", () => {
  it("uses the injected today and skips a later fire_date (expected)", async () => {
    const pb = fakePb({
      tasks: [dueTask({ fire_date: "2099-06-01" })],
      lastRunNotices: [
        {
          outcome: "sent",
          detail: "eval_last_run:ok",
          attempted_on: "2099-01-01",
        },
      ],
    })
    const summary = await run({ pb, today: "2099-01-01" })
    assert.equal(summary.today, "2099-01-01")
    assert.equal(summary.skipped, 1)
  })

  it("rejects an unparsable today (error)", async () => {
    const pb = fakePb({ tasks: [] })
    await assert.rejects(() => run({ pb, today: "nope" }), /today/)
  })
})
