/**
 * Integration: evaluate + task upsert/dedupe against a live PocketBase.
 * Expects env TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD (set by verify.ps1).
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"
import {
  hasPb,
  authAdmin,
  createUser,
  createScope,
  makeStamp,
  errText,
} from "../support/index.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const { evaluate } = require(join(root, "host/pb_hooks/reminders/reminders_lib.js"))
const evalLib = require(join(root, "host/pb_hooks/reminders/reminders_eval_lib.js"))
const util = require(join(root, "host/pb_hooks/reminders_util.js"))

describe("reminders integration", { skip: !hasPb }, () => {
  let pb
  let user
  let scope
  let stamp

  before(async () => {
    pb = await authAdmin()
    stamp = makeStamp()
    user = await createUser(pb, {
      email: `rem-${stamp}@tripplanner.test`,
      password: "TestPass-Remind-2026!",
      displayName: "Reminder Test",
    })
    scope = await createScope(pb, {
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

  it("handles unmapped countries, skips past trips, and isolates personal T2 passport scope", async () => {
    const personalScope = await createScope(pb, {
      label: `rem-personal-${stamp}`,
      members: [user.id],
      editors: [user.id],
      owners: [user.id],
    })
    const sharedTripScope = await createScope(pb, {
      label: `rem-shared-${stamp}`,
      members: [user.id],
      editors: [user.id],
      owners: [user.id],
    })
    const passport = await pb.collection("documents").create({
      scope: personalScope.id,
      created_by: user.id,
      kind: "passport",
      label: "US Passport",
      expires_on: "2028-05-01",
      watch_rule: [180, 90, 30],
    })

    const notices = evalLib.assembleNotices({
      today: "2026-12-08",
      scopes: [
        { id: personalScope.id, members: [user.id], editors: [user.id], owners: [user.id] },
        { id: sharedTripScope.id, members: [user.id], editors: [user.id], owners: [user.id] },
      ],
      travelers: [
        { id: "trav_1", user: user.id, scope_id: sharedTripScope.id, nationality: "US" },
      ],
      documents: [
        {
          id: passport.id,
          kind: "passport",
          traveler_id: "trav_1",
          scope_id: personalScope.id,
          expires_on: "2028-05-01",
          watch_rule: [180, 90, 30],
        },
      ],
      trips: [
        {
          id: "past_escape",
          scope_id: sharedTripScope.id,
          start: "2026-09-26",
          end: "2026-10-12",
        },
        {
          id: "upcoming_world",
          scope_id: sharedTripScope.id,
          start: "2026-12-12",
          end: "2026-12-22",
        },
      ],
      days: [
        { trip_id: "past_escape", date: "2026-10-02", country: "Japan", kind: "port" },
        { trip_id: "upcoming_world", date: "2026-12-14", country: "Japan", kind: "port" },
        { trip_id: "upcoming_world", date: "2026-12-16", country: "Mexico", kind: "port" },
      ],
    })

    // Zero tasks generated for completed past trip
    assert.equal(
      notices.filter((n) => n.concern_key.includes("past_escape")).length,
      0
    )
    // Unmapped countries emit manual_verify entry notices instead of throwing
    const japanNotice = notices.find((n) =>
      n.concern_key === "entry:upcoming_world:unmapped_japan:manual_verify:trav_1"
    )
    const mexicoNotice = notices.find((n) =>
      n.concern_key === "entry:upcoming_world:unmapped_mexico:manual_verify:trav_1"
    )
    assert.ok(japanNotice)
    assert.ok(mexicoNotice)

    // Personal T2 passport watch notice stays strictly in personalScope, never sharedTripScope
    const passportNotices = notices.filter((n) =>
      n.concern_key.startsWith(`watch:${passport.id}:`)
    )
    assert.ok(passportNotices.length > 0)
    for (const pn of passportNotices) {
      assert.equal(pn.scope_id, personalScope.id)
      const created = await pb.collection("tasks").create({
        scope: pn.scope_id,
        created_by: user.id,
        title: pn.title,
        source: pn.source,
        concern_key: pn.concern_key,
        fire_date: pn.fire_date,
        deadline: pn.deadline,
        state: "due",
        status: "open",
        document: passport.id,
        module: "documents",
      })
      assert.equal(created.scope, personalScope.id)
    }
  })
})
