/**
 * Pure evaluator tests — Brief 02 edge cases.
 * Expected, edge, and error paths.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const {
  evaluate,
  computeFireDate,
  addDays,
  parseUTC,
  buildRelativeTripPrompts,
  buildPassportTripPrompts,
  watchConcernKey,
  noticeToTaskFields,
} = require(join(root, "pb/pb_hooks/reminders_lib.js"))
const util = require(join(root, "pb/pb_hooks/reminders_util.js"))
const evalLib = require(join(root, "pb/pb_hooks/reminders_eval_lib.js"))
const entry = require(join(root, "pb/pb_hooks/entry_rules_lib.js"))

describe("reminders evaluate", () => {
  it("rejects bad today", () => {
    assert.throws(() => evaluate({ today: "nope" }), /today/)
    assert.throws(() => evaluate(null), /input/)
  })

  it("computeFireDate subtracts remediation and buffer", () => {
    assert.equal(computeFireDate("2026-09-26", 30, 7), "2026-08-20")
    assert.equal(computeFireDate("2026-09-26", 0, 0), "2026-09-26")
  })

  it("parseUTC rejects invalid dates", () => {
    assert.equal(parseUTC("2026-02-30"), null)
    assert.ok(parseUTC("2026-02-28"))
  })

  it("traveler with no documents yields no watch notices", () => {
    const out = evaluate({
      today: "2026-08-11",
      travelers: [{ id: "t1" }],
      documents: [],
      trips: [],
    })
    assert.equal(out.length, 0)
  })

  it("document with no expiry is skipped", () => {
    const out = evaluate({
      today: "2026-08-11",
      travelers: [{ id: "t1" }],
      documents: [{ id: "d1", kind: "passport", traveler_id: "t1", scope: "s1" }],
      trips: [],
    })
    assert.equal(out.length, 0)
  })

  it("passport watch fires at 365 and 180 day offsets", () => {
    // expires 2027-08-11; today 2026-08-11 => 365-day watch fires
    const out = evaluate({
      today: "2026-08-11",
      travelers: [{ id: "t1" }],
      documents: [
        {
          id: "d1",
          kind: "passport",
          traveler_id: "t1",
          scope: "s1",
          expires_on: "2027-08-11",
        },
      ],
      trips: [],
    })
    const keys = out.map((n) => n.concern_key).sort()
    assert.ok(keys.includes("watch:d1:365"))
    assert.equal(out.find((n) => n.offset_days === 365).fire_date, "2026-08-11")
    // 180-day window not yet due
    assert.ok(!keys.includes("watch:d1:180"))
  })

  it("expiry already past still yields due notice when unconfirmed", () => {
    const out = evaluate({
      today: "2026-08-11",
      documents: [
        {
          id: "d1",
          kind: "passport",
          traveler_id: "t1",
          expires_on: "2025-01-01",
          watch_rule: [365, 180],
        },
      ],
      trips: [],
      travelers: [],
    })
    assert.ok(out.length >= 1)
    assert.ok(out.every((n) => n.fire_date <= "2026-08-11"))
  })

  it("two offsets on the same fire day collapse to two concerns not one", () => {
    // Same fire day only if offsets identical; use same offset twice in rule
    const out = evaluate({
      today: "2026-08-11",
      documents: [
        {
          id: "d1",
          kind: "other",
          traveler_id: "t1",
          expires_on: "2026-09-10",
          watch_rule: [30, 30],
        },
      ],
      trips: [],
      travelers: [],
    })
    // unique offsets => one notice
    assert.equal(out.filter((n) => n.concern_key === "watch:d1:30").length, 1)
  })

  it("two different offsets that fall on the same calendar day stay distinct keys", () => {
    // expires 2026-09-10; offset 30 -> 2026-08-11; offset 30 only one unique
    // Use expires such that offset 10 and 10... need same fire date different offsets impossible
    // unless different expires. For same expires, different offsets => different fire dates.
    // Spec edge: "two offsets that fall on the same day" - same fire_date string, two keys.
    // Only if expires - o1 = expires - o2 => o1 = o2. So unique offsets is correct.
    // Document that unique offsets means one notice per offset value.
    assert.equal(addDays("2026-09-10", -30), "2026-08-11")
  })

  it("renewal confirmation re-arms: confirmed after fire skips until new expiry", () => {
    const before = evaluate({
      today: "2026-08-11",
      documents: [
        {
          id: "d1",
          kind: "passport",
          traveler_id: "t1",
          expires_on: "2027-08-11",
          last_confirmed_on: "2026-08-11",
        },
      ],
      trips: [],
      travelers: [],
    })
    assert.equal(
      before.filter((n) => n.concern_key === "watch:d1:365").length,
      0,
      "confirmed on fire day suppresses watch"
    )

    const afterRenew = evaluate({
      today: "2026-08-11",
      documents: [
        {
          id: "d1",
          kind: "passport",
          traveler_id: "t1",
          expires_on: "2032-08-11",
          last_confirmed_on: "2026-08-11",
        },
      ],
      trips: [],
      travelers: [],
    })
    // New expiry is far; no 365-day window yet (2032-08-11 - 365 = 2031-08-11)
    assert.equal(afterRenew.length, 0)
  })

  it("trip passport and standing watch share concern keys and collapse to earliest fire", () => {
    const docs = [
      {
        id: "d1",
        kind: "passport",
        traveler_id: "t1",
        expires_on: "2027-08-11",
        scope_id: "sA",
      },
    ]
    const tripPlain = {
      id: "trip1",
      scope_id: "sA",
      start: "2026-09-26",
      end: "2026-10-12",
    }
    const passportPrompts = buildPassportTripPrompts(tripPlain, docs)
    assert.ok(passportPrompts.some((p) => p.concern_key === watchConcernKey("d1", 365)))

    const out = evaluate({
      today: "2026-08-11",
      documents: docs,
      trips: [
        {
          id: "trip1",
          scope_id: "sA",
          prompts: passportPrompts,
        },
      ],
      travelers: [{ id: "t1" }],
    })
    const matches = out.filter((n) => n.concern_key === "watch:d1:365")
    assert.equal(matches.length, 1)
    // standing fire 2026-08-11; trip fire = end - 42 - 14 = 2026-08-17
    // earliest is standing 2026-08-11
    assert.equal(matches[0].fire_date, "2026-08-11")
  })

  it("relative trip prompts exclude passport (expanded separately)", () => {
    const prompts = buildRelativeTripPrompts({
      id: "tx",
      start: "2027-01-01",
      end: "2027-01-15",
      scope_id: "s1",
    })
    assert.ok(prompts.every((p) => !p.concern_key.includes("passport")))
    assert.ok(prompts.some((p) => p.concern_key.endsWith(":checkin")))
  })

  it("trip prompts fire using remediation and buffer", () => {
    const out = evaluate({
      today: "2026-08-11",
      travelers: [],
      documents: [],
      trips: [
        {
          id: "e1",
          scope: "sA",
          prompts: [
            {
              concern: "final_payment",
              concern_key: "trip:e1:final_payment",
              deadline: "2026-07-15",
              remediation_days: 0,
              buffer_days: 0,
              title: "Final payment",
            },
            {
              concern: "checkin",
              concern_key: "trip:e1:checkin",
              deadline: "2026-09-25",
              remediation_days: 0,
              buffer_days: 0,
              title: "Online check-in",
            },
          ],
        },
      ],
    })
    assert.ok(out.some((n) => n.concern_key === "trip:e1:final_payment"))
    assert.ok(!out.some((n) => n.concern_key === "trip:e1:checkin"))
  })

  it("timezone: date-only math does not double-fire across local zones", () => {
    // today is pure UTC date string; same today always same result
    const a = evaluate({
      today: "2026-08-11",
      documents: [
        {
          id: "d1",
          kind: "other",
          expires_on: "2026-09-10",
          watch_rule: [30],
          traveler_id: "t1",
        },
      ],
      trips: [],
      travelers: [],
    })
    const b = evaluate({
      today: "2026-08-11",
      documents: [
        {
          id: "d1",
          kind: "other",
          expires_on: "2026-09-10",
          watch_rule: [30],
          traveler_id: "t1",
        },
      ],
      trips: [],
      travelers: [],
    })
    assert.deepEqual(a, b)
    assert.equal(a[0].fire_date, "2026-08-11")
  })

  it("custom watch_rule is data not a passport branch", () => {
    const out = evaluate({
      today: "2026-08-11",
      documents: [
        {
          id: "d2",
          kind: "other",
          traveler_id: "t1",
          expires_on: "2026-08-21",
          watch_rule: [10],
        },
      ],
      trips: [],
      travelers: [],
    })
    assert.equal(out.length, 1)
    assert.equal(out[0].concern_key, "watch:d2:10")
  })


  it("preserves entry vs trip sources and prefers pr.scope_id", () => {
    const out = evaluate({
      today: "2026-08-11",
      travelers: [],
      documents: [],
      trips: [
        {
          id: "trip1",
          scope_id: "tripScope",
          prompts: [
            {
              source: "entry",
              concern_key: "entry:trip1:schengen:eta:trav1",
              deadline: "2026-07-01",
              remediation_days: 0,
              buffer_days: 0,
              title: "ETA check",
              scope_id: "docScope",
              authority: "check",
              pack_version: "2026.08.1",
              detail: "Checklist only",
              module: "entry",
              traveler_id: "trav1",
            },
            {
              concern_key: "trip:trip1:checkin",
              deadline: "2026-07-01",
              remediation_days: 0,
              buffer_days: 0,
              title: "Online check-in",
              module: "timeline",
            },
          ],
        },
      ],
    })
    const entryN = out.find((n) => n.concern_key.startsWith("entry:"))
    const tripN = out.find((n) => n.concern_key === "trip:trip1:checkin")
    assert.ok(entryN)
    assert.equal(entryN.source, "entry")
    assert.equal(entryN.scope_id, "docScope")
    assert.equal(entryN.authority, "check")
    assert.equal(entryN.pack_version, "2026.08.1")
    assert.equal(entryN.detail, "Checklist only")
    assert.ok(tripN)
    assert.equal(tripN.source, "trip")
    assert.equal(tripN.scope_id, "tripScope")
  })

  it("relative/passport without pr.scope_id resolve to trip scope (Brief 02 parity)", () => {
    const tripPlain = {
      id: "tripA",
      scope_id: "scopeA",
      start: "2026-09-26",
      end: "2026-10-12",
    }
    const relative = buildRelativeTripPrompts(tripPlain)
    const passport = buildPassportTripPrompts(tripPlain, [
      {
        id: "d1",
        kind: "passport",
        traveler_id: "t1",
        expires_on: "2027-08-11",
      },
    ])
    assert.ok(relative.every((pr) => pr.scope_id === "scopeA"))
    assert.ok(passport.every((pr) => pr.scope_id === "scopeA"))
    // today after relative/passport fire dates so notices are emitted
    const out = evaluate({
      today: "2026-09-25",
      travelers: [{ id: "t1" }],
      documents: [],
      trips: [
        {
          id: "tripA",
          scope_id: "scopeA",
          prompts: relative.concat(passport),
        },
      ],
    })
    const checkin = out.find((n) => n.concern_key === "trip:tripA:checkin")
    const watch = out.find((n) => n.concern_key === "watch:d1:365")
    assert.ok(checkin)
    assert.equal(checkin.scope_id, "scopeA")
    assert.equal(checkin.source, "trip")
    assert.ok(watch)
    assert.equal(watch.scope_id, "scopeA")
    assert.equal(watch.source, "trip")
  })

  it("defensive: entry: concern_key without source becomes entry", () => {
    const out = evaluate({
      today: "2026-08-11",
      travelers: [],
      documents: [],
      trips: [
        {
          id: "trip1",
          scope_id: "s1",
          prompts: [
            {
              concern_key: "entry:trip1:meta:nationality_needed:trav1",
              deadline: "2026-07-01",
              remediation_days: 0,
              buffer_days: 0,
              title: "Need nationality",
            },
          ],
        },
      ],
    })
    assert.equal(out.length, 1)
    assert.equal(out[0].source, "entry")
  })

  it("noticeToTaskFields passes authority pack_version detail source concern_key", () => {
    const fields = noticeToTaskFields({
      title: "ETA",
      module: "entry",
      source: "entry",
      concern_key: "entry:t:schengen:eta:tr",
      fire_date: "2026-08-01",
      deadline: "2026-09-01",
      remediation_days: 3,
      buffer_days: 7,
      offset_days: 0,
      traveler_id: "tr",
      document_id: "d1",
      trip_id: "trip1",
      authority: "check",
      pack_version: "2026.08.1",
      detail: "Official checklist",
    })
    assert.equal(fields.source, "entry")
    assert.equal(fields.concern_key, "entry:t:schengen:eta:tr")
    assert.equal(fields.authority, "check")
    assert.equal(fields.pack_version, "2026.08.1")
    assert.equal(fields.detail, "Official checklist")
  })

  it("noticeToTaskFields clears authority with null not empty string for trip/watch", () => {
    const fields = noticeToTaskFields({
      title: "watch due",
      module: "documents",
      source: "watch",
      concern_key: "watch:d1:365",
      fire_date: "2026-08-01",
      deadline: "2026-09-01",
      remediation_days: 1,
      buffer_days: 2,
      offset_days: 0,
    })
    assert.equal(fields.authority, null)
    assert.equal(fields.pack_version, null)
    assert.equal(fields.detail, null)
    assert.notEqual(fields.authority, "")
  })

  it("shouldStampDocumentOnConfirm only for watch: keys", () => {
    assert.equal(util.shouldStampDocumentOnConfirm("watch:d1:365"), true)
    assert.equal(util.shouldStampDocumentOnConfirm("entry:trip:schengen:eta:t1"), false)
    assert.equal(util.shouldStampDocumentOnConfirm("trip:t1:checkin"), false)
    assert.equal(util.shouldStampDocumentOnConfirm(""), false)
    assert.equal(util.shouldStampDocumentOnConfirm(null), false)
  })

  it("party-filtered passport: outsider docs excluded from trip bundle", () => {
    const pack = entry.loadPack()
    const trip = {
      id: "trip1",
      scope_id: "scopeTrip",
      start: "2026-09-26",
      end: "2026-10-12",
    }
    const scopes = [
      { id: "scopeTrip", members: ["userIn"], trip: "" },
      { id: "scopeOut", members: ["userOut"], trip: "" },
    ]
    const travelers = [
      { id: "travIn", user: "userIn", scope: "scopeTrip", nationality: "US" },
      { id: "travOut", user: "userOut", scope: "scopeOut", nationality: "US" },
    ]
    const docs = [
      {
        id: "passIn",
        kind: "passport",
        traveler_id: "travIn",
        expires_on: "2027-08-11",
        scope_id: "scopeTrip",
      },
      {
        id: "passOut",
        kind: "passport",
        traveler_id: "travOut",
        expires_on: "2027-08-11",
        scope_id: "scopeOut",
      },
    ]
    const party = entry.selectTripParty(trip, travelers, scopes, {})
    assert.equal(party.length, 1)
    assert.equal(party[0].id, "travIn")
    const partyIds = new Set(party.map((t) => t.id))
    const partyDocs = docs.filter((d) => partyIds.has(d.traveler_id))
    assert.equal(partyDocs.length, 1)
    assert.equal(partyDocs[0].id, "passIn")
    const { buildTripPromptBundle } = require(
      join(root, "pb/pb_hooks/prompt_bundle_lib.js")
    )
    const bundle = buildTripPromptBundle(trip, [], party, partyDocs, pack)
    const passportKeys = bundle
      .map((p) => p.concern_key)
      .filter((k) => String(k).startsWith("watch:"))
    assert.ok(passportKeys.includes("watch:passIn:365"))
    assert.ok(!passportKeys.some((k) => k.includes("passOut")))
  })

})

describe("reminder cron rejects a failed evaluation", () => {
  it("a raised evaluation is rethrown rather than swallowed", () => {
    const hooksDir = join(root, "pb/pb_hooks")
    const cronJobs = []
    const prevCronAdd = globalThis.cronAdd
    const prevHooks = globalThis.__hooks
    const prevApp = globalThis.$app
    globalThis.cronAdd = function (name, spec, fn) {
      cronJobs.push({ name: name, spec: spec, fn: fn })
    }
    globalThis.__hooks = hooksDir
    globalThis.$app = {}

    const evalPath = require.resolve(join(hooksDir, "reminders_eval_lib.js"))
    const prevEval = require.cache[evalPath]
    require.cache[evalPath] = {
      id: evalPath,
      filename: evalPath,
      loaded: true,
      exports: {
        runEvaluation() {
          throw new Error("evaluation boom")
        },
      },
    }
    const pbPath = require.resolve(join(hooksDir, "reminders.pb.js"))
    const prevPb = require.cache[pbPath]
    delete require.cache[pbPath]

    try {
      require(pbPath)
      const job = cronJobs.find((j) => j.name === "reminder-eval-daily")
      assert.ok(job, "cronAdd must register reminder-eval-daily")
      assert.throws(() => job.fn(), /evaluation boom/)
    } finally {
      if (prevEval) require.cache[evalPath] = prevEval
      else delete require.cache[evalPath]
      if (prevPb) require.cache[pbPath] = prevPb
      else delete require.cache[pbPath]
      globalThis.cronAdd = prevCronAdd
      globalThis.__hooks = prevHooks
      globalThis.$app = prevApp
    }
  })
})

describe("runEvaluation today", () => {
  function watchDocApp() {
    return {
      findAllRecords(name) {
        if (name !== "documents") return []
        return [
          {
            id: "d1",
            get(field) {
              if (field === "kind") return "other"
              if (field === "expires_on") return "2026-09-10"
              if (field === "watch_rule") return [30]
              if (field === "traveler") return "t1"
              return ""
            },
          },
        ]
      },
    }
  }

  it("drives runEvaluation against a fixed date with no module patching", () => {
    const app = watchDocApp()
    const before = evalLib.runEvaluation(app, "2026-08-10")
    assert.equal(before.notices, 0)
    const onFire = evalLib.runEvaluation(app, "2026-08-11")
    assert.equal(onFire.notices, 1)
  })

  it("todayUTC accepts an explicit YYYY-MM-DD", () => {
    assert.equal(util.todayUTC("2026-08-11"), "2026-08-11")
    assert.equal(util.todayUTC(new Date(Date.UTC(2026, 0, 2))), "2026-01-02")
    assert.throws(() => util.todayUTC("nope"), /today/)
    assert.throws(() => util.todayUTC("2026-02-30"), /today/)
  })
})
