/**
 * Pure invite mint helpers. No live PocketBase.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

class ApiError extends Error {
  constructor(msg) {
    super(msg)
    this.value = msg
  }
}
class BadRequestError extends ApiError {
  constructor(msg) {
    super(msg)
    this.name = "BadRequestError"
  }
}
class ForbiddenError extends ApiError {
  constructor(msg) {
    super(msg)
    this.name = "ForbiddenError"
  }
}
class UnauthorizedError extends ApiError {
  constructor(msg) {
    super(msg)
    this.name = "UnauthorizedError"
  }
}

globalThis.BadRequestError = BadRequestError
globalThis.ForbiddenError = ForbiddenError
globalThis.UnauthorizedError = UnauthorizedError
globalThis.__hooks = hooksDir

let lib

before(() => {
  lib = require(join(hooksDir, "invite_lib.js"))
})

describe("invite word list", () => {
  it("is the EFF short list: 1296 unique words including river nacho gulp", () => {
    const words = lib.WORDS
    assert.equal(words.length, 1296)
    assert.equal(new Set(words).size, 1296)
    assert.equal(words.includes("river"), true)
    assert.equal(words.includes("nacho"), true)
    assert.equal(words.includes("gulp"), true)
  })
})

describe("parseMintRequest", () => {
  it("reads username, display_name, and per-scope grants (expected)", () => {
    const parsed = lib.parseMintRequest({
      username: "Pat_01",
      display_name: "Pat",
      grants: [
        { scope: "sB", role: "editor" },
        { scope: { id: "sD" }, role: "member" },
      ],
    })
    assert.equal(parsed.ok, true)
    assert.equal(parsed.username, "pat_01")
    assert.equal(parsed.displayName, "Pat")
    assert.deepEqual(parsed.grants, [
      { scope: "sB", role: "editor" },
      { scope: "sD", role: "member" },
    ])
  })

  it("allows empty grants and defaults display_name (edge)", () => {
    const parsed = lib.parseMintRequest({ username: "dawnell2" })
    assert.equal(parsed.ok, true)
    assert.equal(parsed.username, "dawnell2")
    assert.equal(parsed.displayName, "dawnell2")
    assert.deepEqual(parsed.grants, [])
  })

  it("rejects a missing username or unknown role (error)", () => {
    const missing = lib.parseMintRequest({ grants: [{ scope: "sB", role: "member" }] })
    assert.equal(missing.ok, false)
    assert.match(missing.error, /username/)
    const role = lib.parseMintRequest({
      username: "pat01",
      grants: [{ scope: "sB", role: "viewer" }],
    })
    assert.equal(role.ok, false)
    assert.match(role.error, /role/)
    const empty = lib.parseMintRequest({ username: "ab" })
    assert.equal(empty.ok, false)
  })
})

describe("assertOwnsEveryScope", () => {
  const scopes = [
    { id: "sB", owners: ["kelby"] },
    { id: "sC", owners: ["clint"] },
    { id: "sD", owners: ["kelby"] },
  ]

  it("accepts a caller who owns every named scope (expected)", () => {
    const ok = lib.assertOwnsEveryScope("kelby", ["sB", "sD"], scopes)
    assert.equal(ok.ok, true)
  })

  it("accepts an empty grant list (edge)", () => {
    const ok = lib.assertOwnsEveryScope("kelby", [], scopes)
    assert.equal(ok.ok, true)
  })

  it("rejects a caller who misses one named scope (error)", () => {
    const miss = lib.assertOwnsEveryScope("kelby", ["sB", "sC"], scopes)
    assert.equal(miss.ok, false)
    assert.match(miss.error, /own every/)
    const member = lib.assertOwnsEveryScope("jill", ["sB"], scopes)
    assert.equal(member.ok, false)
  })
})

describe("applyRoleToSets", () => {
  it("adds a member, editor, or owner without dropping anyone (expected)", () => {
    const base = {
      members: ["kelby", "jill"],
      editors: ["kelby", "jill"],
      owners: ["kelby"],
    }
    const member = lib.applyRoleToSets(base, "pat", "member")
    assert.deepEqual(member.members, ["kelby", "jill", "pat"])
    assert.deepEqual(member.editors, ["kelby", "jill"])
    assert.deepEqual(member.owners, ["kelby"])
    const owner = lib.applyRoleToSets(base, "pat", "owner")
    assert.equal(owner.owners.includes("pat"), true)
    assert.equal(owner.editors.includes("pat"), true)
    assert.equal(owner.members.includes("pat"), true)
  })

  it("is idempotent when the user already holds the role (edge)", () => {
    const once = lib.applyRoleToSets(
      { members: ["kelby"], editors: ["kelby"], owners: ["kelby"] },
      "kelby",
      "owner"
    )
    assert.deepEqual(once.owners, ["kelby"])
    assert.deepEqual(once.members, ["kelby"])
  })
})

describe("mintCode", () => {
  const words = ["acid", "river", "nacho", "gulp", "zoom", "apple"]

  it("returns four words from the list (expected)", () => {
    let n = 0
    const code = lib.mintCode(words, () => n++)
    assert.equal(code, "acid river nacho gulp")
    assert.equal(lib.codeIsWellFormed(code, words), true)
  })

  it("retries when the candidate is already taken (edge)", () => {
    let n = 0
    const code = lib.mintCode(words, () => n++, new Set(["acid river nacho gulp"]))
    assert.equal(code, "zoom apple acid river")
  })

  it("rejects a code that is not four list words (error)", () => {
    assert.equal(lib.codeIsWellFormed("acid river", words), false)
    assert.equal(lib.codeIsWellFormed("acid river nacho plywood", words), false)
    assert.equal(lib.codeIsWellFormed("", words), false)
  })
})

function fakeRecord(collection, fields) {
  const data = { ...fields }
  return {
    id: data.id || "",
    collection,
    data,
    get(name) {
      return data[name]
    },
    set(name, value) {
      data[name] = value
      if (name === "id") this.id = value
    },
  }
}

function fakeApp(seed) {
  const store = {
    users: (seed.users || []).slice(),
    scopes: (seed.scopes || []).slice(),
    invites: (seed.invites || []).slice(),
  }
  let n = 0
  const app = {
    findRecordById(col, id) {
      const row = (store[col] || []).find((r) => r.id === id)
      if (!row) throw new Error("missing " + col + "/" + id)
      return row
    },
    findFirstRecordByFilter(col, filter, params) {
      const rows = store[col] || []
      let hit = null
      if (/username/.test(filter) && params && params.u) {
        hit = rows.find((r) => r.get("username") === params.u)
      } else if (/email/.test(filter) && params && params.e) {
        hit = rows.find((r) => r.get("email") === params.e)
      } else if (/^user /.test(filter) && params && params.u) {
        hit = rows.find((r) => r.get("user") === params.u)
      } else if (/code/.test(filter) && params && params.c) {
        hit = rows.find((r) => r.get("code") === params.c)
      }
      if (!hit) throw new Error("missing")
      return hit
    },
    findCollectionByNameOrId(name) {
      return { id: name, name }
    },
    findAllRecords(col) {
      return store[col] || []
    },
    save(rec) {
      if (!rec.id) {
        rec.id = "id" + ++n
        rec.set("id", rec.id)
      }
      const list = store[rec.collection] || (store[rec.collection] = [])
      if (list.indexOf(rec) < 0) list.push(rec)
    },
    delete(rec) {
      const name =
        rec.collection && rec.collection.name
          ? rec.collection.name
          : rec.collection
      const list = store[name] || []
      const i = list.findIndex((r) => r === rec || r.id === rec.id)
      if (i >= 0) list.splice(i, 1)
    },
    runInTransaction(fn) {
      return fn(app)
    },
    store,
  }
  return app
}

function mintEvent(app, body, authId) {
  return {
    auth: authId ? { id: authId } : null,
    app,
    requestInfo() {
      return { body }
    },
    json(status, payload) {
      this.status = status
      this.body = payload
      return payload
    },
  }
}

describe("handleMint", () => {
  before(() => {
    globalThis.Record = function Record(col) {
      const name = col && col.name ? col.name : col
      return fakeRecord(name, {})
    }
  })

  it("creates the user, home scope, membership, and invite (expected)", () => {
    const scopeB = fakeRecord("scopes", {
      id: "sB",
      owners: ["kelby"],
      editors: ["kelby", "jill"],
      members: ["kelby", "jill"],
    })
    const app = fakeApp({ scopes: [scopeB] })
    const e = mintEvent(
      app,
      {
        username: "pat01",
        display_name: "Pat",
        grants: [{ scope: "sB", role: "member" }],
      },
      "kelby"
    )
    lib.handleMint(e)
    assert.equal(e.status, 200)
    assert.equal(e.body.username, "pat01")
    assert.equal(String(e.body.code).split(" ").length, 4)
    assert.equal(app.store.users.length, 1)
    assert.equal(app.store.users[0].get("username"), "pat01")
    assert.equal(app.store.invites.length, 1)
    assert.equal(app.store.invites[0].get("redeemed"), undefined)
    assert.equal(app.store.invites[0].get("created_by"), "kelby")
    const home = app.store.scopes.find((s) => s.id !== "sB")
    assert.ok(home)
    assert.deepEqual(home.get("owners"), [app.store.users[0].id])
    assert.equal(scopeB.get("members").includes(app.store.users[0].id), true)
  })

  it("reuses the user and home scope on a second mint (edge)", () => {
    const scopeD = fakeRecord("scopes", {
      id: "sD",
      owners: ["kelby"],
      editors: ["kelby"],
      members: ["kelby"],
    })
    const app = fakeApp({ scopes: [scopeD] })
    const body = {
      username: "same01",
      display_name: "Same",
      grants: [{ scope: "sD", role: "member" }],
    }
    lib.handleMint(mintEvent(app, body, "kelby"))
    const first = app.store.invites[0]
    lib.handleMint(mintEvent(app, body, "kelby"))
    assert.equal(app.store.users.length, 1)
    assert.equal(app.store.invites.length, 2)
    assert.notEqual(app.store.invites[1].get("code"), first.get("code"))
    assert.equal(app.store.invites[1].get("user"), first.get("user"))
    assert.equal(app.store.invites[1].get("home_scope"), first.get("home_scope"))
    assert.equal(app.store.invites[0].get("redeemed"), undefined)
    assert.equal(app.store.invites[1].get("redeemed"), undefined)
  })

  it("refuses unauthenticated, non-owner, and partial grants with no writes (error)", () => {
    const scopeB = fakeRecord("scopes", {
      id: "sB",
      owners: ["kelby"],
      editors: ["kelby", "jill"],
      members: ["kelby", "jill"],
    })
    const scopeC = fakeRecord("scopes", {
      id: "sC",
      owners: ["clint"],
      editors: ["clint"],
      members: ["clint"],
    })
    const app = fakeApp({ scopes: [scopeB, scopeC] })
    assert.throws(
      () =>
        lib.handleMint(
          mintEvent(app, { username: "anon01", grants: [{ scope: "sB", role: "member" }] }, null)
        ),
      UnauthorizedError
    )
    assert.throws(
      () =>
        lib.handleMint(
          mintEvent(
            app,
            { username: "jillx01", grants: [{ scope: "sB", role: "member" }] },
            "jill"
          )
        ),
      ForbiddenError
    )
    assert.throws(
      () =>
        lib.handleMint(
          mintEvent(
            app,
            {
              username: "part01",
              grants: [
                { scope: "sB", role: "member" },
                { scope: "sC", role: "member" },
              ],
            },
            "kelby"
          )
        ),
      ForbiddenError
    )
    assert.equal(app.store.users.length, 0)
    assert.equal(app.store.invites.length, 0)
    assert.deepEqual(scopeB.get("members"), ["kelby", "jill"])
  })

  it("rolls back partial rows when a later write throws (error)", () => {
    const scopeB = fakeRecord("scopes", {
      id: "sB",
      owners: ["kelby"],
      editors: ["kelby"],
      members: ["kelby"],
    })
    const app = fakeApp({ scopes: [scopeB] })
    delete app.runInTransaction
    const realSave = app.save
    app.save = function (rec) {
      realSave(rec)
      if (rec.collection === "invites") throw new Error("invite write failed")
    }
    assert.throws(
      () =>
        lib.handleMint(
          mintEvent(
            app,
            { username: "roll01", grants: [{ scope: "sB", role: "member" }] },
            "kelby"
          )
        ),
      /invite write failed/
    )
    assert.equal(app.store.users.length, 0)
    assert.equal(app.store.invites.length, 0)
    assert.deepEqual(scopeB.get("members"), ["kelby"])
  })
})

describe("invite mint coverage edges", () => {
  it("covers parse, asIdList, mintCode, and code shape branches", () => {
    const blank = lib.parseMintRequest({
      username: "pat01",
      display_name: "   ",
    })
    assert.equal(blank.ok, false)
    const long = lib.parseMintRequest({
      username: "pat01",
      display_name: "x".repeat(121),
    })
    assert.equal(long.ok, false)
    const notList = lib.parseMintRequest({ username: "pat01", grants: "nope" })
    assert.equal(notList.ok, false)
    const noScope = lib.parseMintRequest({ username: "pat01", grants: [{}] })
    assert.equal(noScope.ok, false)
    const nullGrant = lib.parseMintRequest({ username: "pat01", grants: [null] })
    assert.equal(nullGrant.ok, false)
    assert.match(lib.mintCode(["acid"], () => 0), /acid acid acid acid/)
    const unknownScope = lib.assertOwnsEveryScope("kelby", ["missing"], [])
    assert.equal(unknownScope.ok, false)

    const fromObj = lib.applyRoleToSets(
      { members: { id: "kelby" }, editors: { id: "kelby" }, owners: { id: "kelby" } },
      "pat",
      "editor"
    )
    assert.deepEqual(fromObj.members, ["kelby", "pat"])
    const emptyObj = lib.applyRoleToSets(
      { members: {}, editors: [{}], owners: [null, { id: "kelby" }] },
      "pat",
      "member"
    )
    assert.equal(emptyObj.owners.includes("kelby"), true)
    assert.equal(lib.codeIsWellFormed(null, ["a"]), false)

    assert.throws(
      () => lib.mintCode(["a", "b"], () => 0, new Set(["a a a a"])),
      /could not mint/
    )
    const wrapped = lib.mintCode(["acid"], () => -1)
    assert.equal(wrapped, "acid acid acid acid")
    const badPick = lib.mintCode(["acid"], () => "x")
    assert.equal(badPick, "acid acid acid acid")
  })

  it("covers handleMint auth, body, lookup, and security branches", () => {
    const scopeB = fakeRecord("scopes", {
      id: "sB",
      owners: ["kelby"],
      editors: ["kelby"],
      members: ["kelby"],
    })
    const app = fakeApp({ scopes: [scopeB] })
    assert.throws(
      () => lib.handleMint({ auth: { id: "kelby" }, hasSuperuserAuth: () => true, app }),
      ForbiddenError
    )
    const boom = mintEvent(app, { username: "pat01" }, "kelby")
    boom.requestInfo = () => {
      throw new Error("no body")
    }
    assert.throws(() => lib.handleMint(boom), BadRequestError)
    assert.throws(
      () =>
        lib.handleMint(
          mintEvent(app, { username: "ghost01", grants: [{ scope: "missing", role: "member" }] }, "kelby")
        ),
      BadRequestError
    )

    const existing = fakeRecord("users", {
      id: "u-mail",
      username: "",
      email: "mail01@invite.tripplanner.test",
    })
    const prior = fakeRecord("invites", {
      id: "inv-old",
      user: "u-mail",
      home_scope: { id: "gone" },
      code: "acid river nacho gulp",
    })
    const app2 = fakeApp({
      scopes: [scopeB],
      users: [existing],
      invites: [prior],
    })
    const realFind = app2.findRecordById
    app2.findRecordById = function (col, id) {
      if (col === "scopes" && id === "gone") throw new Error("gone")
      return realFind(col, id)
    }
    const e2 = mintEvent(
      app2,
      { username: "mail01", grants: [{ scope: "sB", role: "owner" }] },
      "kelby"
    )
    lib.handleMint(e2)
    assert.equal(e2.status, 200)
    assert.equal(app2.store.users.length, 1)

    globalThis.$security = {
      randomString() {
        return "secpass-invite-32-chars-xxxxxx"
      },
      randomStringWithAlphabet() {
        return "00000001"
      },
    }
    try {
      const e3 = mintEvent(
        fakeApp({ scopes: [fakeRecord("scopes", {
          id: "sB",
          owners: ["kelby"],
          editors: ["kelby"],
          members: ["kelby"],
        })] }),
        { username: "sec01", grants: [{ scope: "sB", role: "member" }] },
        "kelby"
      )
      lib.handleMint(e3)
      assert.equal(e3.status, 200)
    } finally {
      delete globalThis.$security
    }
  })

  it("covers mintUniqueCode exhaustion and a missing Record constructor", () => {
    const scopeB = fakeRecord("scopes", {
      id: "sB",
      owners: ["kelby"],
      editors: ["kelby"],
      members: ["kelby"],
    })
    const app = fakeApp({ scopes: [scopeB] })
    const realFilter = app.findFirstRecordByFilter
    app.findFirstRecordByFilter = function (col, filter, params) {
      if (col === "invites" && /code/.test(filter)) {
        return fakeRecord("invites", { id: "taken", code: params.c })
      }
      return realFilter(col, filter, params)
    }
    assert.throws(
      () =>
        lib.handleMint(
          mintEvent(app, { username: "uniq01", grants: [{ scope: "sB", role: "member" }] }, "kelby")
        ),
      BadRequestError
    )

    const prev = globalThis.Record
    globalThis.Record = undefined
    try {
      assert.throws(
        () =>
          lib.handleMint(
            mintEvent(
              fakeApp({
                scopes: [
                  fakeRecord("scopes", {
                    id: "sB",
                    owners: ["kelby"],
                    editors: ["kelby"],
                    members: ["kelby"],
                  }),
                ],
              }),
              { username: "norec01", grants: [{ scope: "sB", role: "member" }] },
              "kelby"
            )
          ),
        /Record constructor unavailable/
      )
    } finally {
      globalThis.Record = prev
    }
  })

  it("covers rollback restore and delete failures", () => {
    const scopeB = fakeRecord("scopes", {
      id: "sB",
      owners: ["kelby"],
      editors: ["kelby"],
      members: ["kelby"],
    })
    const app = fakeApp({ scopes: [scopeB] })
    delete app.runInTransaction
    const realSave = app.save
    const realDelete = app.delete
    app.save = function (rec) {
      realSave(rec)
      if (rec.collection === "invites") throw new Error("invite write failed")
    }
    app.delete = function () {
      throw new Error("delete failed")
    }
    const wrappedSave = app.save
    const firstSave = app.save
    app.save = function (rec) {
      if (rec.collection === "scopes" && rec.id === "sB" && rec.get("members").length === 1) {
        throw new Error("restore failed")
      }
      return firstSave(rec)
    }
    assert.throws(
      () =>
        lib.handleMint(
          mintEvent(app, { username: "fail01", grants: [{ scope: "sB", role: "member" }] }, "kelby")
        ),
      /invite write failed/
    )
    app.save = realSave
    app.delete = realDelete
  })

  it("covers leftover handleMint branches", () => {
    assert.throws(() => lib.handleMint(null), UnauthorizedError)
    assert.throws(() => lib.handleMint({ auth: {} }), UnauthorizedError)
    const scopeB = fakeRecord("scopes", {
      id: "sB",
      owners: ["kelby"],
      editors: ["kelby"],
      members: ["kelby"],
    })
    const user = fakeRecord("users", {
      id: "u-empty",
      username: "empty01",
      email: "empty01@invite.tripplanner.test",
    })
    const prior = fakeRecord("invites", {
      id: "inv-empty",
      user: "u-empty",
      home_scope: {},
      code: "",
    })
    const app = fakeApp({
      scopes: [scopeB],
      users: [user],
      invites: [prior],
    })
    app.findAllRecords = function () {
      throw new Error("no list")
    }
    const e = mintEvent(
      app,
      { username: "empty01", displayName: "Empty", grants: [{ scope: "sB" }] },
      "kelby"
    )
    e.hasSuperuserAuth = () => false
    lib.handleMint(e)
    assert.equal(e.status, 200)
    assert.ok(app.store.scopes.some((s) => s.id !== "sB"))

    const fromString = lib.applyRoleToSets(
      { members: "kelby", editors: "kelby", owners: "kelby" },
      "pat",
      "member"
    )
    assert.deepEqual(fromString.members, ["kelby", "pat"])
    assert.equal(lib.codeIsWellFormed("river nacho gulp acid"), true)
    assert.match(lib.mintCode(null, () => 0), /\S+ \S+ \S+ \S+/)

    const app3 = fakeApp({
      scopes: [
        fakeRecord("scopes", {
          id: "sB",
          owners: ["kelby"],
          editors: ["kelby"],
          members: ["kelby"],
        }),
      ],
    })
    const e3 = {
      auth: { id: "kelby" },
      app: app3,
      json(status, payload) {
        this.status = status
        this.body = payload
        return payload
      },
    }
    assert.throws(() => lib.handleMint(e3), BadRequestError)
    e3.requestInfo = () => null
    assert.throws(() => lib.handleMint(e3), BadRequestError)
    e3.requestInfo = () => ({})
    assert.throws(() => lib.handleMint(e3), BadRequestError)
    e3.requestInfo = () => ({
      body: {
        username: "dup01",
        grants: [
          { scope: "sB", role: "member" },
          { scope: "sB", role: "editor" },
        ],
      },
    })
    lib.handleMint(e3)
    assert.equal(e3.status, 200)
  })
})

describe("invite.pb.js route registration", () => {
  it("registers POST /api/tp/invite and does not register register", () => {
    const routes = []
    globalThis.routerAdd = function (method, path, handler, mw) {
      routes.push({ method, path, handler, mw })
    }
    globalThis.$apis = {
      requireAuth(col) {
        return { kind: "requireAuth", col }
      },
    }
    require(join(hooksDir, "invite.pb.js"))
    assert.equal(routes.length, 1)
    assert.equal(routes[0].method, "POST")
    assert.equal(routes[0].path, "/api/tp/invite")
    assert.equal(routes[0].mw.kind, "requireAuth")
    assert.equal(routes[0].mw.col, "users")
    assert.equal(
      routes.some((r) => r.path === "/api/tp/register"),
      false
    )
    const scopeB = fakeRecord("scopes", {
      id: "sB",
      owners: ["kelby"],
      editors: ["kelby"],
      members: ["kelby"],
    })
    const app = fakeApp({ scopes: [scopeB] })
    const e = mintEvent(
      app,
      { username: "wire01", grants: [{ scope: "sB", role: "member" }] },
      "kelby"
    )
    routes[0].handler(e)
    assert.equal(e.status, 200)
    assert.equal(e.body.username, "wire01")
  })
})
