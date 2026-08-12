/**
 * Integration: evaluate + task upsert/dedupe against a live PocketBase.
 * Expects env TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD (set by verify.ps1).
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import PocketBase from "pocketbase"
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const { evaluate } = require(join(root, "pb/pb_hooks/reminders_lib.js"))
const util = require(join(root, "pb/pb_hooks/reminders_util.js"))

const URL = process.env.TP_URL
const EMAIL = process.env.TP_ADMIN_EMAIL
const PASS = process.env.TP_ADMIN_PASSWORD
const skip = !URL || !EMAIL || !PASS

function errText(e) {
  return (e?.message || "") + " " + JSON.stringify(e?.response ?? {})
}

describe("reminders integration", { skip }, () => {
  let pb
  let user
  let scope
  let stamp

  before(async () => {
    pb = new PocketBase(URL)
    pb.autoCancellation(false)
    await pb.collection("_superusers").authWithPassword(EMAIL, PASS)
    stamp = Math.random().toString(36).slice(2, 10)
    user = await pb.collection("users").create({
      email: `rem-${stamp}@tripplanner.test`,
      password: "TestPass-Remind-2026!",
      passwordConfirm: "TestPass-Remind-2026!",
      emailVisibility: true,
      verified: true,
      display_name: "Reminder Test",
    })
    scope = await pb.collection("scopes").create({
      label: `rem-scope-${stamp}`,
      members: [user.id],
      editors: [user.id],
      owners: [user.id],
    })
  })

  it("upserts due tasks from evaluate and dedupes on concern_key", async () => {
    const today = "2026-08-11"
    let doc
    try {
      doc = await pb.collection("documents").create({
        scope: scope.id,
        created_by: user.id,
        kind: "other",
        label: "test cert",
        expires_on: "2026-09-10",
        watch_rule: [30],
      })
    } catch (e) {
      assert.fail("document create: " + errText(e))
    }

    const notices = evaluate({
      today,
      travelers: [],
      documents: [
        {
          id: doc.id,
          kind: "other",
          scope_id: scope.id,
          expires_on: "2026-09-10",
          watch_rule: [30],
        },
      ],
      trips: [],
    })
    assert.equal(notices.length, 1)
    const n = notices[0]
    assert.equal(n.fire_date, "2026-08-11")

    let a
    try {
      a = await pb.collection("tasks").create({
        scope: scope.id,
        created_by: user.id,
        title: n.title,
        source: n.source,
        concern_key: n.concern_key,
        fire_date: n.fire_date,
        deadline: n.deadline,
        state: "due",
        status: "open",
        document: doc.id,
        module: "documents",
      })
    } catch (e) {
      assert.fail("task create: " + errText(e))
    }

    const list1 = await pb.collection("tasks").getFullList({
      filter: `concern_key = "${n.concern_key}"`,
    })
    assert.equal(list1.length, 1)

    try {
      await pb.collection("tasks").update(a.id, {
        title: "A document needs attention",
        state: "due",
        status: "open",
      })
    } catch (e) {
      assert.fail("task update: " + errText(e))
    }

    const list2 = await pb.collection("tasks").getFullList({
      filter: `concern_key = "${n.concern_key}"`,
    })
    assert.equal(list2.length, 1)
  })

  it("shouldResend respects last_sent_at backoff", () => {
    assert.equal(
      util.shouldResend({ state: "sent", last_sent_at: "2026-08-11" }, "2026-08-11", 3),
      false
    )
    assert.equal(
      util.shouldResend({ state: "sent", last_sent_at: "2026-08-08" }, "2026-08-11", 3),
      true
    )
    assert.equal(util.shouldResend({ state: "due" }, "2026-08-11", 3), true)
    assert.equal(util.shouldResend({ state: "confirmed" }, "2026-08-11", 3), false)
  })

  it("relative trip prompts have no hard-coded Escape calendar dates", () => {
    const prompts = util.buildRelativeTripPrompts({
      id: "tx",
      start: "2027-01-01",
      end: "2027-01-15",
      scope_id: "s1",
    })
    for (const p of prompts) {
      assert.ok(
        !String(p.deadline).startsWith("2026-05") &&
          !String(p.deadline).startsWith("2026-07"),
        `unexpected Escape hardcode: ${p.concern_key} ${p.deadline}`
      )
    }
    assert.ok(prompts.some((p) => p.concern_key.endsWith(":checkin")))
    assert.ok(prompts.every((p) => !String(p.concern_key).includes("passport")))
  })

  it("task create derives status from state (hook)", async () => {
    const row = await pb.collection("tasks").create({
      scope: scope.id,
      created_by: user.id,
      title: "status derive",
      module: "documents",
      source: "watch",
      concern_key: `watch:status-${stamp}:30`,
      fire_date: "2026-08-11",
      deadline: "2026-09-10",
      state: "due",
    })
    assert.equal(row.status, "open")
    const conf = await pb.collection("tasks").update(row.id, { state: "confirmed" })
    assert.equal(conf.status, "done")
  })
})
