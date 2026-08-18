/**
 * Membership I/O helpers. No live PocketBase.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

class BadRequestError extends Error {
  constructor(msg) {
    super(msg)
    this.value = msg
    this.name = "BadRequestError"
  }
}

function rec(fields) {
  return {
    id: fields.id,
    get(name) {
      return fields[name]
    },
    set(name, value) {
      fields[name] = value
    },
  }
}

function appOf(store) {
  function asRec(row) {
    return row && typeof row.get === "function" ? row : rec(row)
  }
  return {
    findAllRecords(name) {
      return Object.values(store[name] || {}).map(asRec)
    },
    findRecordById(collection, id) {
      const rows = store[collection] || {}
      if (!Object.prototype.hasOwnProperty.call(rows, id)) {
        throw new Error("missing " + collection + "/" + id)
      }
      return asRec(rows[id])
    },
    save(row) {
      store._saved = store._saved || []
      store._saved.push(row)
    },
    saveNoValidate(row) {
      store._savedNV = store._savedNV || []
      store._savedNV.push(row)
    },
  }
}

let lib

before(() => {
  globalThis.__hooks = hooksDir
  globalThis.BadRequestError = BadRequestError
  lib = require(join(hooksDir, "access_membership_lib.js"))
})

describe("isSuperuser", () => {
  it("isSuperuser reads hasSuperuserAuth and fails closed (edge, error)", () => {
    assert.equal(lib.isSuperuser({ hasSuperuserAuth: () => true }), true)
    assert.equal(lib.isSuperuser({ hasSuperuserAuth: () => false }), false)
    assert.equal(lib.isSuperuser({}), false)
    assert.equal(
      lib.isSuperuser({
        hasSuperuserAuth() {
          throw new Error("no auth")
        },
      }),
      false
    )
  })
})

describe("requestBody and resolvedIdList", () => {
  it("prefers a plain body key, then a modifier, then stored (expected)", () => {
    const existing = rec({ members: ["old"] })
    const record = rec({ members: ["mod"] })
    const plain = {
      requestInfo: () => ({ body: { members: ["new"] } }),
      record,
    }
    assert.deepEqual(lib.resolvedIdList(plain, existing, "members"), ["new"])
    const plus = {
      requestInfo: () => ({ body: { "members+": ["x"] } }),
      record,
    }
    assert.deepEqual(lib.resolvedIdList(plus, existing, "members"), ["mod"])
    const none = { requestInfo: () => ({ body: {} }), record }
    assert.deepEqual(lib.resolvedIdList(none, existing, "members"), ["old"])
    const create = { record }
    assert.deepEqual(lib.resolvedIdList(create, null, "members"), ["mod"])
  })

  it("requestBody returns null when requestInfo throws (error)", () => {
    assert.equal(
      lib.requestBody({
        requestInfo() {
          throw new Error("no request")
        },
      }),
      null
    )
    assert.equal(lib.requestBody({ requestInfo: () => ({}) }), null)
    assert.equal(lib.requestBody({}), null)
  })

  it("does not export hasModifierKey (expected)", () => {
    assert.equal(lib.hasModifierKey, undefined)
  })
})

describe("assertMembershipInvariant", () => {
  it("accepts owners inside editors inside members (expected)", () => {
    const sets = lib.assertMembershipInvariant(["o"], ["o", "e"], ["o", "e", "m"], "create")
    assert.deepEqual(sets.owners, ["o"])
  })

  it("names create vs update when owners are empty (error)", () => {
    assert.throws(() => lib.assertMembershipInvariant([], [], [], "create"), /at least one owner/)
    assert.throws(
      () => lib.assertMembershipInvariant([], ["e"], ["e"], "update"),
      /cannot remove the last owner/
    )
  })

  it("rejects a broken inclusion (error)", () => {
    assert.throws(
      () => lib.assertMembershipInvariant(["o"], ["e"], ["e"], "create"),
      /invariant/
    )
  })
})

describe("previousMembers", () => {
  it("reads original members (expected)", () => {
    const record = {
      original() {
        return rec({ members: ["a", "b"] })
      },
    }
    assert.deepEqual(lib.previousMembers(record), ["a", "b"])
  })

  it("fails closed when original is missing (error)", () => {
    assert.throws(
      () =>
        lib.previousMembers({
          original() {
            throw new Error("gone")
          },
        }),
      /original\(\) failed/
    )
    assert.throws(
      () =>
        lib.previousMembers({
          original() {
            return null
          },
        }),
      /original\(\) empty/
    )
  })
})

describe("recomputeVisiblePeers", () => {
  it("writes sorted peers and skips a deleted user (expected, edge)", () => {
    const store = {
      scopes: {
        s1: { members: ["u1", "u2"] },
      },
      users: {
        u1: { id: "u1", visible_peers: [] },
        u2: { id: "u2", visible_peers: [] },
      },
    }
    const app = appOf(store)
    app.findRecordById = function (collection, id) {
      if (id === "u-missing") throw new Error("deleted")
      return appOf(store).findRecordById(collection, id)
    }
    lib.recomputeVisiblePeers(app, ["u1", "u2", "u-missing"])
    assert.deepEqual(store.users.u1.visible_peers, ["u2"])
    assert.deepEqual(store.users.u2.visible_peers, ["u1"])
  })

  it("falls back to save when saveNoValidate raises (error)", () => {
    const store = {
      scopes: { s1: rec({ members: ["u1"] }) },
      users: { u1: rec({ id: "u1", visible_peers: ["x"] }) },
    }
    const app = appOf(store)
    app.saveNoValidate = () => {
      throw new Error("validate")
    }
    lib.recomputeVisiblePeers(app, ["u1"])
    assert.equal((store._saved || []).length, 1)
  })

  it("returns when the id list is empty (boundary)", () => {
    lib.recomputeVisiblePeers(appOf({}), [])
  })
})

describe("userInMembers", () => {
  it("reports membership (expected)", () => {
    const store = {
      scopes: { s1: { members: ["u1"] } },
    }
    const app = appOf(store)
    assert.equal(lib.userInMembers(app, "s1", "u1"), true)
    assert.equal(lib.userInMembers(app, "s1", "u2"), false)
    assert.equal(lib.userInMembers(app, "", "u1"), false)
  })
})
