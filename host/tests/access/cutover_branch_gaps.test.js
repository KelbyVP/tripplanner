/**
 * Branches the v1.0 cutover left dark on the route, reminder, and entry libs.
 * Each assertion is the contract of the exported function. The production
 * files are not changed to make a branch reachable.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { isProductionPbData } from "../../tools/restore-rehearsal.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()

globalThis.BadRequestError = class BadRequestError extends Error {}
globalThis.ForbiddenError = class ForbiddenError extends Error {}
globalThis.UnauthorizedError = class UnauthorizedError extends Error {}
globalThis.NotFoundError = class NotFoundError extends Error {}

function makeRecord(collection, values) {
  const data = { ...(values || {}) }
  const rec = {
    id: data.id || "",
    collectionName: collection,
    get: (k) => data[k],
    set: (k, v) => {
      data[k] = v
      if (k === "id") rec.id = String(v || "")
    },
    setRandomPassword: () => {
      data.password = "generated"
    },
    collection: () => ({ name: collection }),
    data,
  }
  return rec
}

globalThis.Record = function Record(collection) {
  return makeRecord(collection && collection.name, {})
}

function makeApp(seed) {
  const rows = new Map()
  for (const [collection, list] of Object.entries(seed || {})) {
    rows.set(collection, (list || []).map((v) => makeRecord(collection, v)))
  }
  let nextId = 1
  const saved = []
  const deleted = []
  return {
    rows,
    saved,
    deleted,
    list(collection) {
      return rows.get(collection) || []
    },
    findCollectionByNameOrId(name) {
      return { name, id: name + "Id" }
    },
    findRecordById(collection, id) {
      const found = this.list(collection).find((r) => String(r.id) === String(id))
      if (!found) throw new Error("no " + collection + " " + id)
      return found
    },
    findFirstRecordByFilter(collection, filter, params) {
      const key = Object.keys(params || {})[0]
      const wanted = params ? params[key] : undefined
      const field = String(filter || "").split(" ")[0]
      const found = this.list(collection).find(
        (r) => String(r.get(field)) === String(wanted)
      )
      if (!found) throw new Error("sql: no rows in result set")
      return found
    },
    findRecordsByFilter(collection, filter) {
      const list = this.list(collection)
      const f = String(filter || "")
      if (f.indexOf("owners.id") === 0) {
        const params = arguments[5] || {}
        return list.filter((r) => (r.get("owners") || []).includes(params.u))
      }
      if (f.indexOf("members.id") === 0) {
        const params = arguments[5] || {}
        return list.filter((r) => (r.get("members") || []).includes(params.u))
      }
      return list.slice()
    },
    findAllRecords(name) {
      return this.list(name).slice()
    },
    save(record) {
      if (!record.id) {
        record.id = "new" + nextId++
        if (record.data) record.data.id = record.id
      }
      const name = record.collectionName
      if (!rows.has(name)) rows.set(name, [])
      if (!rows.get(name).includes(record)) rows.get(name).push(record)
      saved.push(record)
    },
    db() {
      return {
        newQuery(sql) {
          const params = {}
          const query = {
            bind(values) {
              Object.assign(params, values || {})
              return query
            },
            execute() {
              if (/UPDATE\s+\{\{invites\}\}/i.test(String(sql))) {
                const row = (rows.get("invites") || []).find(
                  (r) => String(r.id) === String(params.id)
                )
                if (!row || row.get("redeemed")) {
                  return { rowsAffected: () => 0 }
                }
                row.set("redeemed", true)
                row.set("redeemed_on", params.on)
                return { rowsAffected: () => 1 }
              }
              return { rowsAffected: () => 0 }
            },
          }
          return query
        },
      }
    },
    runInTransaction(fn) {
      return fn(this)
    },
    delete(record) {
      deleted.push(record)
      const list = this.list(record.collectionName)
      const at = list.indexOf(record)
      if (at >= 0) list.splice(at, 1)
    },
  }
}

function authUser(id) {
  const record = makeRecord("users", { id })
  record.id = id
  return record
}

function eventFor(app, { auth, body, request } = {}) {
  return {
    app,
    auth: auth === undefined ? null : auth,
    request: request || null,
    requestInfo: () => ({ body: body || {}, headers: {}, query: {} }),
    json(status, payload) {
      return { status, payload }
    },
  }
}

const invite = require(join(root, "host/pb_hooks/routes/invite_lib.js"))
const inviteRoute = require(join(root, "host/pb_hooks/routes/invite_route_lib.js"))
const common = require(join(root, "host/pb_hooks/routes/route_common.js"))
const pull = require(join(root, "host/pb_hooks/routes/sync_pull_route_lib.js"))
const push = require(join(root, "host/pb_hooks/routes/sync_push_route_lib.js"))
const syncLib = require(join(root, "host/pb_hooks/shared/sync_lib.js"))
const intownRoute = require(join(root, "host/pb_hooks/routes/intown_route_lib.js"))
const reminders = require(join(root, "host/pb_hooks/reminders/reminders_lib.js"))
const evalLib = require(join(root, "host/pb_hooks/reminders/reminders_eval_lib.js"))
const evalIo = require(join(root, "host/pb_hooks/reminders_eval_io.js"))
const entry = require(join(root, "host/pb_hooks/entry/entry_rules_lib.js"))

describe("invite decisions the cutover left dark", () => {
  it("treats a non-object body as empty and still mints a home when home is auto (edge)", () => {
    assert.equal(invite.wantsAutoHomeScope(null), false)
    assert.equal(invite.wantsAutoHomeScope("auto"), false)
    assert.equal(invite.wantsAutoHomeScope([]), false)
    assert.equal(
      invite.wantsAutoHomeScope({ auto_home_scope: true, home_scope: "auto" }),
      true
    )
    assert.equal(invite.wantsAutoHomeScope({ home_scope: "auto" }), true)
    assert.equal(
      invite.wantsAutoHomeScope({ home_scope: "auto", auto_home_scope: false }),
      false
    )
  })

  it("drops blank scope ids and ignores grant_editor unless it is true (edge)", () => {
    assert.deepEqual(invite.cleanScopeIds(["scopeA", "", null, "scopeA", 0]), ["scopeA"])
    assert.deepEqual(invite.editorScopesFor(null), [])
    assert.deepEqual(
      invite.editorScopesFor({ editor_scopes: ["scopeA"], grant_editor: false, granted_scopes: ["scopeB"] }),
      ["scopeA"]
    )
    assert.deepEqual(
      invite.editorScopesFor({ grant_editor: true, granted_scopes: ["scopeB"] }),
      ["scopeB"]
    )
  })

  it("rejects editor_scopes that are not a list (error)", () => {
    const errors = invite.decideInvite(
      { email: "ada@example.com", home_scope: "scopeA", editor_scopes: "scopeA" },
      ["scopeA"]
    )
    assert.ok(errors.some((line) => /editor_scopes must be a list/.test(line)))
  })
})

describe("invite route fallbacks", () => {
  it("names a personal scope Personal when the hint is blank or only spaces (edge)", () => {
    const app = makeApp({ scopes: [] })
    const blank = inviteRoute.createPersonalScope(app, "ada", "")
    const spaces = inviteRoute.createPersonalScope(app, "ada", "   ")
    const named = inviteRoute.createPersonalScope(app, "ada", "Ada")
    assert.equal(blank.get("label"), "Personal")
    assert.equal(spaces.get("label"), "Personal")
    assert.equal(named.get("label"), "Ada")
  })

  it("mints the home label from the email and adds a new editor (expected)", () => {
    const app = makeApp({
      scopes: [{ id: "scopeA", owners: ["kelby"], editors: ["kelby"], members: ["kelby"] }],
      users: [],
      invites: [],
    })
    const out = inviteRoute.postInvite(eventFor(app, {
      auth: authUser("kelby"),
      body: {
        email: "ada@example.com",
        auto_home_scope: true,
        home_scope: "auto",
        editor_scopes: ["scopeA"],
      },
    }))
    assert.equal(out.status, 200)
    const personal = app.list("scopes").find((r) => r.get("label") === "ada")
    assert.ok(personal, "the local part of the email is the home label")
    const scopeA = app.findRecordById("scopes", "scopeA")
    assert.ok((scopeA.get("members") || []).includes(out.payload.user))
    assert.ok((scopeA.get("editors") || []).includes(out.payload.user))
  })

  it("rolls back when newAuthToken returns empty, and keeps empty token when mock omits newAuthToken (edge)", () => {
    const failUser = makeRecord("users", { id: "ada", email: "ada@example.com" })
    failUser.newAuthToken = () => ""
    const failInvite = makeRecord("invites", {
      id: "inv1",
      code: "acorn-amber-brick-cedar",
      user: "ada",
      home_scope: "scopeA",
      redeemed: false,
    })
    const failApp = makeApp({})
    failApp.rows.set("users", [failUser])
    failApp.rows.set("invites", [failInvite])
    failApp.rows.set("devices", [])
    assert.throws(
      () =>
        inviteRoute.postRegister(
          eventFor(failApp, { body: { code: "acorn-amber-brick-cedar" } })
        ),
      /auth token/
    )
    assert.equal(failInvite.get("redeemed"), false)

    const mockUser = makeRecord("users", { id: "ada", email: "ada@example.com" })
    const okInvite = makeRecord("invites", {
      id: "inv2",
      code: "acorn-amber-brick-cedar",
      user: "ada",
      home_scope: "scopeA",
      redeemed: false,
    })
    const okApp = makeApp({})
    okApp.rows.set("users", [mockUser])
    okApp.rows.set("invites", [okInvite])
    okApp.rows.set("devices", [])
    const out = inviteRoute.postRegister(
      eventFor(okApp, { body: { code: "acorn-amber-brick-cedar" } })
    )
    assert.equal(out.status, 200)
    assert.equal(out.payload.token, "")
    assert.equal(out.payload.user, "ada")
    assert.equal(okInvite.get("redeemed"), true)
  })
})

describe("device header and revocation", () => {
  it("reads X-TP-Device from the request when the info bag has no header (edge)", () => {
    assert.equal(common.deviceHeaderOf(null), "")
    assert.equal(common.deviceHeaderOf({}), "")
    assert.equal(
      common.deviceHeaderOf({ requestInfo: () => ({}) }),
      ""
    )
    assert.equal(
      common.deviceHeaderOf({ requestInfo: () => ({ headers: {} }), request: {} }),
      ""
    )
    assert.equal(
      common.deviceHeaderOf({
        requestInfo: () => ({ headers: {} }),
        request: { header: { get: "nope" } },
      }),
      ""
    )
    assert.equal(
      common.deviceHeaderOf({
        requestInfo: () => ({ headers: {} }),
        request: { header: { get: () => " dev-9 " } },
      }),
      "dev-9"
    )
  })

  it("treats a missing device, a lookup miss, and a revocation as three different answers (edge)", () => {
    assert.equal(common.revokedOnOf(null), "")
    assert.equal(common.revokedOnOf({}), "")
    assert.equal(common.revokedOnOf({ get: () => "" }), "")
    assert.equal(common.revokedOnOf({ get: () => "2026-01-01" }), "2026-01-01")

    const missing = makeApp({ devices: [] })
    assert.equal(common.assertActiveDevice(missing, "kelby", "dev-missing"), null)
    const empty = makeApp({})
    empty.findRecordById = () => null
    assert.equal(common.assertActiveDevice(empty, "kelby", "dev-empty"), null)

    const revoked = makeApp({
      devices: [{ id: "dev1", user: "kelby", revoked_on: "2026-01-01" }],
    })
    assert.throws(
      () => common.assertActiveDevice(revoked, "kelby", "dev1"),
      (err) => err instanceof globalThis.ForbiddenError && /revoked/.test(err.message)
    )
  })
})

describe("sync pull pages and tombstones", () => {
  function pullApp(tables) {
    const app = makeApp({})
    app.findRecordsByFilter = (collection) => (tables[collection] || []).slice()
    return app
  }

  it("pages member scopes and drops a repeated row id (edge)", () => {
    const app = pullApp({
      scopes: [
        makeRecord("scopes", { id: "", members: ["ada"] }),
        makeRecord("scopes", { id: "s1", members: ["ada"] }),
        makeRecord("scopes", { id: "s1", members: ["ada"] }),
      ],
      not_synced: [
        makeRecord("not_synced", { id: "", scope: "s1" }),
        makeRecord("not_synced", { id: "row1", scope: "s1" }),
        makeRecord("not_synced", { id: "row1", scope: "s1" }),
      ],
    })
    const line = pull.pullCollection(app, "ada", "not_synced", null, [])
    assert.equal(line.collection, "not_synced")
    assert.deepEqual(line.rows, [])
    assert.deepEqual(pull.memberScopeIds(app, "ada"), ["s1"])
  })

  it("ignores a tombstone log the caller cannot read (edge)", () => {
    const thrown = pullApp({})
    thrown.findRecordsByFilter = (collection) => {
      if (collection === "sync_log") throw new Error("sync_log down")
      return []
    }
    const failed = pull.pullCollection(thrown, "ada", "not_synced", ["scopeA"])
    assert.deepEqual(failed.rows, [])
    assert.equal(failed.deleted, undefined)

    function log(detail) {
      return makeRecord("sync_log", { id: "log-" + detail.length, scope: "scopeA", detail })
    }
    const logs = [
      log(""),
      log("not-json"),
      log("{"),
      log('{"op":"update","collection":"ghost","uuid":"u1"}'),
      log('{"op":"delete"}'),
      log('{"op":"delete","collection":"ghost"}'),
      log('{"op":"delete","uuid":"u1"}'),
      log('{"op":"delete","collection":"ghost","uuid":"u1"}'),
    ]
    const app = pullApp({ sync_log: logs })
    const line = pull.pullCollection(app, "ada", "not_synced", ["scopeA"], null)
    assert.deepEqual(line.rows, [])
    assert.equal(line.deleted, undefined)
  })
})

describe("sync push create, delete, and conflict author", () => {
  function scopeApp() {
    return makeApp({
      scopes: [{
        id: "scopeA",
        members: ["kelby"],
        editors: ["kelby"],
        owners: ["kelby"],
      }],
      packing_plans: [],
      conflicts: [],
      sync_log: [],
      devices: [],
    })
  }

  it("refuses a create with no scope and a create the caller may not write (error)", () => {
    const app = scopeApp()
    const noScope = push.pushOne(app, "kelby", "packing_plans", {
      uuid: "new-1",
      base_rev: 0,
      changed: { notes: { value: "x" } },
    })
    assert.deepEqual(noScope, { uuid: "new-1", outcome: "missing" })

    const textScope = push.pushOne(app, "kelby", "packing_plans", {
      uuid: "new-2",
      base_rev: 0,
      changed: { scope: "scopeA" },
    })
    assert.equal(textScope.outcome, "missing")

    const forbidden = push.pushOne(app, "pat", "packing_plans", {
      uuid: "new-3",
      base_rev: 0,
      changed: { scope: { value: "scopeA" }, notes: { value: "x" } },
    })
    assert.equal(forbidden.outcome, "forbidden")
    assert.equal(app.list("packing_plans").length, 0)
  })

  it("skips server-owned fields and falls back to the client id when the row has none (expected)", () => {
    const app = scopeApp()
    const orig = app.save.bind(app)
    app.save = (record) => {
      orig(record)
      if (record.collectionName === "packing_plans") record.id = ""
    }
    const out = push.pushOne(app, "kelby", "packing_plans", {
      uuid: "client-plan",
      base_rev: 0,
      changed: {
        scope: { value: "scopeA" },
        id: { value: "nope" },
        rev: { value: 9 },
        contested_fields: { value: ["notes"] },
        created_by: { value: "pat" },
        notes: "",
        status: { value: "active" },
      },
    })
    assert.equal(out.outcome, syncLib.SEQUENTIAL)
    assert.equal(out.uuid, "client-plan")
    assert.deepEqual(out.applied.sort(), ["notes", "scope", "status"])
    assert.equal(out.rev, 1)
  })

  it("writes a delete tombstone only when the log collection and the device both exist (edge)", () => {
    function planApp() {
      const app = scopeApp()
      app.rows.set("packing_plans", [
        makeRecord("packing_plans", {
          id: "plan1",
          scope: "scopeA",
          rev: 4,
          created_by: "kelby",
          notes: "packing",
        }),
      ])
      return app
    }
    const envelope = { uuid: "plan1", base_rev: 4, deleted: true }

    const thrown = planApp()
    thrown.findCollectionByNameOrId = (name) => {
      if (name === "sync_log") throw new Error("no sync_log")
      return { name, id: name + "Id" }
    }
    assert.equal(push.pushOne(thrown, "kelby", "packing_plans", envelope).outcome, syncLib.DELETE)
    assert.equal(thrown.saved.filter((r) => r.collectionName === "sync_log").length, 0)

    const absent = planApp()
    absent.findCollectionByNameOrId = (name) => {
      if (name === "sync_log") return null
      return { name, id: name + "Id" }
    }
    assert.equal(push.pushOne(absent, "kelby", "packing_plans", envelope).outcome, syncLib.DELETE)
    assert.equal(absent.saved.filter((r) => r.collectionName === "sync_log").length, 0)

    const held = planApp()
    held.rows.set("devices", [
      makeRecord("devices", { id: "dev1", user: "kelby", revoked_on: "" }),
    ])
    const out = push.pushOne(held, "kelby", "packing_plans", {
      ...envelope,
      device_id: "dev1",
    })
    assert.equal(out.outcome, syncLib.DELETE)
    const tomb = held.saved.find((r) => r.collectionName === "sync_log")
    assert.ok(tomb)
    assert.equal(tomb.get("device"), "dev1")
    const detail = JSON.parse(tomb.get("detail"))
    assert.equal(detail.op, "delete")
    assert.equal(detail.uuid, "plan1")
  })

  it("leaves created_by empty when a conflict has no writer and no version author (edge)", () => {
    const app = scopeApp()
    const record = makeRecord("packing_plans", { id: "plan1", scope: "scopeA" })
    push.writeConflicts(
      app,
      "packing_plans",
      record,
      { conflicts: ["notes"], versions: [] },
      ""
    )
    const row = app.list("conflicts")[0]
    assert.ok(row)
    assert.equal(row.get("created_by"), "")
    assert.equal(row.get("field"), "notes")
    assert.deepEqual(row.get("versions"), [])
  })
})

describe("in-town commit kind and clock fallbacks", () => {
  it("plans stops whose kind, title, and clock each take the fallback the happy path skips (edge)", () => {
    const app = makeApp({
      scopes: [{
        id: "trip1",
        owners: ["alice"],
        editors: ["alice"],
        members: ["alice"],
      }],
      days: [
        { id: "dayOther", scope: "other", date: "2026-08-11" },
        { id: "dayBlank", scope: "trip1", date: null },
        { id: "dayC", scope: "trip1", date: "2026-08-12" },
        { id: "dayB", scope: "trip1", date: "2026-08-12" },
        { id: "dayA", scope: "trip1", date: "2026-08-11" },
      ],
      intown_windows: [{
        id: "win1",
        scope: "trip1",
        day_ids: ["dayB", "dayA"],
      }],
      intown_options: [
        { id: "opt_show", scope: "trip1", kind: "show", title: "Show", tags: [] },
        { id: "opt_dinner_tag", scope: "trip1", kind: "dining", title: "Supper", tags: ["dinner"] },
        { id: "opt_dinner_clock", scope: "trip1", kind: "dining", title: "Late", tags: ["lunch", "dinner"] },
        { id: "opt_wrong", scope: "other", option_id: "pack-1", title: "Wrong", kind: "excursion" },
        { id: "opt_pack", scope: "trip1", option_id: "pack-1", title: "By pack", kind: "transit" },
      ],
      intown_itineraries: [],
      occasions: [],
      activities: [],
    })
    const out = intownRoute.postCommit(eventFor(app, {
      auth: authUser("alice"),
      body: {
        window: "win1",
        days: [
          null,
          {
            date: "2026-08-11",
            stops: [
              null,
              { kind: "excursion", title: "Walk", start: " 09:00 ", end: "10:00" },
              { kind: "nope", slot: "pool", title: "Pool", startMin: 65, endMin: 70 },
              { optionId: "opt_show", startMin: 0, endMin: 30 },
              { optionId: "opt_dinner_tag", startMin: 100, endMin: 160 },
              { optionId: "opt_dinner_clock", startMin: 1020, endMin: 1080 },
              { optionId: "pack-1" },
              { title: "   ", startMin: 600, endMin: 610 },
              { kind: "lunch", startMin: 610, endMin: 600 },
            ],
          },
        ],
      },
    }))
    assert.equal(out.payload.ok, true)
    const occasions = app.list("occasions").map((r) => ({
      kind: r.get("kind"),
      label: r.get("label"),
      start: r.get("start") || "",
      end: r.get("end") || "",
    }))
    assert.deepEqual(occasions, [
      { kind: "excursion", label: "In Town Activity", start: "", end: "" },
      { kind: "excursion", label: "Walk", start: "09:00", end: "10:00" },
      { kind: "pool", label: "Pool", start: "01:05", end: "01:10" },
      { kind: "show", label: "Show", start: "00:00", end: "00:30" },
      { kind: "dinner", label: "Supper", start: "01:40", end: "02:40" },
      { kind: "dinner", label: "Late", start: "17:00", end: "18:00" },
      { kind: "transit", label: "By pack", start: "", end: "" },
      { kind: "excursion", label: "In Town Activity", start: "10:00", end: "10:10" },
      { kind: "lunch", label: "In Town Activity", start: "10:10", end: "10:00" },
    ])
  })
})

describe("reminder and entry fallbacks", () => {
  it("skips a past trip and a trip that is not a record (edge)", () => {
    assert.equal(reminders.isPastTrip(null, "2026-12-01"), false)
    assert.equal(reminders.isPastTrip("trip", "2026-12-01"), false)
    assert.equal(reminders.isPastTrip({ end: "2020-01-01" }, ""), false)
    assert.equal(reminders.isPastTrip({ end: "2020-01-01" }, "not-a-date"), false)
    assert.equal(
      reminders.isPastTrip({ start: "2020-01-02" }, "2026-12-01"),
      true
    )
    assert.equal(
      reminders.isPastTrip({ end: "nope", start: "2020-01-02" }, "2026-12-01"),
      true
    )
    assert.equal(
      reminders.isPastTrip({ end: "nope", start: "also-nope" }, "2026-12-01"),
      false
    )
    const notices = reminders.evaluate({
      today: "2026-12-01",
      documents: [],
      trips: [null, { id: "old", end: "2020-01-01", start: "2020-01-01", prompts: [{ deadline: "2020-01-01" }] }],
    })
    assert.deepEqual(notices, [])
  })

  it("names a scope move task_scope_mismatch when the concern matches no policy (edge)", () => {
    const plan = evalLib.planTaskUpsert(
      { state: "due", scope_id: "scopeA" },
      { concern_key: "zzzz-no-policy", scope_id: "scopeB" }
    )
    assert.equal(plan.action, "delete_then_create")
    assert.equal(plan.reason, "task_scope_mismatch")
  })

  it("reports a trip whose prompts cannot be built and keeps evaluating (error)", () => {
    const lines = []
    const orig = console.log
    console.log = (...args) => {
      lines.push(args.join(" "))
    }
    try {
      const app = makeApp({
        documents: [],
        travelers: [],
        trips: [{ id: "", start: "2026-12-20", end: "2026-12-22" }],
        days: [],
        scopes: [],
        cash_plans: [],
        tasks: [],
      })
      const result = evalIo.runEvaluation(app, "2026-12-01")
      assert.equal(result.notices, 0)
      assert.equal(result.written, 0)
      assert.ok(lines.some((line) => /trip evaluation failed/.test(line)))
    } finally {
      console.log = orig
    }
  })

  it("slugs an unmapped country, skips a repeated fold, and suffixes a collision (edge)", () => {
    const prompts = entry.buildEntryPrompts(
      { id: "trip-gap", scope_id: "scopeTrip", start: "2026-09-26", end: "2026-10-12" },
      [
        { id: "d1", date: "2026-10-04", country: "Atlantis" },
        { id: "d2", date: "2026-10-05", country: "atlantis" },
        { id: "d3", date: "2026-10-06", country: "@@@" },
        { id: "d4", date: "2026-10-07", country: "Foo Bar" },
        { id: "d5", date: "2026-10-08", country: "foo_bar" },
      ],
      [{ id: "trav1", user: "user1", scope_id: "scopeTrip", nationality: "US" }],
      [],
      undefined,
      { allowUnmapped: true }
    )
    const keys = prompts.map((p) => p.concern_key)
    const unmapped = keys.filter((k) => k.indexOf(":unmapped_") >= 0)
    assert.equal(unmapped.filter((k) => k.indexOf("unmapped_atlantis") >= 0).length, 1)
    assert.ok(unmapped.some((k) => k.indexOf("unmapped_country:") >= 0 || k.indexOf("unmapped_country_") >= 0))
    assert.ok(unmapped.some((k) => k.indexOf("unmapped_foo_bar:") >= 0))
    assert.ok(unmapped.some((k) => k.indexOf("unmapped_foo_bar_2") >= 0))
  })
})

describe("rehearsal path check on a non-Windows working directory", () => {
  it("still refuses a relative pb_data when the process cwd is not a drive path (edge)", () => {
    assert.equal(isProductionPbData("pb_data", { cwd: "/not/a/drive" }), false)
    assert.equal(
      isProductionPbData("Z:/Dad/Coding/TripPlanner/pb/pb_data", { cwd: "/not/a/drive" }),
      true
    )
  })
})
