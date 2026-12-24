/**
 * The four Phase 1 routes (TDD steps 1.7, 1.8, 1.14, 1.17).
 *
 * A fake app, not a live server: these bodies are reads, writes and status
 * codes over pure decisions, and the decisions have their own suites
 * (invite_lib, sync_lib, reference_lib, license_lib). What is proved here is
 * the wiring - that the ownership check runs BEFORE anything is created, that
 * register touches no membership at all, that a push checks membership itself
 * because a route has no request hook to do it, and that the reference route
 * reads the subject's scope before it answers with a fact.
 */
import { describe, it, before, after } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const routes = require(join(root, "host/pb_hooks/routes/routes_lib.js"))
const inviteLib = require(join(root, "host/pb_hooks/routes/invite_lib.js"))
const syncLib = require(join(root, "host/pb_hooks/shared/sync_lib.js"))
const syncedPack = require(join(root, "host/pb_hooks/synced_collections_pack.js"))

/** A record stand-in: a values bag with the PocketBase getters. */
function makeRecord(collection, values) {
  const data = { ...values }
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

/** A PocketBase app stand-in holding rows in memory. */
function makeApp(seed, options) {
  const opts = options || {}
  const rows = new Map()
  for (const [collection, list] of Object.entries(seed || {})) {
    rows.set(collection, list.map((v) => makeRecord(collection, v)))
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
      // The live collection answers its own field list; the stand-in derives
      // one from the rows it was seeded with, minus `id`, which the live
      // FieldsList does not declare either. Same code path as production:
      // fields[i].name, not a parallel fieldNames array.
      const seen = {}
      const fields = []
      for (const r of this.list(name)) {
        for (const k of Object.keys(r.data || {})) {
          if (k === "id" || seen[k]) continue
          seen[k] = true
          fields.push({ name: k })
        }
      }
      return { name, id: name + "Id", fields }
    },
    findRecordById(collection, id) {
      const found = this.list(collection).find((r) => String(r.id) === String(id))
      if (!found) throw new Error("no " + collection + " " + id)
      return found
    },
    findFirstRecordByFilter(collection, filter, params) {
      const key = Object.keys(params || {})[0]
      const wanted = params[key]
      const field = filter.split(" ")[0]
      const found = this.list(collection).find(
        (r) => String(r.get(field)) === String(wanted)
      )
      if (!found) throw new Error("sql: no rows in result set")
      // Simulates two redeemers that both read the invite before either
      // commits: every lookup answers the same pre-redemption snapshot.
      if (opts.staleInvites && collection === "invites") {
        return makeRecord("invites", { ...found.data, redeemed: false })
      }
      return found
    },
    findRecordsByFilter(collection, filter, sort, limit, offset, params) {
      const list = this.list(collection)
      const f = String(filter || "").trim()
      let matched
      if (f === "") {
        matched = list.slice()
      } else if (f.indexOf("owners.id ?=") === 0) {
        matched = list.filter((r) => (r.get("owners") || []).includes(params.u))
      } else if (f.indexOf("members.id ?=") === 0) {
        matched = list.filter((r) => (r.get("members") || []).includes(params.u))
      } else if (f.indexOf("scope = {:") === 0) {
        const wanted = new Set(Object.values(params || {}).map(String))
        matched = list.filter((r) => wanted.has(String(r.get("scope"))))
      } else {
        const field = f.split(" ")[0]
        matched = list.filter((r) => String(r.get(field)) === String(params.r))
      }
      const start = Number(offset) > 0 ? Number(offset) : 0
      const end = Number(limit) > 0 ? start + Number(limit) : matched.length
      return matched.slice(start, end)
    },
    save(record) {
      if (!record.id) {
        record.id = "new" + nextId++
        record.data.id = record.id
      }
      const name = record.collectionName
      if (!rows.has(name)) rows.set(name, [])
      const list = rows.get(name)
      const at = list.findIndex((r) => String(r.id) === String(record.id))
      if (at >= 0) list[at] = record
      else list.push(record)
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

/** A route event stand-in. `json` records what the route answered. */
function makeEvent(app, { auth, body, query, headers } = {}) {
  const answered = []
  return {
    app,
    auth: auth === undefined ? null : auth,
    answered,
    requestInfo: () => ({ body: body || {}, query: query || {}, headers: headers || {} }),
    json(status, payload) {
      answered.push({ status, payload })
      return { status, payload }
    },
  }
}

function authUser(id) {
  const record = makeRecord("users", { id })
  record.id = id
  return record
}

/** The PocketBase error globals the route bodies throw. */
const savedGlobals = {}
before(() => {
  for (const name of ["BadRequestError", "ForbiddenError", "Record"]) {
    savedGlobals[name] = globalThis[name]
  }
  globalThis.BadRequestError = class BadRequestError extends Error {}
  globalThis.ForbiddenError = class ForbiddenError extends Error {}
  globalThis.Record = function Record(collection) {
    return makeRecord(collection.name, {})
  }
})
after(() => {
  for (const name of Object.keys(savedGlobals)) {
    globalThis[name] = savedGlobals[name]
  }
})

function seedForInvite() {
  return makeApp({
    scopes: [
      { id: "scopeA", owners: ["kelby"], members: ["kelby"] },
      { id: "scopeB", owners: ["kelby"], members: ["kelby"] },
      { id: "scopeC", owners: ["someoneElse"], members: [] },
    ],
    users: [{ id: "kelby", email: "kelby@test" }],
    invites: [],
    devices: [],
  })
}

describe("POST /api/tp/invite", () => {
  it("mints a code, creates the user and grants membership (expected)", () => {
    const app = seedForInvite()
    const e = makeEvent(app, {
      auth: authUser("kelby"),
      body: { email: "jill@test", home_scope: "scopeA", granted_scopes: ["scopeB"] },
    })
    const out = routes.postInvite(e)
    assert.equal(out.status, 200)
    assert.equal(out.payload.home_scope, "scopeA")
    assert.equal(out.payload.code.split("-").length, inviteLib.CODE_WORDS)

    const invitee = app.list("users").find((r) => r.get("email") === "jill@test")
    assert.ok(invitee, "the route creates the user it invites")
    // Membership is granted at MINT, on the scopes record, the ordinary way
    // (contract 7.5). Both named scopes, not only the home one.
    assert.deepEqual(app.findRecordById("scopes", "scopeA").get("members"), [
      "kelby",
      invitee.id,
    ])
    assert.deepEqual(app.findRecordById("scopes", "scopeB").get("members"), [
      "kelby",
      invitee.id,
    ])
    const invite = app.list("invites")[0]
    assert.equal(invite.get("redeemed"), false)
    assert.equal(invite.get("created_by"), "kelby")
  })

  it("creates nothing at all when one named scope is not the caller's (error)", () => {
    const app = seedForInvite()
    const e = makeEvent(app, {
      auth: authUser("kelby"),
      body: { email: "jill@test", home_scope: "scopeA", granted_scopes: ["scopeC"] },
    })
    assert.throws(() => routes.postInvite(e), /does not own scope scopeC/)
    // The transactional promise of 6.4.14: no user, no membership, no invite.
    assert.equal(app.list("users").length, 1)
    assert.equal(app.list("invites").length, 0)
    assert.deepEqual(app.findRecordById("scopes", "scopeA").get("members"), ["kelby"])
  })

  it("refuses an anonymous and a superuser caller (error)", () => {
    const app = seedForInvite()
    assert.throws(
      () => routes.postInvite(makeEvent(app, { body: {} })),
      /authentication required/
    )
    const superuser = makeRecord("_superusers", { id: "su" })
    superuser.id = "su"
    assert.throws(
      () => routes.postInvite(makeEvent(app, { auth: superuser, body: {} })),
      /authentication required/
    )
  })

  it("reuses an existing user rather than making a second one (edge)", () => {
    const app = seedForInvite()
    const e = makeEvent(app, {
      auth: authUser("kelby"),
      body: { email: "kelby@test", home_scope: "scopeA" },
    })
    routes.postInvite(e)
    assert.equal(app.list("users").length, 1)
    // Already a member, so the set is left exactly as it was.
    assert.deepEqual(app.findRecordById("scopes", "scopeA").get("members"), ["kelby"])
  })

  it("refuses to bind an invite to another user's existing email (error)", () => {
    const app = seedForInvite()
    app.rows.get("users").push(makeRecord("users", { id: "jill", email: "jill@test" }))
    const e = makeEvent(app, {
      auth: authUser("kelby"),
      body: { email: "jill@test", home_scope: "scopeA" },
    })
    assert.throws(() => routes.postInvite(e), /already belongs to another user/)
    assert.equal(app.list("invites").length, 0)
    assert.deepEqual(app.findRecordById("scopes", "scopeA").get("members"), ["kelby"])
  })

  it("gives up rather than reuse a taken code (boundary)", () => {
    const app = seedForInvite()
    // Every draw returns the same four words, and one invite already holds that
    // code, so eight attempts collide.
    app.rows.get("invites").push(
      makeRecord("invites", { id: "i0", code: "acorn-acorn-acorn-acorn" })
    )
    assert.throws(
      () => routes.mintUniqueCode(app, () => 0),
      /eight codes in a row were already taken/
    )
    // And it does find a free one when the draw moves.
    let n = 0
    assert.equal(routes.mintUniqueCode(app, () => n++), "acorn-amber-anchor-apple")
  })
})

describe("POST /api/tp/register", () => {
  function seedForRegister(redeemed) {
    return makeApp({
      invites: [
        {
          id: "inv1",
          code: "acorn-amber-brick-cedar",
          user: "jill",
          home_scope: "scopeA",
          redeemed: !!redeemed,
        },
      ],
      scopes: [{ id: "scopeA", owners: ["kelby"], members: ["kelby", "jill"] }],
      devices: [],
    })
  }

  it("creates the devices row and stamps the invite (expected)", () => {
    const app = seedForRegister(false)
    const e = makeEvent(app, {
      body: { code: "  ACORN-AMBER-BRICK-CEDAR ", label: "Jill phone", platform: "android" },
    })
    const out = routes.postRegister(e)
    assert.equal(out.status, 200)
    const device = app.list("devices")[0]
    assert.equal(device.get("user"), "jill")
    assert.equal(device.get("scope"), "scopeA")
    assert.equal(device.get("platform"), "android")
    assert.equal(app.findRecordById("invites", "inv1").get("redeemed"), true)
    assert.ok(app.findRecordById("invites", "inv1").get("redeemed_on"))
  })

  it("needs no token at all, which is why T7 has no createRule (expected)", () => {
    const app = seedForRegister(false)
    const e = makeEvent(app, { body: { code: "acorn-amber-brick-cedar" } })
    assert.equal(e.auth, null)
    assert.equal(routes.postRegister(e).status, 200)
  })

  it("changes no scope membership (expected)", () => {
    const app = seedForRegister(false)
    const before = app.findRecordById("scopes", "scopeA").get("members").slice()
    routes.postRegister(makeEvent(app, { body: { code: "acorn-amber-brick-cedar" } }))
    // Contract 7.5: a redeemed invite never changes scope membership. Two paths
    // to membership would be two places to audit.
    assert.deepEqual(app.findRecordById("scopes", "scopeA").get("members"), before)
  })

  it("refuses a second redemption and creates no device (error)", () => {
    const app = seedForRegister(true)
    assert.throws(
      () => routes.postRegister(makeEvent(app, { body: { code: "acorn-amber-brick-cedar" } })),
      /already been redeemed/
    )
    assert.equal(app.list("devices").length, 0)
  })

  it("honours a code once when two redeemers read it unredeemed together (edge)", () => {
    const app = makeApp(
      {
        invites: [
          {
            id: "inv1",
            code: "acorn-amber-brick-cedar",
            user: "jill",
            home_scope: "scopeA",
            redeemed: false,
          },
        ],
        devices: [],
      },
      { staleInvites: true }
    )
    const first = routes.postRegister(
      makeEvent(app, { body: { code: "acorn-amber-brick-cedar" } })
    )
    assert.equal(first.status, 200)
    assert.throws(
      () => routes.postRegister(makeEvent(app, { body: { code: "acorn-amber-brick-cedar" } })),
      /already been redeemed/
    )
    assert.equal(app.list("devices").length, 1, "one code, one device")
  })

  it("refuses a missing and an unknown code (error)", () => {
    const app = seedForRegister(false)
    assert.throws(
      () => routes.postRegister(makeEvent(app, { body: {} })),
      /code is required/
    )
    assert.throws(
      () => routes.postRegister(makeEvent(app, { body: { code: "no-such-code-here" } })),
      /no invite carries that code/
    )
    assert.equal(app.list("devices").length, 0)
  })
})

describe("POST /api/tp/sync/push", () => {
  function seedForPush(rev, values, standing) {
    const was = standing || {}
    return makeApp({
      scopes: [
        {
          id: "scopeA",
          members: ["kelby", "jill"],
          editors: ["kelby", "jill"],
          owners: ["kelby"],
        },
      ],
      packing_plans: [
        {
          id: "plan1",
          scope: "scopeA",
          rev: rev,
          notes: values.notes,
          status: values.status,
          contested_fields: was.contested_fields,
        },
      ],
      conflicts: was.conflicts || [],
    })
  }

  it("applies a sequential push (expected)", () => {
    const app = seedForPush(4, { notes: "packing" })
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("kelby"),
        body: {
          collection: "packing_plans",
          rows: [
            {
              uuid: "plan1",
              user_id: "kelby",
              base_rev: 4,
              changed: { notes: { base: "packing", value: "ready to pack" } },
            },
          ],
        },
      })
    )
    assert.equal(out.payload.results[0].outcome, syncLib.SEQUENTIAL)
    assert.equal(app.findRecordById("packing_plans", "plan1").get("notes"), "ready to pack")
    assert.equal(app.list("conflicts").length, 0)
  })

  it("writes one conflict row per contested field and no participants (expected)", () => {
    const app = seedForPush(9, { notes: "packing", status: "active" })
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("jill"),
        body: {
          collection: "packing_plans",
          rows: [
            {
              uuid: "plan1",
              user_id: "jill",
              updated_at: "t",
              base_rev: 4,
              changed: {
                notes: { base: "draft old", value: "draft mine" },
                status: { base: "active", value: "active" },
              },
            },
          ],
        },
      })
    )
    assert.deepEqual(out.payload.results[0].contested, ["notes"])
    const conflicts = app.list("conflicts")
    assert.equal(conflicts.length, 1)
    assert.equal(conflicts[0].get("field"), "notes")
    assert.equal(conflicts[0].get("entity_ref"), "packing_plans/plan1")
    // participants is NOT set here: assertConflictParticipants owns it, and two
    // authors of one field is the drift the AFTER_WRITE table exists to stop.
    assert.equal(conflicts[0].get("participants"), undefined)
    assert.deepEqual(
      app.findRecordById("packing_plans", "plan1").get("contested_fields"),
      ["notes"]
    )
    // The server keeps its value while the field is contested.
    assert.equal(app.findRecordById("packing_plans", "plan1").get("notes"), "packing")
  })

  it("deletes only on a rev the writer saw (expected)", () => {
    const app = seedForPush(4, { notes: "packing" })
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("kelby"),
        body: {
          collection: "packing_plans",
          rows: [{ uuid: "plan1", user_id: "kelby", base_rev: 4, deleted: true }],
        },
      })
    )
    assert.equal(out.payload.results[0].outcome, syncLib.DELETE)
    assert.equal(app.deleted.length, 1)
  })

  it("refuses a row in a scope the caller is not in (error)", () => {
    const app = seedForPush(4, { notes: "packing" })
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("stranger"),
        body: { collection: "packing_plans", rows: [{ uuid: "plan1", base_rev: 4, changed: {} }] },
      })
    )
    // A route has no request hook behind it, so it asks the membership question
    // itself. The model kernel would have stamped the save without ever asking.
    assert.equal(out.payload.results[0].outcome, "forbidden")
    assert.equal(app.saved.length, 0)
  })

  it("reports a row that is not there rather than creating one (edge)", () => {
    const app = seedForPush(4, { notes: "packing" })
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("kelby"),
        body: { collection: "packing_plans", rows: [{ uuid: "gone" }] },
      })
    )
    assert.equal(out.payload.results[0].outcome, "missing")
  })

  it("refuses an anonymous caller and a body with no collection (error)", () => {
    const app = seedForPush(4, { notes: "packing" })
    assert.throws(
      () => routes.postSyncPush(makeEvent(app, { body: {} })),
      /authentication required/
    )
    assert.throws(
      () => routes.postSyncPush(makeEvent(app, { auth: authUser("kelby"), body: {} })),
      /collection is required/
    )
  })

  it("answers an empty rows list with an empty result list (boundary)", () => {
    const app = seedForPush(4, { notes: "packing" })
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("kelby"),
        body: { collection: "packing_plans", rows: "not a list" },
      })
    )
    assert.deepEqual(out.payload.results, [])
  })

  /**
   * D-3. The merge shipped without its resolution half: `contested_fields` was
   * unioned and never cleared and no code path ever wrote `conflicts.resolution`,
   * so one conflict flagged a row for the life of the trip and every screen
   * painting the flag painted a warning nobody could dismiss.
   *
   * 6.9 pass 1 owns the rule the route now applies: a write with knowledge is a
   * PROPOSAL, and the contest ends on agreement of all participants or on a
   * scope owner's override. `kelby` owns scopeA here and `jill` does not.
   */
  function openConflict(field, by, value) {
    return {
      id: "c_" + field,
      scope: "scopeA",
      created_by: by,
      entity_ref: "packing_plans/plan1",
      field: field,
      versions: [{ field: field, by: by, at: "t1", value: value }],
      resolution: "",
    }
  }

  function pushOne(app, who, row) {
    return routes.postSyncPush(
      makeEvent(app, {
        auth: authUser(who),
        body: { collection: "packing_plans", rows: [row] },
      })
    )
  }

  it("the contester agreeing with the server value clears the flag (expected)", () => {
    const app = seedForPush(4, { notes: "packing", status: "active" }, {
      contested_fields: ["notes", "status"],
      conflicts: [
        openConflict("notes", "jill", "draft mine"),
        openConflict("status", "jill", "active mine"),
      ],
    })
    const out = pushOne(app, "jill", {
      uuid: "plan1",
      user_id: "jill",
      updated_at: "t2",
      base_rev: 4,
      changed: { notes: { base: "packing", value: "packing" } },
    })
    assert.deepEqual(out.payload.results[0].proposed, ["__deleted", "notes"])
    assert.deepEqual(out.payload.results[0].settled, ["__deleted", "notes"])
    // The field jill answered is no longer contested; the one she never touched is.
    assert.deepEqual(
      app.findRecordById("packing_plans", "plan1").get("contested_fields"),
      ["status"]
    )
    // The fake app runs no model hook, so `rev` is still the one the route read.
    assert.equal(
      app.findRecordById("conflicts", "c_notes").get("resolution"),
      "settled by jill at rev 4"
    )
    assert.equal(app.findRecordById("conflicts", "c_status").get("resolution"), "")
    // Her standing version is replaced, not appended to.
    assert.deepEqual(app.findRecordById("conflicts", "c_notes").get("versions"), [
      { field: "notes", by: "jill", at: "t2", value: "packing" },
    ])
  })

  it("the token signs the proposal, never the claimed user_id (expected)", () => {
    const app = seedForPush(4, { notes: "packing" }, {
      contested_fields: ["notes"],
      conflicts: [openConflict("notes", "jill", "draft mine")],
    })
    const out = pushOne(app, "jill", {
      uuid: "plan1",
      user_id: "someone_else",
      updated_at: "t2",
      base_rev: 4,
      changed: { notes: { base: "packing", value: "ready to pack" } },
    })
    // A claimed author would otherwise add a participant nobody authenticated,
    // and sign a settlement in that name.
    assert.deepEqual(out.payload.results[0].settled, ["__deleted", "notes"])
    const row = app.findRecordById("conflicts", "c_notes")
    assert.equal(row.get("versions").length, 1)
    assert.equal(row.get("versions")[0].by, "jill")
    assert.equal(row.get("resolution"), "settled by jill at rev 4")
  })

  it("a non-owner leaves another participant's disagreement standing (expected)", () => {
    const app = seedForPush(4, { notes: "packing" }, {
      contested_fields: ["notes"],
      conflicts: [openConflict("notes", "jill", "draft mine")],
    })
    // scopeA's members are kelby and jill; only kelby owns it. Take the override
    // away so this is an ordinary participant's write.
    app.findRecordById("scopes", "scopeA").set("owners", [])
    const out = pushOne(app, "kelby", {
      uuid: "plan1",
      user_id: "kelby",
      updated_at: "t2",
      base_rev: 4,
      changed: { notes: { base: "packing", value: "ready to pack" } },
    })
    assert.deepEqual(out.payload.results[0].settled, ["__deleted"])
    assert.deepEqual(
      app.findRecordById("packing_plans", "plan1").get("contested_fields"),
      ["notes"]
    )
    assert.equal(app.findRecordById("conflicts", "c_notes").get("resolution"), "")
    // The proposal is recorded even though it did not settle: 6.9's sheet shows
    // both faces, so a write that answers nothing still has to appear.
    assert.equal(
      app.findRecordById("conflicts", "c_notes").get("versions").length,
      2
    )
  })

  it("a scope owner overrides an outstanding disagreement (expected)", () => {
    const app = seedForPush(4, { notes: "packing" }, {
      contested_fields: ["notes"],
      conflicts: [openConflict("notes", "jill", "draft mine")],
    })
    const out = pushOne(app, "kelby", {
      uuid: "plan1",
      user_id: "kelby",
      updated_at: "t2",
      base_rev: 4,
      changed: { notes: { base: "packing", value: "ready to pack" } },
    })
    assert.deepEqual(out.payload.results[0].settled, ["__deleted", "notes"])
    assert.deepEqual(app.findRecordById("packing_plans", "plan1").get("contested_fields"), [])
    assert.equal(
      app.findRecordById("conflicts", "c_notes").get("resolution"),
      "settled by kelby at rev 4"
    )
  })

  it("keeps the author who settled a contest already over (edge)", () => {
    const settled = openConflict("notes", "jill", "draft mine")
    settled.resolution = "settled by jill at rev 2"
    const app = seedForPush(4, { notes: "packing" }, {
      contested_fields: ["notes"],
      conflicts: [settled],
    })
    pushOne(app, "kelby", {
      uuid: "plan1",
      user_id: "kelby",
      base_rev: 4,
      changed: { notes: { base: "packing", value: "ready to pack" } },
    })
    assert.equal(
      app.findRecordById("conflicts", "c_notes").get("resolution"),
      "settled by jill at rev 2"
    )
    // Nothing is left open on that field, so the flag goes with it.
    assert.deepEqual(app.findRecordById("packing_plans", "plan1").get("contested_fields"), [])
  })

  it("a delete closes the conflicts it leaves behind (edge)", () => {
    const app = seedForPush(4, { notes: "packing" }, {
      contested_fields: ["notes"],
      conflicts: [
        openConflict("notes", "jill", "draft mine"),
        openConflict("__deleted", "jill", true),
      ],
    })
    const out = pushOne(app, "kelby", {
      uuid: "plan1",
      user_id: "kelby",
      base_rev: 4,
      deleted: true,
    })
    assert.equal(out.payload.results[0].outcome, syncLib.DELETE)
    // The row is gone, so a conflict left open would point at nothing and could
    // never be answered by any later write.
    assert.equal(
      app.findRecordById("conflicts", "c_notes").get("resolution"),
      "settled by kelby at rev 4"
    )
    assert.equal(
      app.findRecordById("conflicts", "c___deleted").get("resolution"),
      "settled by kelby at rev 4"
    )
  })

  it("an uninformed write proposes nothing and settles nothing (edge)", () => {
    const app = seedForPush(9, { notes: "packing", status: "active" }, {
      contested_fields: ["notes", "status"],
      conflicts: [
        openConflict("notes", "jill", "draft mine"),
        openConflict("status", "jill", "active mine"),
      ],
    })
    const out = pushOne(app, "kelby", {
      uuid: "plan1",
      user_id: "kelby",
      base_rev: 4,
      changed: { status: { base: "elsewhere", value: "archived" } },
    })
    // INDEPENDENT: this writer never saw rev 9, so its write answers nothing -
    // not even for an owner, who has nothing to override without knowing what
    // is being overridden.
    assert.deepEqual(out.payload.results[0].proposed, [])
    assert.deepEqual(out.payload.results[0].settled, [])
    assert.deepEqual(
      app.findRecordById("packing_plans", "plan1").get("contested_fields"),
      ["notes", "status"]
    )
    assert.equal(app.findRecordById("conflicts", "c_status").get("resolution"), "")
  })
})


/**
 * The push gate (review of step 1.14).
 *
 * The route writes with server privilege, so no rule template runs on the save
 * it makes and the route is the only gate there is. Checking membership alone
 * is the T1 LIST rule, not any template's update rule, so every scope member
 * held the edit and delete rights of a T2 author, a T3 owner, a T4 author and a
 * T7 device owner - which contract 7.6 ruling 1 denies in so many words:
 * "authorship decides who edits a T2 or T4 row", and "the row becomes read-only
 * for the scope" once created_by names nobody in it.
 */
describe("POST /api/tp/sync/push honours the row's own template", () => {
  function seedForTemplates() {
    return makeApp({
      scopes: [
        {
          id: "scopeA",
          members: ["kelby", "jill"],
          editors: ["kelby"],
          owners: ["kelby"],
        },
      ],
      // The three collections the pack lists, and between them the three
      // templates a push can reach: T1 (editors), T3 (owners), T4 (author).
      packing_plans: [{ id: "plan1", scope: "scopeA", rev: 1, notes: "packing" }],
      push_tokens: [
        { id: "tok1", scope: "scopeA", rev: 1, created_by: "kelby", label: "handset" },
      ],
      backup_targets: [
        { id: "bt1", scope: "scopeA", rev: 1, folder_id: "f1" },
      ],
    })
  }

  function push(app, caller, collection, row) {
    return routes.postSyncPush(
      makeEvent(app, {
        auth: authUser(caller),
        body: { collection: collection, rows: [row] },
      })
    ).payload.results[0]
  }

  function edit(uuid, field, base, value) {
    const changed = {}
    changed[field] = { base: base, value: value }
    return { uuid: uuid, base_rev: 1, changed: changed }
  }

  it("refuses a T1 edit from a member who is not an editor (error)", () => {
    const app = seedForTemplates()
    assert.equal(
      push(app, "jill", "packing_plans", edit("plan1", "notes", "packing", "mine"))
        .outcome,
      "forbidden"
    )
    assert.equal(
      app.findRecordById("packing_plans", "plan1").get("notes"),
      "packing"
    )
    assert.equal(
      push(app, "kelby", "packing_plans", edit("plan1", "notes", "packing", "ours"))
        .outcome,
      syncLib.SEQUENTIAL
    )
  })

  it("refuses a T4 edit by a member who did not author the row (error)", () => {
    const app = seedForTemplates()
    assert.equal(
      push(app, "jill", "push_tokens", edit("tok1", "label", "handset", "hers"))
        .outcome,
      "forbidden"
    )
    assert.equal(app.findRecordById("push_tokens", "tok1").get("label"), "handset")
    assert.equal(
      push(app, "kelby", "push_tokens", edit("tok1", "label", "handset", "his"))
        .outcome,
      syncLib.SEQUENTIAL
    )
  })

  it("refuses a T4 delete of another member's row (error)", () => {
    const app = seedForTemplates()
    const out = push(app, "jill", "push_tokens", {
      uuid: "tok1",
      base_rev: 1,
      deleted: true,
    })
    assert.equal(out.outcome, "forbidden")
    assert.equal(app.deleted.length, 0)
    // The tombstone the pack asks for: a revoked token that arrives as an
    // absence is indistinguishable from one this device never saw.
    assert.equal(
      push(app, "kelby", "push_tokens", { uuid: "tok1", base_rev: 1, deleted: true })
        .outcome,
      syncLib.DELETE
    )
    assert.equal(app.deleted.length, 1)
  })

  it("refuses a T3 edit by a member who does not own the scope (error)", () => {
    const app = seedForTemplates()
    assert.equal(
      push(app, "jill", "backup_targets", edit("bt1", "folder_id", "f1", "f2"))
        .outcome,
      "forbidden"
    )
    assert.equal(
      push(app, "kelby", "backup_targets", edit("bt1", "folder_id", "f1", "f2"))
        .outcome,
      syncLib.SEQUENTIAL
    )
  })

  it("attributes a version to the token, not to the body's claim (error)", () => {
    const app = seedForTemplates()
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("kelby"),
        body: {
          collection: "packing_plans",
          rows: [
            {
              uuid: "plan1",
              user_id: "jill",
              updated_at: "t",
              base_rev: 0,
              changed: { notes: { base: "old", value: "mine" } },
            },
          ],
        },
      })
    ).payload.results[0]
    assert.deepEqual(out.contested, ["notes"])
    const rows = app.list("conflicts")
    const conflict = rows[rows.length - 1]
    assert.equal(conflict.get("created_by"), "kelby")
    assert.deepEqual(
      conflict.get("versions").map((v) => v.by),
      ["kelby"]
    )
  })
})


/**
 * D-4: the push route accepted any collection name.
 *
 * The template gate above reads the ROW's own update rule, which closed the
 * cross-traveler write. It never asked the prior question - whether this
 * collection syncs at all - so `devices` (T7, route-owned: POST /api/tp/register
 * is its only writer) and every other scoped collection stayed reachable through
 * the merge route, and a merge needs a declared row identity that most of them
 * do not have.
 *
 * The answer has one author and it is not this route: the step 3.6 pack
 * `kit/data/sync_collections/packs/` is what the client's own registry reads,
 * and `synced_collections_twin.test.js` holds it to the schema in both
 * directions. This suite is driven off that pack rather than off a list of
 * names, so a collection that starts or stops syncing moves this gate with it.
 */
describe("POST /api/tp/sync/push accepts only the collections that sync", () => {
  it("accepts every collection the pack lists (expected)", () => {
    assert.ok(syncedPack.syncs.length > 0)
    for (const row of syncedPack.syncs) {
      const app = makeApp({ [row.name]: [] })
      const out = routes.postSyncPush(
        makeEvent(app, {
          auth: authUser("kelby"),
          body: { collection: row.name, rows: [] },
        })
      )
      assert.deepEqual(out.payload, { collection: row.name, results: [] })
    }
  })

  it("refuses every collection the pack holds back (error)", () => {
    assert.ok(syncedPack.not_yet.length > 0)
    for (const row of syncedPack.not_yet) {
      const app = makeApp({
        scopes: [{ id: "scopeA", members: ["kelby"], editors: ["kelby"], owners: ["kelby"] }],
        [row.name]: [{ id: "x1", scope: "scopeA", rev: 1, created_by: "kelby", user: "kelby" }],
      })
      assert.throws(
        () =>
          routes.postSyncPush(
            makeEvent(app, {
              auth: authUser("kelby"),
              body: {
                collection: row.name,
                rows: [{ uuid: "x1", base_rev: 1, deleted: true }],
              },
            })
          ),
        new RegExp(row.name + " does not sync"),
        row.name + " must not be reachable through the merge route"
      )
      assert.equal(app.deleted.length, 0, row.name + " must not be deleted")
      assert.equal(app.saved.length, 0, row.name + " must not be written")
    }
  })

  it("refuses a collection the pack does not name at all (boundary)", () => {
    const app = makeApp({ scratch: [] })
    assert.throws(
      () =>
        routes.postSyncPush(
          makeEvent(app, {
            auth: authUser("kelby"),
            body: { collection: "scratch", rows: [] },
          })
        ),
      /scratch does not sync/
    )
  })

  /**
   * The template gate keeps its own refusals, asked directly: no pushable
   * collection carries T5, T6 or a template TEMPLATE_OF does not name, so the
   * route can no longer reach those branches and only a direct call can.
   */
  it("mayPush refuses a rule-less template and an unnamed collection (error)", () => {
    assert.equal(routes.mayPush("sources", "update", { members: true }), false)
    assert.equal(
      routes.mayPush("conflicts", "delete", { members: true, owners: true }),
      false
    )
    assert.equal(routes.mayPush("scratch", "update", { members: true }), false)
  })

  it("mayPull refuses a rule-less template and an unnamed collection (error)", () => {
    assert.equal(routes.mayPull("sources", { members: true }), false)
    assert.equal(routes.mayPull("scratch", { members: true }), false)
    // T5 publishes no read rule at all; the pull route cannot read a fact.
    assert.equal(routes.mayPull("facts", { members: true }), false)
  })
})

/**
 * The pull half of step 3.6 (TDD 6.9 pass 2).
 *
 * `GET /api/tp/sync/pull` is the read the push side answers to: one GET that
 * carries the twinned synced set, not a packing-only fetch. It reads with
 * server privilege, so the gate is each row's own template read out of RULES -
 * the list rule - and a member who is not the author must NOT read a T4 push
 * token. A row whose scope cannot be read is omitted, the fail-closed reading
 * `callerFacts` already takes.
 */
describe("GET /api/tp/sync/pull", () => {
  function seedForPull() {
    return makeApp({
      scopes: [
        {
          id: "scopeA",
          members: ["kelby", "jill"],
          editors: ["kelby"],
          owners: ["kelby"],
        },
      ],
      packing_plans: [
        {
          id: "plan1",
          scope: "scopeA",
          rev: 4,
          status: "active",
          item_states: { i1: "packed" },
        },
      ],
      push_tokens: [
        {
          id: "tok1",
          scope: "scopeA",
          rev: 2,
          created_by: "kelby",
          token: "tok-kelby",
          platform: "android",
        },
      ],
      backup_targets: [
        { id: "bt1", scope: "scopeA", rev: 3, folder_id: "f1" },
      ],
      // A collection the pack holds back must not be answered at all.
      days: [{ id: "day1", scope: "scopeA" }],
    })
  }

  function pull(app, who) {
    return routes.getSyncPull(
      makeEvent(app, { auth: who ? authUser(who) : undefined })
    )
  }

  function rowsOf(out, collection) {
    const line = out.payload.collections.find(
      (row) => row.collection === collection
    )
    return line ? line.rows : []
  }

  it("refuses an anonymous caller (error)", () => {
    const app = seedForPull()
    assert.throws(
      () => routes.getSyncPull(makeEvent(app, { query: {} })),
      /authentication required/
    )
    const superuser = makeRecord("_superusers", { id: "su" })
    superuser.id = "su"
    assert.throws(
      () => routes.getSyncPull(makeEvent(app, { auth: superuser })),
      /authentication required/
    )
  })

  it("answers every collection the pack lists, plus open conflicts (expected)", () => {
    const app = seedForPull()
    const out = pull(app, "kelby")
    assert.equal(out.status, 200)
    assert.deepEqual(
      out.payload.collections.map((line) => line.collection).sort(),
      syncedPack.syncs
        .map((row) => row.name)
        .concat(["conflicts"])
        .sort()
    )
    assert.equal(out.payload.collections.find((l) => l.collection === "days"), undefined)
    assert.deepEqual(rowsOf(out, "conflicts"), [])
  })

  it("pulls an open conflict the list rule admits and drops a settled one (expected)", () => {
    const app = makeApp({
      scopes: [
        {
          id: "scopeA",
          members: ["kelby", "jill", "amy"],
          editors: ["kelby"],
          owners: ["kelby"],
        },
      ],
      packing_plans: [
        {
          id: "plan1",
          scope: "scopeA",
          rev: 4,
          contested_fields: ["note"],
        },
      ],
      conflicts: [
        {
          id: "c_open",
          scope: "scopeA",
          entity_ref: "packing_plans/plan1",
          field: "note",
          resolution: "",
          participants: ["amy"],
          versions: [{ field: "note", by: "amy", at: "t", value: "a" }],
        },
        {
          id: "c_settled",
          scope: "scopeA",
          entity_ref: "packing_plans/plan1",
          field: "note",
          resolution: "settled by kelby at rev 4",
          participants: ["kelby"],
          versions: [],
        },
      ],
    })
    const amy = rowsOf(pull(app, "amy"), "conflicts")
    assert.deepEqual(
      amy.map((row) => row.uuid),
      ["c_open"]
    )
    assert.equal(amy[0].values.field, "note")
    assert.equal(amy[0].values.resolution, "")
    assert.deepEqual(rowsOf(pull(app, "jill"), "conflicts"), [])
    assert.deepEqual(
      rowsOf(pull(app, "kelby"), "conflicts").map((row) => row.uuid),
      ["c_open"]
    )
  })

  it("gates every row on its own template, not on membership (expected)", () => {
    const app = seedForPull()
    // kelby owns and edits scopeA: all three rows are his to read.
    assert.equal(rowsOf(pull(app, "kelby"), "packing_plans").length, 1)
    assert.equal(rowsOf(pull(app, "kelby"), "push_tokens").length, 1)
    assert.equal(rowsOf(pull(app, "kelby"), "backup_targets").length, 1)
    // jill is a member and nothing else: the T1 plan reads on membership,
    // while T3O backup_targets reads on ownership and T4 push_tokens reads on
    // authorship - neither is hers to read.
    const jill = pull(app, "jill")
    assert.equal(rowsOf(jill, "packing_plans").length, 1)
    assert.deepEqual(rowsOf(jill, "push_tokens"), [])
    assert.deepEqual(rowsOf(jill, "backup_targets"), [])
  })

  it("carries uuid, rev and the row's values, with the json column read as a value (expected)", () => {
    const app = seedForPull()
    const rows = rowsOf(pull(app, "kelby"), "packing_plans")
    assert.equal(rows.length, 1)
    assert.equal(rows[0].uuid, "plan1")
    assert.equal(rows[0].rev, 4)
    assert.deepEqual(rows[0].values.item_states, { i1: "packed" })
    assert.equal(rows[0].values.status, "active")
  })

  it("omits a row whose scope cannot be read, with no error (edge)", () => {
    const app = seedForPull()
    app.list("packing_plans").push(
      makeRecord("packing_plans", { id: "plan2", scope: "gone", rev: 1 })
    )
    const rows = rowsOf(pull(app, "kelby"), "packing_plans")
    assert.deepEqual(
      rows.map((r) => r.uuid),
      ["plan1"]
    )
  })

  it("answers an empty collection with an empty rows list (boundary)", () => {
    const app = makeApp({ push_tokens: [] })
    const out = pull(app, "kelby")
    assert.equal(out.status, 200)
    assert.deepEqual(rowsOf(out, "push_tokens"), [])
  })
})

describe("GET /api/tp/reference", () => {
  function seedForReference() {
    return makeApp({
      scopes: [{ id: "scopeA", members: ["kelby"], owners: ["kelby"] }],
      days: [{ id: "day1", scope: "scopeA" }],
      sources: [
        {
          id: "src1",
          name: "Port of Halifax",
          license: "cc_by",
          license_url: "https://example.test/by",
          attribution: "Port of Halifax",
        },
        { id: "src2", name: "Somebody", license: "proprietary" },
      ],
      facts: [
        {
          id: "f1",
          subject_ref: "days/day1",
          key: "tender",
          value: false,
          source: ["src1"],
          observed_on: "2026-01-01",
          confidence: 0.9,
        },
        { id: "f2", subject_ref: "days/day1", key: "secret", value: 1, source: ["src2"] },
        { id: "f3", subject_ref: "days/other", key: "elsewhere", value: 2, source: [] },
      ],
    })
  }

  it("answers only the named subject's facts, licence applied (expected)", () => {
    const app = seedForReference()
    const out = routes.getReference(
      makeEvent(app, {
        auth: authUser("kelby"),
        query: { subject_collection: "days", subject_id: "day1" },
      })
    )
    assert.equal(out.payload.subject_ref, "days/day1")
    assert.deepEqual(out.payload.facts.map((f) => f.key), ["tender"])
    assert.equal(out.payload.facts[0].attribution, "Port of Halifax (https://example.test/by)")
    assert.equal(out.payload.facts[0].redistributable, true)
  })

  it("refuses a subject outside the caller's scope, with no detail (error)", () => {
    const app = seedForReference()
    assert.throws(
      () =>
        routes.getReference(
          makeEvent(app, {
            auth: authUser("stranger"),
            query: { subject_collection: "days", subject_id: "day1" },
          })
        ),
      /no such subject in a scope you read/
    )
    // The same message for a row that does not exist: a different one would
    // tell a caller which ids are real.
    assert.throws(
      () =>
        routes.getReference(
          makeEvent(app, {
            auth: authUser("kelby"),
            query: { subject_collection: "days", subject_id: "nope" },
          })
        ),
      /no such subject in a scope you read/
    )
  })

  it("refuses an anonymous caller and an unnamed subject (error)", () => {
    const app = seedForReference()
    assert.throws(
      () => routes.getReference(makeEvent(app, { query: {} })),
      /authentication required/
    )
    assert.throws(
      () => routes.getReference(makeEvent(app, { auth: authUser("kelby"), query: {} })),
      /subject_collection is required/
    )
    assert.throws(
      () =>
        routes.getReference(
          makeEvent(app, {
            auth: authUser("kelby"),
            query: { subject_collection: "sources", subject_id: "src1" },
          })
        ),
      /is not one of/
    )
  })

  it("loadSource answers null for a source that is gone (edge)", () => {
    const app = seedForReference()
    assert.equal(routes.loadSource(app, "missing"), null)
    assert.equal(routes.loadSource(app, "src1").name, "Port of Halifax")
  })

  it("queryOf tolerates an event with no requestInfo (boundary)", () => {
    assert.deepEqual(routes.queryOf({}), {})
  })
})

describe("route helpers", () => {
  it("randomInt stays inside the list (boundary)", () => {
    for (let i = 0; i < 50; i++) {
      const n = routes.randomInt(7)
      assert.ok(n >= 0 && n < 7 && Number.isInteger(n))
    }
  })

  it("callerId ignores an auth record with no id (edge)", () => {
    assert.equal(routes.callerId({}), "")
    assert.equal(routes.callerId({ auth: {} }), "")
    assert.equal(routes.callerId({ auth: { id: "u1" } }), "u1")
  })

  it("addMember answers whether it changed the set (edge)", () => {
    const app = makeApp({ scopes: [{ id: "s1", members: ["a"] }] })
    assert.equal(routes.addMember(app, "s1", "b"), true)
    assert.equal(routes.addMember(app, "s1", "b"), false)
  })
})

describe("Phase 3A auth, sync create/tombstone, device revocation & scoped paginated pull", () => {
  it("mints a personal home_scope + editor grants and issues a JWT on register", () => {
    const app = makeApp({
      users: [{ id: "kelby", email: "kelby@test" }],
      scopes: [
        { id: "tripScope", label: "Trip", owners: ["kelby"], editors: ["kelby"], members: ["kelby"] },
      ],
      invites: [],
      devices: [],
    })
    const inviteOut = routes.postInvite(
      makeEvent(app, {
        auth: authUser("kelby"),
        body: {
          email: "jill@test",
          name: "Jill",
          auto_home_scope: true,
          granted_scopes: ["tripScope"],
          editor_scopes: ["tripScope"],
        },
      })
    )
    assert.equal(inviteOut.status, 200)
    const homeScopeId = inviteOut.payload.home_scope
    assert.notEqual(homeScopeId, "tripScope")
    const personal = app.findRecordById("scopes", homeScopeId)
    assert.deepEqual(personal.get("owners"), [inviteOut.payload.user])
    assert.ok(app.findRecordById("scopes", "tripScope").get("editors").includes(inviteOut.payload.user))

    const jillUser = app.findRecordById("users", inviteOut.payload.user)
    jillUser.newAuthToken = () => "jwt-token-for-jill"

    const regOut = routes.postRegister(
      makeEvent(app, {
        body: { code: inviteOut.payload.code, label: "Jill Pixel", platform: "android" },
      })
    )
    assert.equal(regOut.status, 200)
    assert.equal(regOut.payload.user, inviteOut.payload.user)
    assert.equal(regOut.payload.home_scope, homeScopeId)
    assert.equal(regOut.payload.token, "jwt-token-for-jill")
  })

  it("rejects revoked or cross-user devices on push and pull", () => {
    const app = makeApp({
      scopes: [{ id: "scopeA", owners: ["kelby"], editors: ["kelby"], members: ["kelby"] }],
      devices: [
        { id: "dev-revoked", user: "kelby", revoked_on: "2026-10-01 00:00:00.000Z" },
        { id: "dev-other", user: "jill", revoked_on: "" },
      ],
      packing_plans: [],
    })
    assert.throws(
      () =>
        routes.postSyncPush(
          makeEvent(app, {
            auth: authUser("kelby"),
            headers: { "X-TP-Device": "dev-revoked" },
            body: { collection: "packing_plans", rows: [] },
          })
        ),
      /device revoked or unauthorized/
    )
    assert.throws(
      () =>
        routes.getSyncPull(
          makeEvent(app, {
            auth: authUser("kelby"),
            headers: { "X-TP-Device": "dev-other" },
          })
        ),
      /device revoked or unauthorized/
    )
  })

  it("creates base_rev=0 rows, records both conflict authors, emits delete tombstones, and paginates >500 scoped rows", () => {
    const manyTokens = []
    for (let i = 0; i < 520; i++) {
      manyTokens.push({
        id: "tok_" + i,
        scope: "scopeA",
        created_by: "kelby",
        rev: 1,
        token: "t" + i,
      })
    }
    manyTokens.push({
      id: "tok_foreign_scope",
      scope: "scopeForeign",
      created_by: "stranger",
      rev: 1,
      token: "foreign",
    })
    const app = makeApp({
      scopes: [
        { id: "scopeA", owners: ["kelby"], editors: ["kelby", "jill"], members: ["kelby", "jill"] },
        { id: "scopeForeign", owners: ["stranger"], editors: ["stranger"], members: ["stranger"] },
      ],
      packing_plans: [
        {
          id: "planExisting123",
          scope: "scopeA",
          created_by: "kelby",
          updated: "2026-09-28T10:00:00Z",
          rev: 3,
          notes: "kelby-standing",
          status: "active",
        },
      ],
      push_tokens: manyTokens,
      conflicts: [],
      sync_log: [],
    })

    // 1) base_rev = 0 create
    const createRes = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("kelby"),
        body: {
          collection: "packing_plans",
          rows: [
            {
              uuid: "plancreated0001",
              base_rev: 0,
              deleted: false,
              changed: {
                scope: { base: null, value: "scopeA" },
                status: { base: null, value: "active" },
                item_states: { base: null, value: { i1: "packed" } },
              },
            },
          ],
        },
      })
    )
    assert.equal(createRes.payload.results[0].outcome, "sequential")
    assert.equal(app.findRecordById("packing_plans", "plancreated0001").get("rev"), 1)

    // 2) Conflict includes both standing server author ("kelby") and incoming writer ("jill")
    const conflictRes = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("jill"),
        body: {
          collection: "packing_plans",
          rows: [
            {
              uuid: "planExisting123",
              base_rev: 1,
              updated_at: "2026-09-28T11:00:00Z",
              changed: { notes: { base: "initial", value: "jill-incoming" } },
            },
          ],
        },
      })
    )
    assert.equal(conflictRes.payload.results[0].outcome, "conflict")
    const cRow = app.list("conflicts")[0]
    assert.deepEqual(
      syncLib.participantsFrom(cRow.get("versions")),
      ["kelby", "jill"]
    )

    // 3) Delete writes tombstone to sync_log and pull returns deleted: ["plancreated0001"]
    const delRes = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("kelby"),
        body: {
          collection: "packing_plans",
          rows: [{ uuid: "plancreated0001", base_rev: 1, deleted: true }],
        },
      })
    )
    assert.equal(delRes.payload.results[0].outcome, "delete")

    const pullOut = routes.getSyncPull(makeEvent(app, { auth: authUser("kelby") }))
    const plansLine = pullOut.payload.collections.find((l) => l.collection === "packing_plans")
    assert.deepEqual(plansLine.deleted, ["plancreated0001"])
    const tokensLine = pullOut.payload.collections.find((l) => l.collection === "push_tokens")
    assert.equal(tokensLine.rows.length, 520)
    assert.equal(
      tokensLine.rows.some((r) => r.uuid === "tok_foreign_scope"),
      false
    )
  })
})
