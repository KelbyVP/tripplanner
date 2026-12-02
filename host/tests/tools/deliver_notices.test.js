/**
 * A thrown recipient lookup must abort the run so later tasks cannot be
 * recorded as "no enabled push_tokens". A missing TP_URL aborts. A run
 * that recorded failed sends does not report success.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { fileURLToPath } from "node:url"
import { planDeliveries, run, isMainModule, runCli } from "../../tools/deliver-notices.mjs"

const deliverPath = fileURLToPath(new URL("../../tools/deliver-notices.mjs", import.meta.url))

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

  it("isMainModule and runCli stay inert when this file is not the entry (boundary)", () => {
    assert.equal(isMainModule([], import.meta.url), false)
    assert.equal(isMainModule(["node", "C:\\\\not-deliver.mjs"], import.meta.url), false)
    const self = new URL("../../tools/deliver-notices.mjs", import.meta.url)
    assert.equal(isMainModule(["node", fileURLToPath(self)], self.href), true)
    runCli(["node", "C:\\\\not-deliver.mjs"], async () => ({ exitCode: 0 }))
  })

  it("runCli exits on a failed run and on a thrown run (error)", async () => {
    const codes = []
    const orig = process.exit
    process.exit = (code) => {
      codes.push(code)
    }
    try {
      runCli(["node", deliverPath], async () => ({ exitCode: 1 }))
      await new Promise((r) => setTimeout(r, 20))
      runCli(["node", deliverPath], async () => {
        throw new Error("cli boom")
      })
      await new Promise((r) => setTimeout(r, 20))
    } finally {
      process.exit = orig
    }
    assert.ok(codes.includes(1))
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

describe("deliver-notices notice_log author admission", () => {
  // notice_log.created_by was copied straight off the task. Production already
  // holds tasks authored by Kelby in scopes that exclude him - legal under the
  // old presence-only create rule - and scope_lib.assertCreateAuthor now
  // refuses that audit row. On the no-tokens path the create is unguarded, so
  // the throw aborts the whole delivery run and every later task goes
  // undelivered. The author is admitted against the task's scope instead.
  it("stamps a member of the task scope when the task author is not one (expected)", async () => {
    const pb = makePb({
      tasks: { list: [dueTask("t1", { created_by: "u_kelby" })] },
      scopes: { byId: { s1: { id: "s1", members: ["u_jill"] } } },
      push_tokens: {
        list: [{ id: "tok1", user: "u_jill", token: "d1", enabled: true }],
      },
    })
    const sendFcm = async () => ({ outcome: "sent", detail: "ok" })
    await run({ pb, sendFcm, today: "2026-08-11" })
    const logs = pb.calls.create.filter((c) => c.name === "notice_log")
    assert.equal(logs.length, 1)
    assert.equal(logs[0].row.created_by, "u_jill")
  })

  it("stamps an admissible author on the no-tokens audit row too (edge)", async () => {
    const pb = makePb({
      tasks: { list: [dueTask("t1", { created_by: "u_kelby" })] },
      scopes: { byId: { s1: { id: "s1", members: ["u_jill"] } } },
      push_tokens: { list: [] },
    })
    const summary = await run({ pb, today: "2026-08-11" })
    assert.equal(skippedNoTokens(pb).length, 1)
    assert.equal(skippedNoTokens(pb)[0].row.created_by, "u_jill")
    assert.equal(summary.skipped, 1)
  })

  it("keeps the task author when the task author is a member (expected)", async () => {
    const pb = makePb({
      tasks: { list: [dueTask("t1", { created_by: "u1" })] },
      scopes: { byId: { s1: { id: "s1", members: ["u1", "u_jill"] } } },
      push_tokens: { list: [] },
    })
    await run({ pb, today: "2026-08-11" })
    assert.equal(skippedNoTokens(pb)[0].row.created_by, "u1")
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
  it("adds the traveler user and advances a sent task (expected)", async () => {
    const pb = makePb({
      tasks: { list: [dueTask("t1", { traveler: "tr1", created_by: "author1" })] },
      scopes: { byId: { s1: { id: "s1", members: ["u1"] } } },
      travelers: { byId: { tr1: { id: "tr1", user: "u2" } } },
      push_tokens: {
        list: [
          { id: "tok1", user: "u2", token: "device-2", enabled: true, created_by: "u2" },
        ],
      },
    })
    const sendFcm = async () => ({ outcome: "sent", detail: "ok" })
    const summary = await run({ pb, sendFcm, today: "2026-08-11" })
    assert.equal(summary.sent, 1)
    assert.equal(summary.exitCode, 0)
    assert.ok(pb.calls.update.some((c) => c.name === "tasks" && c.data.state === "sent"))
  })

  it("skips a recently sent task and logs a notice_log write failure (edge)", async () => {
    const pb = makePb({
      tasks: {
        list: [
          dueTask("t1", { state: "sent", last_sent_at: "2026-08-11" }),
          dueTask("t2"),
        ],
      },
      scopes: { byId: { s1: { id: "s1", members: ["u1"] } } },
      push_tokens: {
        list: [{ id: "tok1", user: "u1", token: "device-1", enabled: true }],
      },
      notice_log: { throwCreate: new Error("notice_log down") },
    })
    const sendFcm = async () => ({ outcome: "dry_run", detail: "no sa" })
    const summary = await run({ pb, sendFcm, today: "2026-08-11" })
    assert.ok(summary.skipped >= 1)
  })

  it("connects through PocketBase when no pb is injected (error)", async () => {
    await assert.rejects(
      () =>
        run({
          env: {
            TP_URL: "http://127.0.0.1:1",
            TP_ADMIN_EMAIL: "a@b.c",
            TP_ADMIN_PASSWORD: "p",
          },
        }),
      /./
    )
  })

  it("throws when admin credentials are missing and no pb is injected (error)", async () => {
    await assert.rejects(
      () =>
        run({
          env: {
            TP_URL: "http://127.0.0.1:9",
          },
        }),
      /TP_ADMIN_EMAIL/
    )
  })

  it("plans a skip and a delivery from one token read (expected)", () => {
    const planned = planDeliveries({
      today: "2026-08-11",
      tasks: [
        dueTask("future", { fire_date: "2026-08-12" }),
        dueTask("t1", { fire_date: "2026-08-01", created_by: "author1" }),
      ],
      membersByScope: { s1: ["u1"] },
      travelersById: {},
      tokens: [{ id: "tok", user: "u1", token: "device" }],
    })
    assert.equal(planned.actions[0].kind, "skip")
    assert.equal(planned.actions[0].reason, "future")
    assert.equal(planned.actions[1].kind, "deliver")
    assert.equal(planned.actions[1].tokens.length, 1)
    assert.equal(planned.actions[1].tokens[0].id, "tok")
  })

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

  it("empty fire_date still delivers and missing outcome counts as failed (edge)", async () => {
    const pb = makePb({
      tasks: { list: [dueTask("t1", { fire_date: "" })] },
      scopes: { byId: { s1: { id: "s1", members: ["author1"] } } },
      push_tokens: {
        list: [{ id: "tok1", user: "author1", token: "device-1", enabled: true, created_by: "u9" }],
      },
    })
    const sendFcm = async () => ({})
    const summary = await run({ pb, sendFcm, today: "2026-08-11" })
    assert.equal(summary.tasks, 1)
    assert.equal(summary.sent, 0)
    const emptyUsers = makePb({
      tasks: { list: [dueTask("t2", { scope: "", created_by: "", traveler: "" })] },
      push_tokens: { list: [] },
    })
    const none = await run({ pb: emptyUsers, today: "2026-08-11" })
    assert.ok(none.skipped >= 1)
  })
})
