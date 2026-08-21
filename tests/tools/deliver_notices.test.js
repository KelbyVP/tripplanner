/**
 * A thrown recipient lookup must abort the run so later tasks cannot be
 * recorded as "no enabled push_tokens". A missing TP_URL aborts. A run
 * that recorded failed sends does not report success.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { run } from "../../tools/deliver-notices.mjs"

function dueTask(id, extra) {
  return {
    id,
    state: "due",
    fire_date: "2000-01-01",
    scope: "s1",
    created_by: "author1",
    ...(extra || {}),
  }
}

function makePb(handlers) {
  const calls = { getOne: [], getFullList: [], create: [], update: [] }
  return {
    calls,
    collection(name) {
      const h = handlers[name] || {}
      return {
        async getFullList(query) {
          calls.getFullList.push({ name, query })
          if (h.throwFull) throw h.throwFull
          if (h.getFullList) return h.getFullList(query)
          return h.list || []
        },
        async getOne(id) {
          calls.getOne.push({ name, id })
          if (h.throwOne) throw h.throwOne
          if (h.getOne) return h.getOne(id)
          const row = h.byId && h.byId[id]
          if (!row) throw new Error(name + " missing " + id)
          return row
        },
        async create(row) {
          calls.create.push({ name, row })
          if (h.throwCreate) throw h.throwCreate
          return { id: "n" + calls.create.length, ...row }
        },
        async update(id, data) {
          calls.update.push({ name, id, data })
          return { id, ...data }
        },
      }
    },
  }
}

function skippedNoTokens(pb) {
  return pb.calls.create.filter(
    (c) =>
      c.name === "notice_log" &&
      c.row &&
      c.row.detail === "no enabled push_tokens for task recipients"
  )
}

describe("deliver-notices run (S17, C15)", () => {
  it("exports run so the delivery path is importable (S17)", () => {
    assert.equal(typeof run, "function")
  })

  it("aborts when the scopes fetch throws rather than caching empty members (C15)", async () => {
    const pb = makePb({
      tasks: { list: [dueTask("t1"), dueTask("t2")] },
      scopes: { throwOne: new Error("scopes down") },
    })
    await assert.rejects(() => run({ pb }), /scopes down/)
    assert.equal(pb.calls.getOne.filter((c) => c.name === "scopes").length, 1)
    assert.equal(
      skippedNoTokens(pb).length,
      0,
      "must not log skipped/no tokens after a scopes throw"
    )
  })

  it("aborts when the travelers fetch throws rather than omitting the user (C15)", async () => {
    const pb = makePb({
      tasks: { list: [dueTask("t1", { traveler: "tr1" }), dueTask("t2")] },
      scopes: { byId: { s1: { id: "s1", members: ["u1"] } } },
      travelers: { throwOne: new Error("travelers down") },
    })
    await assert.rejects(() => run({ pb }), /travelers down/)
    assert.equal(skippedNoTokens(pb).length, 0)
  })

  it("aborts when the push_tokens fetch throws rather than treating it as no tokens (C15)", async () => {
    const pb = makePb({
      tasks: { list: [dueTask("t1"), dueTask("t2")] },
      scopes: { byId: { s1: { id: "s1", members: ["u1"] } } },
      push_tokens: { throwFull: new Error("tokens down") },
    })
    await assert.rejects(() => run({ pb }), /tokens down/)
    assert.equal(
      skippedNoTokens(pb).length,
      0,
      "must not record no enabled push_tokens after a tokens throw"
    )
  })

  it("aborts when a skipped notice_log write throws rather than continuing (C15)", async () => {
    const pb = makePb({
      tasks: { list: [dueTask("t1"), dueTask("t2")] },
      scopes: { byId: { s1: { id: "s1", members: ["u1"] } } },
      push_tokens: { list: [] },
      notice_log: { throwCreate: new Error("notice_log down") },
    })
    await assert.rejects(() => run({ pb }), /notice_log down/)
    assert.equal(pb.calls.create.filter((c) => c.name === "notice_log").length, 1)
  })

  it("caches successful scope members and still skips when no tokens exist", async () => {
    const pb = makePb({
      tasks: { list: [dueTask("t1"), dueTask("t2")] },
      scopes: { byId: { s1: { id: "s1", members: ["u1"] } } },
      push_tokens: { list: [] },
    })
    const summary = await run({ pb })
    assert.equal(pb.calls.getOne.filter((c) => c.name === "scopes").length, 1)
    assert.equal(skippedNoTokens(pb).length, 2)
    assert.equal(summary.skipped, 2)
  })
})

describe("deliver-notices run (C21)", () => {
  it("aborts when TP_URL is missing rather than defaulting to the gate port", async () => {
    await assert.rejects(
      () =>
        run({
          env: {
            TP_ADMIN_EMAIL: "admin@tripplanner.test",
            TP_ADMIN_PASSWORD: "secret",
          },
        }),
      (err) => {
        assert.match(String(err && err.message), /TP_URL/)
        assert.doesNotMatch(String(err && err.message), /127\.0\.0\.1:18091/)
        return true
      }
    )
  })

  it("a failed delivery run exits nonzero", async () => {
    const pb = makePb({
      tasks: { list: [dueTask("t1")] },
      scopes: { byId: { s1: { id: "s1", members: ["u1"] } } },
      push_tokens: {
        list: [{ id: "tok1", user: "u1", token: "device-1", enabled: true }],
      },
    })
    const sendFcm = async () => ({ outcome: "failed", detail: "fcm down" })
    const summary = await run({ pb, sendFcm })
    assert.equal(summary.failed, 1)
    assert.equal(summary.exitCode, 1)
  })
})

describe("deliver-notices run (C34)", () => {
  it("uses an explicit today with no module patching", async () => {
    const pb = makePb({
      tasks: { list: [dueTask("t1", { fire_date: "2026-08-11" })] },
      scopes: { byId: { s1: { id: "s1", members: ["u1"] } } },
      push_tokens: { list: [] },
    })
    const summary = await run({ pb, today: "2026-08-10" })
    assert.equal(summary.today, "2026-08-10")
    assert.equal(summary.skipped, 1)
    assert.equal(
      skippedNoTokens(pb).length,
      0,
      "fire_date after today must skip before the tokens lookup"
    )
  })
})
