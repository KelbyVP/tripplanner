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
const routes = require(join(root, "host/pb_hooks/routes_lib.js"))
const inviteLib = require(join(root, "host/pb_hooks/invite_lib.js"))
const syncLib = require(join(root, "host/pb_hooks/sync_lib.js"))

/** A record stand-in: a values bag with the PocketBase getters. */
function makeRecord(collection, values) {
  const data = { ...values }
  return {
    id: data.id || "",
    collectionName: collection,
    get: (k) => data[k],
    set: (k, v) => {
      data[k] = v
    },
    setRandomPassword: () => {
      data.password = "generated"
    },
    collection: () => ({ name: collection }),
    data,
  }
}

/** A PocketBase app stand-in holding rows in memory. */
function makeApp(seed) {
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
      return { name, id: name + "Id" }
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
      if (!found) throw new Error("none")
      return found
    },
    findRecordsByFilter(collection, filter, sort, limit, offset, params) {
      const list = this.list(collection)
      if (filter.indexOf("owners.id ?=") === 0) {
        return list.filter((r) => (r.get("owners") || []).includes(params.u))
      }
      const field = filter.split(" ")[0]
      return list.filter((r) => String(r.get(field)) === String(params.r))
    },
    save(record) {
      if (!record.id) {
        record.id = "new" + nextId++
        record.data.id = record.id
        const name = record.collectionName
        if (!rows.has(name)) rows.set(name, [])
        rows.get(name).push(record)
      }
      saved.push(record)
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
function makeEvent(app, { auth, body, query } = {}) {
  const answered = []
  return {
    app,
    auth: auth === undefined ? null : auth,
    answered,
    requestInfo: () => ({ body: body || {}, query: query || {} }),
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
      days: [
        {
          id: "day1",
          scope: "scopeA",
          rev: rev,
          place_name: values.place_name,
          country: values.country,
          contested_fields: was.contested_fields,
        },
      ],
      conflicts: was.conflicts || [],
    })
  }

  it("applies a sequential push (expected)", () => {
    const app = seedForPush(4, { place_name: "Halifax" })
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("kelby"),
        body: {
          collection: "days",
          rows: [
            {
              uuid: "day1",
              user_id: "kelby",
              base_rev: 4,
              changed: { place_name: { base: "Halifax", value: "Halifax NS" } },
            },
          ],
        },
      })
    )
    assert.equal(out.payload.results[0].outcome, syncLib.SEQUENTIAL)
    assert.equal(app.findRecordById("days", "day1").get("place_name"), "Halifax NS")
    assert.equal(app.list("conflicts").length, 0)
  })

  it("writes one conflict row per contested field and no participants (expected)", () => {
    const app = seedForPush(9, { place_name: "Halifax", country: "Canada" })
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("jill"),
        body: {
          collection: "days",
          rows: [
            {
              uuid: "day1",
              user_id: "jill",
              updated_at: "t",
              base_rev: 4,
              changed: {
                place_name: { base: "Halifax old", value: "Halifax mine" },
                country: { base: "Canada", value: "Canada" },
              },
            },
          ],
        },
      })
    )
    assert.deepEqual(out.payload.results[0].contested, ["place_name"])
    const conflicts = app.list("conflicts")
    assert.equal(conflicts.length, 1)
    assert.equal(conflicts[0].get("field"), "place_name")
    assert.equal(conflicts[0].get("entity_ref"), "days/day1")
    // participants is NOT set here: assertConflictParticipants owns it, and two
    // authors of one field is the drift the AFTER_WRITE table exists to stop.
    assert.equal(conflicts[0].get("participants"), undefined)
    assert.deepEqual(
      app.findRecordById("days", "day1").get("contested_fields"),
      ["place_name"]
    )
    // The server keeps its value while the field is contested.
    assert.equal(app.findRecordById("days", "day1").get("place_name"), "Halifax")
  })

  it("deletes only on a rev the writer saw (expected)", () => {
    const app = seedForPush(4, { place_name: "Halifax" })
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("kelby"),
        body: {
          collection: "days",
          rows: [{ uuid: "day1", user_id: "kelby", base_rev: 4, deleted: true }],
        },
      })
    )
    assert.equal(out.payload.results[0].outcome, syncLib.DELETE)
    assert.equal(app.deleted.length, 1)
  })

  it("refuses a row in a scope the caller is not in (error)", () => {
    const app = seedForPush(4, { place_name: "Halifax" })
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("stranger"),
        body: { collection: "days", rows: [{ uuid: "day1", base_rev: 4, changed: {} }] },
      })
    )
    // A route has no request hook behind it, so it asks the membership question
    // itself. The model kernel would have stamped the save without ever asking.
    assert.equal(out.payload.results[0].outcome, "forbidden")
    assert.equal(app.saved.length, 0)
  })

  it("reports a row that is not there rather than creating one (edge)", () => {
    const app = seedForPush(4, { place_name: "Halifax" })
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("kelby"),
        body: { collection: "days", rows: [{ uuid: "gone" }] },
      })
    )
    assert.equal(out.payload.results[0].outcome, "missing")
  })

  it("refuses an anonymous caller and a body with no collection (error)", () => {
    const app = seedForPush(4, { place_name: "Halifax" })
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
    const app = seedForPush(4, { place_name: "Halifax" })
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("kelby"),
        body: { collection: "days", rows: "not a list" },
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
      entity_ref: "days/day1",
      field: field,
      versions: [{ field: field, by: by, at: "t1", value: value }],
      resolution: "",
    }
  }

  function pushOne(app, who, row) {
    return routes.postSyncPush(
      makeEvent(app, {
        auth: authUser(who),
        body: { collection: "days", rows: [row] },
      })
    )
  }

  it("the contester agreeing with the server value clears the flag (expected)", () => {
    const app = seedForPush(4, { place_name: "Halifax", country: "Canada" }, {
      contested_fields: ["country", "place_name"],
      conflicts: [
        openConflict("place_name", "jill", "Halifax mine"),
        openConflict("country", "jill", "Canada mine"),
      ],
    })
    const out = pushOne(app, "jill", {
      uuid: "day1",
      user_id: "jill",
      updated_at: "t2",
      base_rev: 4,
      changed: { place_name: { base: "Halifax", value: "Halifax" } },
    })
    assert.deepEqual(out.payload.results[0].proposed, ["__deleted", "place_name"])
    assert.deepEqual(out.payload.results[0].settled, ["__deleted", "place_name"])
    // The field jill answered is no longer contested; the one she never touched is.
    assert.deepEqual(
      app.findRecordById("days", "day1").get("contested_fields"),
      ["country"]
    )
    // The fake app runs no model hook, so `rev` is still the one the route read.
    assert.equal(
      app.findRecordById("conflicts", "c_place_name").get("resolution"),
      "settled by jill at rev 4"
    )
    assert.equal(app.findRecordById("conflicts", "c_country").get("resolution"), "")
    // Her standing version is replaced, not appended to.
    assert.deepEqual(app.findRecordById("conflicts", "c_place_name").get("versions"), [
      { field: "place_name", by: "jill", at: "t2", value: "Halifax" },
    ])
  })

  it("the token signs the proposal, never the claimed user_id (expected)", () => {
    const app = seedForPush(4, { place_name: "Halifax" }, {
      contested_fields: ["place_name"],
      conflicts: [openConflict("place_name", "jill", "Halifax mine")],
    })
    const out = pushOne(app, "jill", {
      uuid: "day1",
      user_id: "someone_else",
      updated_at: "t2",
      base_rev: 4,
      changed: { place_name: { base: "Halifax", value: "Halifax NS" } },
    })
    // A claimed author would otherwise add a participant nobody authenticated,
    // and sign a settlement in that name.
    assert.deepEqual(out.payload.results[0].settled, ["__deleted", "place_name"])
    const row = app.findRecordById("conflicts", "c_place_name")
    assert.equal(row.get("versions").length, 1)
    assert.equal(row.get("versions")[0].by, "jill")
    assert.equal(row.get("resolution"), "settled by jill at rev 4")
  })

  it("a non-owner leaves another participant's disagreement standing (expected)", () => {
    const app = seedForPush(4, { place_name: "Halifax" }, {
      contested_fields: ["place_name"],
      conflicts: [openConflict("place_name", "jill", "Halifax mine")],
    })
    // scopeA's members are kelby and jill; only kelby owns it. Take the override
    // away so this is an ordinary participant's write.
    app.findRecordById("scopes", "scopeA").set("owners", [])
    const out = pushOne(app, "kelby", {
      uuid: "day1",
      user_id: "kelby",
      updated_at: "t2",
      base_rev: 4,
      changed: { place_name: { base: "Halifax", value: "Halifax NS" } },
    })
    assert.deepEqual(out.payload.results[0].settled, ["__deleted"])
    assert.deepEqual(
      app.findRecordById("days", "day1").get("contested_fields"),
      ["place_name"]
    )
    assert.equal(app.findRecordById("conflicts", "c_place_name").get("resolution"), "")
    // The proposal is recorded even though it did not settle: 6.9's sheet shows
    // both faces, so a write that answers nothing still has to appear.
    assert.equal(
      app.findRecordById("conflicts", "c_place_name").get("versions").length,
      2
    )
  })

  it("a scope owner overrides an outstanding disagreement (expected)", () => {
    const app = seedForPush(4, { place_name: "Halifax" }, {
      contested_fields: ["place_name"],
      conflicts: [openConflict("place_name", "jill", "Halifax mine")],
    })
    const out = pushOne(app, "kelby", {
      uuid: "day1",
      user_id: "kelby",
      updated_at: "t2",
      base_rev: 4,
      changed: { place_name: { base: "Halifax", value: "Halifax NS" } },
    })
    assert.deepEqual(out.payload.results[0].settled, ["__deleted", "place_name"])
    assert.deepEqual(app.findRecordById("days", "day1").get("contested_fields"), [])
    assert.equal(
      app.findRecordById("conflicts", "c_place_name").get("resolution"),
      "settled by kelby at rev 4"
    )
  })

  it("keeps the author who settled a contest already over (edge)", () => {
    const settled = openConflict("place_name", "jill", "Halifax mine")
    settled.resolution = "settled by jill at rev 2"
    const app = seedForPush(4, { place_name: "Halifax" }, {
      contested_fields: ["place_name"],
      conflicts: [settled],
    })
    pushOne(app, "kelby", {
      uuid: "day1",
      user_id: "kelby",
      base_rev: 4,
      changed: { place_name: { base: "Halifax", value: "Halifax NS" } },
    })
    assert.equal(
      app.findRecordById("conflicts", "c_place_name").get("resolution"),
      "settled by jill at rev 2"
    )
    // Nothing is left open on that field, so the flag goes with it.
    assert.deepEqual(app.findRecordById("days", "day1").get("contested_fields"), [])
  })

  it("a delete closes the conflicts it leaves behind (edge)", () => {
    const app = seedForPush(4, { place_name: "Halifax" }, {
      contested_fields: ["place_name"],
      conflicts: [
        openConflict("place_name", "jill", "Halifax mine"),
        openConflict("__deleted", "jill", true),
      ],
    })
    const out = pushOne(app, "kelby", {
      uuid: "day1",
      user_id: "kelby",
      base_rev: 4,
      deleted: true,
    })
    assert.equal(out.payload.results[0].outcome, syncLib.DELETE)
    // The row is gone, so a conflict left open would point at nothing and could
    // never be answered by any later write.
    assert.equal(
      app.findRecordById("conflicts", "c_place_name").get("resolution"),
      "settled by kelby at rev 4"
    )
    assert.equal(
      app.findRecordById("conflicts", "c___deleted").get("resolution"),
      "settled by kelby at rev 4"
    )
  })

  it("an uninformed write proposes nothing and settles nothing (edge)", () => {
    const app = seedForPush(9, { place_name: "Halifax", country: "Canada" }, {
      contested_fields: ["country", "place_name"],
      conflicts: [
        openConflict("place_name", "jill", "Halifax mine"),
        openConflict("country", "jill", "Canada mine"),
      ],
    })
    const out = pushOne(app, "kelby", {
      uuid: "day1",
      user_id: "kelby",
      base_rev: 4,
      changed: { country: { base: "elsewhere", value: "Canada CA" } },
    })
    // INDEPENDENT: this writer never saw rev 9, so its write answers nothing -
    // not even for an owner, who has nothing to override without knowing what
    // is being overridden.
    assert.deepEqual(out.payload.results[0].proposed, [])
    assert.deepEqual(out.payload.results[0].settled, [])
    assert.deepEqual(
      app.findRecordById("days", "day1").get("contested_fields"),
      ["country", "place_name"]
    )
    assert.equal(app.findRecordById("conflicts", "c_country").get("resolution"), "")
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
      days: [{ id: "day1", scope: "scopeA", rev: 1, place_name: "Halifax" }],
      med_plans: [
        { id: "med1", scope: "scopeA", rev: 1, created_by: "kelby", note: "am" },
      ],
      memories: [
        { id: "mem1", scope: "scopeA", rev: 1, created_by: "kelby", caption: "a" },
      ],
      quota_targets: [{ id: "q1", scope: "scopeA", rev: 1, cap: 2 }],
      devices: [{ id: "dev1", scope: "scopeA", rev: 1, user: "kelby", label: "x" }],
      sources: [{ id: "src1", name: "Port" }],
      scratch: [{ id: "s1", scope: "scopeA", rev: 1, created_by: "kelby" }],
      conflicts: [
        {
          id: "c1",
          scope: "scopeA",
          rev: 1,
          created_by: "kelby",
          participants: ["kelby"],
          field: "place_name",
        },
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
      push(app, "jill", "days", edit("day1", "place_name", "Halifax", "mine")).outcome,
      "forbidden"
    )
    assert.equal(app.findRecordById("days", "day1").get("place_name"), "Halifax")
    assert.equal(
      push(app, "kelby", "days", edit("day1", "place_name", "Halifax", "ours")).outcome,
      syncLib.SEQUENTIAL
    )
  })

  it("refuses a T2 edit by a member who did not author the row (error)", () => {
    const app = seedForTemplates()
    assert.equal(
      push(app, "jill", "med_plans", edit("med1", "note", "am", "pm")).outcome,
      "forbidden"
    )
    assert.equal(app.findRecordById("med_plans", "med1").get("note"), "am")
    assert.equal(
      push(app, "kelby", "med_plans", edit("med1", "note", "am", "pm")).outcome,
      syncLib.SEQUENTIAL
    )
  })

  it("refuses a T4 delete of another member's row (error)", () => {
    const app = seedForTemplates()
    const out = push(app, "jill", "memories", {
      uuid: "mem1",
      base_rev: 1,
      deleted: true,
    })
    assert.equal(out.outcome, "forbidden")
    assert.equal(app.deleted.length, 0)
    assert.equal(
      push(app, "kelby", "memories", { uuid: "mem1", base_rev: 1, deleted: true })
        .outcome,
      syncLib.DELETE
    )
  })

  it("refuses a T3 edit by a member who does not own the scope (error)", () => {
    const app = seedForTemplates()
    assert.equal(
      push(app, "jill", "quota_targets", edit("q1", "cap", 2, 9)).outcome,
      "forbidden"
    )
    assert.equal(
      push(app, "kelby", "quota_targets", edit("q1", "cap", 2, 9)).outcome,
      syncLib.SEQUENTIAL
    )
  })

  it("refuses a T7 device that names another user (error)", () => {
    const app = seedForTemplates()
    assert.equal(
      push(app, "jill", "devices", edit("dev1", "label", "x", "y")).outcome,
      "forbidden"
    )
    assert.equal(
      push(app, "kelby", "devices", edit("dev1", "label", "x", "y")).outcome,
      syncLib.SEQUENTIAL
    )
  })

  it("refuses a T5 row, a T6 delete and a collection with no template (error)", () => {
    const app = seedForTemplates()
    assert.equal(push(app, "kelby", "sources", edit("src1", "name", "Port", "P")).outcome, "forbidden")
    assert.equal(
      push(app, "kelby", "conflicts", { uuid: "c1", base_rev: 1, deleted: true }).outcome,
      "forbidden"
    )
    assert.equal(app.deleted.length, 0)
    // A collection TEMPLATE_OF does not name has no rules to mirror, so the
    // gate has nothing to read and refuses rather than defaulting to members.
    assert.equal(push(app, "kelby", "scratch", edit("s1", "note", "a", "b")).outcome, "forbidden")
  })

  it("attributes a version to the token, not to the body's claim (error)", () => {
    const app = seedForTemplates()
    const out = routes.postSyncPush(
      makeEvent(app, {
        auth: authUser("kelby"),
        body: {
          collection: "days",
          rows: [
            {
              uuid: "day1",
              user_id: "jill",
              updated_at: "t",
              base_rev: 0,
              changed: { place_name: { base: "old", value: "mine" } },
            },
          ],
        },
      })
    ).payload.results[0]
    assert.deepEqual(out.contested, ["place_name"])
    const rows = app.list("conflicts")
    const conflict = rows[rows.length - 1]
    assert.equal(conflict.get("created_by"), "kelby")
    assert.deepEqual(
      conflict.get("versions").map((v) => v.by),
      ["kelby"]
    )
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
