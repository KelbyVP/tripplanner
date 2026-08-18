/**
 * Pure register helpers. No live PocketBase.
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
  lib = require(join(hooksDir, "register_lib.js"))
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
    newStaticAuthToken() {
      return "static-" + this.id + "-" + (data._did || "x")
    },
    tokenKey() {
      return "tk-" + this.id
    },
  }
}

function fakeApp(seed) {
  const store = {
    users: (seed.users || []).slice(),
    scopes: (seed.scopes || []).slice(),
    invites: (seed.invites || []).slice(),
    devices: (seed.devices || []).slice(),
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
      if (/code/.test(filter) && params && params.c) {
        hit = rows.find((r) => r.get("code") === params.c)
      } else if (/username/.test(filter) && params && params.u) {
        hit = rows.find((r) => r.get("username") === params.u)
      }
      if (!hit) throw new Error("missing")
      return hit
    },
    findCollectionByNameOrId(name) {
      return {
        id: name,
        name,
        authToken: { secret: "col-secret" },
      }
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

function registerEvent(app, body) {
  return {
    auth: null,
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

describe("normalizeCode and compactCode", () => {
  it("drops case and extra whitespace (expected)", () => {
    assert.equal(lib.normalizeCode("  River   Nacho Gulp  Plywood "), "river nacho gulp plywood")
    assert.equal(lib.compactCode("  River   Nacho Gulp  Plywood "), "rivernachogulpplywood")
  })

  it("treats null and empty as empty (edge)", () => {
    assert.equal(lib.normalizeCode(null), "")
    assert.equal(lib.normalizeCode(""), "")
    assert.equal(lib.compactCode(undefined), "")
  })
})

describe("isRedeemed", () => {
  it("treats a date as redeemed (expected)", () => {
    assert.equal(lib.isRedeemed("2026-08-18 12:00:00.000Z"), true)
  })

  it("treats null, empty, and the zero date as unset (edge)", () => {
    assert.equal(lib.isRedeemed(null), false)
    assert.equal(lib.isRedeemed(""), false)
    assert.equal(lib.isRedeemed(undefined), false)
    assert.equal(lib.isRedeemed("0001-01-01 00:00:00.000Z"), false)
    assert.equal(
      lib.isRedeemed({
        isZero() {
          return true
        },
      }),
      false
    )
    assert.equal(
      lib.isRedeemed({
        string() {
          return "0001-01-01 00:00:00.000Z"
        },
      }),
      false
    )
  })
})

describe("parseRegisterRequest", () => {
  it("reads username, code, label, and platform (expected)", () => {
    const parsed = lib.parseRegisterRequest({
      username: "Pat_01",
      code: "River  Nacho Gulp Plywood",
      label: "Jill phone",
      platform: "android",
    })
    assert.equal(parsed.ok, true)
    assert.equal(parsed.username, "pat_01")
    assert.equal(parsed.code, "river nacho gulp plywood")
    assert.equal(parsed.label, "Jill phone")
    assert.equal(parsed.platform, "android")
  })

  it("allows a missing label and platform (edge)", () => {
    const parsed = lib.parseRegisterRequest({
      username: "pat01",
      code: "river nacho gulp plywood",
    })
    assert.equal(parsed.ok, true)
    assert.equal(parsed.label, "")
    assert.equal(parsed.platform, "")
  })

  it("rejects missing fields and an unknown platform (error)", () => {
    const noUser = lib.parseRegisterRequest({ code: "river nacho gulp plywood" })
    assert.equal(noUser.ok, false)
    assert.match(noUser.error, /username/)
    const noCode = lib.parseRegisterRequest({ username: "pat01" })
    assert.equal(noCode.ok, false)
    assert.match(noCode.error, /code/)
    const badPlat = lib.parseRegisterRequest({
      username: "pat01",
      code: "river nacho gulp plywood",
      platform: "ios",
    })
    assert.equal(badPlat.ok, false)
    assert.match(badPlat.error, /platform/)
  })
})

describe("usernameMatches", () => {
  it("matches username, display_name, or email local-part (expected)", () => {
    const user = fakeRecord("users", {
      id: "u1",
      username: "pat01",
      display_name: "Pat",
      email: "pat01@invite.tripplanner.test",
    })
    assert.equal(lib.usernameMatches("pat01", user), true)
    assert.equal(lib.usernameMatches("Pat", user), true)
    assert.equal(lib.usernameMatches("PAT01", user), true)
  })

  it("rejects a blank or mismatched name (error)", () => {
    const user = fakeRecord("users", {
      id: "u1",
      username: "pat01",
      display_name: "Pat",
      email: "pat01@invite.tripplanner.test",
    })
    assert.equal(lib.usernameMatches("", user), false)
    assert.equal(lib.usernameMatches("other", user), false)
    assert.equal(lib.usernameMatches("pat01", null), false)
  })
})

describe("handleRegister", () => {
  before(() => {
    globalThis.Record = function Record(col) {
      const name = col && col.name ? col.name : col
      return fakeRecord(name, {})
    }
  })

  function seedInvite(opts) {
    opts = opts || {}
    const user = fakeRecord("users", {
      id: "u-pat",
      username: "pat01",
      display_name: "Pat",
      email: "pat01@invite.tripplanner.test",
    })
    const home = fakeRecord("scopes", {
      id: "sHome",
      owners: ["u-pat"],
      editors: ["u-pat"],
      members: ["u-pat"],
    })
    const invite = fakeRecord("invites", {
      id: "inv1",
      code: "river nacho gulp plywood",
      user: "u-pat",
      home_scope: "sHome",
      redeemed: opts.redeemed,
    })
    const app = fakeApp({ users: [user], scopes: [home], invites: [invite] })
    return { app, user, home, invite }
  }

  it("stamps redeemed, writes a device, and returns a token (expected)", () => {
    const { app } = seedInvite()
    const e = registerEvent(app, {
      username: "pat01",
      code: "River Nacho Gulp Plywood",
      label: "Jill phone",
      platform: "android",
    })
    lib.handleRegister(e)
    assert.equal(e.status, 200)
    assert.ok(e.body.token)
    assert.ok(e.body.device)
    assert.equal(app.store.devices.length, 1)
    assert.equal(app.store.devices[0].get("user"), "u-pat")
    assert.equal(app.store.devices[0].get("label"), "Jill phone")
    assert.equal(app.store.devices[0].get("platform"), "android")
    assert.equal(lib.isRedeemed(app.store.invites[0].get("redeemed")), true)
    assert.equal(app.store.scopes[0].get("members").length, 1)
  })

  it("refuses a redeemed code and writes no second device (expected)", () => {
    const { app } = seedInvite({ redeemed: "2026-08-01 00:00:00.000Z" })
    const e = registerEvent(app, {
      username: "pat01",
      code: "river nacho gulp plywood",
      label: "second",
      platform: "desktop",
    })
    assert.throws(() => lib.handleRegister(e), BadRequestError)
    try {
      lib.handleRegister(e)
    } catch (err) {
      assert.equal(err.value, "That code was already used.")
    }
    assert.equal(app.store.devices.length, 0)
  })

  it("refuses an unknown code and a username mismatch (error)", () => {
    const { app } = seedInvite()
    assert.throws(
      () =>
        lib.handleRegister(
          registerEvent(app, {
            username: "pat01",
            code: "nope nope nope nope",
          })
        ),
      (err) => {
        assert.equal(err.value, "We do not know that code. Check each word.")
        return true
      }
    )
    assert.throws(
      () =>
        lib.handleRegister(
          registerEvent(app, {
            username: "other01",
            code: "river nacho gulp plywood",
          })
        ),
      (err) => {
        assert.equal(err.value, "This code is for a different traveler.")
        return true
      }
    )
    assert.equal(lib.isRedeemed(app.store.invites[0].get("redeemed")), false)
    assert.equal(app.store.devices.length, 0)
  })

  it("matches a compacted code with no spaces (edge)", () => {
    const { app } = seedInvite()
    const e = registerEvent(app, {
      username: "pat01",
      code: "rivernachogulpplywood",
      platform: "other",
    })
    lib.handleRegister(e)
    assert.equal(e.status, 200)
    assert.equal(app.store.devices.length, 1)
  })
})

describe("register coverage edges", () => {
  it("covers parse leftovers, relationId, and email local-part", () => {
    assert.equal(lib.parseRegisterRequest(null).ok, false)
    const long = lib.parseRegisterRequest({
      username: "pat01",
      code: "river nacho gulp plywood",
      label: "x".repeat(121),
    })
    assert.equal(long.ok, false)
    assert.match(long.error, /label/)
    assert.equal(lib.relationId(null), "")
    assert.equal(lib.relationId("abc"), "abc")
    assert.equal(lib.relationId({ id: "x" }), "x")
    assert.equal(lib.relationId({}), "")
    assert.equal(lib.emailLocalPart(""), "")
    assert.equal(lib.emailLocalPart("@x.test"), "")
    assert.equal(lib.emailLocalPart("Pat@X.TEST"), "pat")
    assert.equal(lib.usernameMatches("pat01", { username: "pat01" }), true)
    const getFail = {
      get() {
        throw new Error("get failed")
      },
      username: "pat01",
    }
    assert.equal(lib.usernameMatches("pat01", getFail), true)
  })

  it("covers findInvite scan, missing user, and token issuer paths", () => {
    const user = fakeRecord("users", {
      id: "u-pat",
      username: "pat01",
      display_name: "Pat",
      email: "pat01@invite.tripplanner.test",
    })
    const invite = fakeRecord("invites", {
      id: "inv1",
      code: "river nacho gulp plywood",
      user: "u-pat",
      home_scope: "sHome",
    })
    const app = fakeApp({ users: [user], invites: [invite] })
    const found = lib.findInvite(app, "nope", "rivernachogulpplywood")
    assert.equal(found.id, "inv1")
    assert.equal(lib.findInvite(app, "", ""), null)
    app.findAllRecords = function () {
      throw new Error("no list")
    }
    assert.equal(lib.findInvite(app, "missing", "missing"), null)

    const noUser = fakeRecord("invites", {
      id: "inv-empty",
      code: "acid river nacho gulp",
      user: "",
    })
    const app2 = fakeApp({ invites: [noUser] })
    assert.throws(
      () =>
        lib.handleRegister(
          registerEvent(app2, {
            username: "pat01",
            code: "acid river nacho gulp",
          })
        ),
      (err) => {
        assert.equal(err.value, "This code is for a different traveler.")
        return true
      }
    )

    const gone = fakeRecord("invites", {
      id: "inv-gone",
      code: "zoom apple acid river",
      user: "missing-user",
    })
    const app3 = fakeApp({ invites: [gone] })
    assert.throws(
      () =>
        lib.handleRegister(
          registerEvent(app3, {
            username: "pat01",
            code: "zoom apple acid river",
          })
        ),
      BadRequestError
    )

    const jwtUser = fakeRecord("users", { id: "u-jwt" })
    delete jwtUser.newStaticAuthToken
    globalThis.$security = {
      createJWT(payload) {
        return "jwt-" + payload.id + "-" + payload.did
      },
    }
    try {
      const token = lib.issueDeviceToken(app, jwtUser, "dev1")
      assert.equal(token, "jwt-u-jwt-dev1")
    } finally {
      delete globalThis.$security
    }

    const bare = fakeRecord("users", { id: "u-bare" })
    delete bare.newStaticAuthToken
    delete bare.tokenKey
    globalThis.$tokens = {
      recordAuthToken() {
        return "tokens-path"
      },
    }
    try {
      assert.equal(lib.issueDeviceToken(app, bare, "d"), "tokens-path")
    } finally {
      delete globalThis.$tokens
    }

    const onlyNew = fakeRecord("users", { id: "u-new" })
    delete onlyNew.newStaticAuthToken
    delete onlyNew.tokenKey
    onlyNew.newAuthToken = function () {
      return "new-auth"
    }
    assert.equal(lib.issueDeviceToken(app, onlyNew, "d"), "new-auth")

    const none = fakeRecord("users", { id: "u-none" })
    delete none.newStaticAuthToken
    delete none.tokenKey
    assert.throws(() => lib.issueDeviceToken(app, none, "d"), /cannot issue/)

    const dated = new Date("2026-08-18T00:00:00.000Z")
    assert.equal(lib.isRedeemed(dated), true)
    const zeroDate = new Date("0001-01-01T00:00:00.000Z")
    assert.equal(lib.isRedeemed(zeroDate), false)
    const boomObj = {
      string() {
        throw new Error("stringify failed")
      },
    }
    assert.equal(lib.isRedeemed(boomObj), true)
    const isZeroBoom = {
      isZero() {
        throw new Error("isZero failed")
      },
      string() {
        return ""
      },
    }
    assert.equal(lib.isRedeemed(isZeroBoom), false)
    assert.equal(lib.isRedeemed("null"), false)
    assert.equal(lib.isRedeemed("undefined"), false)

    const colUser = fakeRecord("users", { id: "u-col" })
    delete colUser.newStaticAuthToken
    colUser.collection = function () {
      return { id: "users", authToken: { secret: "sec" } }
    }
    globalThis.$security = {
      createJWT(payload) {
        return "jwt-col-" + payload.id
      },
    }
    try {
      assert.equal(lib.issueDeviceToken(app, colUser, "d9"), "jwt-col-u-col")
    } finally {
      delete globalThis.$security
    }

    const missCol = fakeRecord("users", { id: "u-misscol" })
    delete missCol.newStaticAuthToken
    delete missCol.tokenKey
    missCol.collection = function () {
      throw new Error("no collection")
    }
    const appMiss = fakeApp({ users: [missCol] })
    appMiss.findCollectionByNameOrId = function () {
      throw new Error("no users col")
    }
    assert.throws(() => lib.issueDeviceToken(appMiss, missCol, "d"), /cannot issue/)

    const jwtThrow = fakeRecord("users", { id: "u-jwtthrow" })
    delete jwtThrow.newStaticAuthToken
    jwtThrow.collection = function () {
      return { id: "users", authToken: { secret: "sec" } }
    }
    globalThis.$security = {
      createJWT() {
        throw new Error("jwt fail")
      },
    }
    try {
      assert.throws(() => lib.issueDeviceToken(app, jwtThrow, "d"), /cannot issue/)
    } finally {
      delete globalThis.$security
    }

    const staticFail = fakeRecord("users", { id: "u-staticfail" })
    staticFail.newStaticAuthToken = function () {
      throw new Error("static fail")
    }
    delete staticFail.tokenKey
    globalThis.$tokens = {
      recordAuthToken() {
        throw new Error("tokens fail")
      },
    }
    staticFail.newAuthToken = function () {
      throw new Error("new fail")
    }
    try {
      assert.throws(() => lib.issueDeviceToken(app, staticFail, "d"), /cannot issue/)
    } finally {
      delete globalThis.$tokens
    }

    const keyThrow = fakeRecord("users", { id: "u-keythrow" })
    delete keyThrow.newStaticAuthToken
    keyThrow.tokenKey = function () {
      throw new Error("key fail")
    }
    assert.throws(() => lib.issueDeviceToken(app, keyThrow, "d"), /cannot issue/)
    const emptyKey = fakeRecord("users", { id: "u-emptykey" })
    delete emptyKey.newStaticAuthToken
    emptyKey.tokenKey = function () {
      return ""
    }
    emptyKey.collection = function () {
      return { id: "users", authToken: { secret: "sec" } }
    }
    assert.throws(() => lib.issueDeviceToken(app, emptyKey, "d"), /cannot issue/)
    assert.throws(() => lib.issueDeviceToken(app, null, "d"), /cannot issue/)
  })

  it("covers handleRegister body, rollback, and Record miss", () => {
    assert.throws(() => lib.handleRegister(null), BadRequestError)
    assert.throws(() => lib.handleRegister({}), BadRequestError)
    const user = fakeRecord("users", {
      id: "u-pat",
      username: "pat01",
      email: "pat01@invite.tripplanner.test",
    })
    const invite = fakeRecord("invites", {
      id: "inv1",
      code: "river nacho gulp plywood",
      user: "u-pat",
      home_scope: {},
    })
    const app = fakeApp({ users: [user], invites: [invite] })
    const boom = registerEvent(app, {
      username: "pat01",
      code: "river nacho gulp plywood",
    })
    boom.requestInfo = () => {
      throw new Error("no body")
    }
    assert.throws(() => lib.handleRegister(boom), BadRequestError)

    const noInfo = { app, json() {} }
    assert.throws(() => lib.handleRegister(noInfo), BadRequestError)

    delete app.runInTransaction
    const realSave = app.save
    app.save = function (rec) {
      realSave(rec)
      if (rec.collection === "devices") throw new Error("device write failed")
    }
    assert.throws(
      () =>
        lib.handleRegister(
          registerEvent(app, {
            username: "pat01",
            code: "river nacho gulp plywood",
            platform: "desktop",
          })
        ),
      /device write failed/
    )
    assert.equal(lib.isRedeemed(invite.get("redeemed")), false)

    app.save = realSave
    app.delete = function () {
      throw new Error("delete failed")
    }
    const realSave2 = app.save
    app.save = function (rec) {
      realSave2(rec)
      if (rec.collection === "devices") throw new Error("device write failed")
    }
    assert.throws(
      () =>
        lib.handleRegister(
          registerEvent(app, {
            username: "pat01",
            code: "river nacho gulp plywood",
          })
        ),
      /device write failed/
    )

    const prev = globalThis.Record
    globalThis.Record = undefined
    const app4 = fakeApp({
      users: [user],
      invites: [
        fakeRecord("invites", {
          id: "inv2",
          code: "river nacho gulp plywood",
          user: "u-pat",
          home_scope: "sHome",
        }),
      ],
    })
    try {
      assert.throws(
        () =>
          lib.handleRegister(
            registerEvent(app4, {
              username: "pat01",
              code: "river nacho gulp plywood",
            })
          ),
        /Record constructor unavailable/
      )
    } finally {
      globalThis.Record = prev
    }
  })
})

describe("register.pb.js route registration", () => {
  it("registers POST /api/tp/register with no requireAuth", () => {
    const routes = []
    globalThis.routerAdd = function (method, path, handler, mw) {
      routes.push({ method, path, handler, mw })
    }
    globalThis.$apis = {
      requireAuth(col) {
        return { kind: "requireAuth", col }
      },
    }
    require(join(hooksDir, "register.pb.js"))
    assert.equal(routes.length, 1)
    assert.equal(routes[0].method, "POST")
    assert.equal(routes[0].path, "/api/tp/register")
    assert.equal(routes[0].mw, undefined)

    const user = fakeRecord("users", {
      id: "u-pat",
      username: "wire01",
      email: "wire01@invite.tripplanner.test",
    })
    const invite = fakeRecord("invites", {
      id: "inv-wire",
      code: "river nacho gulp plywood",
      user: "u-pat",
      home_scope: "sHome",
    })
    const app = fakeApp({ users: [user], invites: [invite] })
    const e = registerEvent(app, {
      username: "wire01",
      code: "river nacho gulp plywood",
      platform: "android",
    })
    routes[0].handler(e)
    assert.equal(e.status, 200)
    assert.ok(e.body.token)
    assert.ok(e.body.device)
  })
})
