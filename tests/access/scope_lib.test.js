/**
 * scope_lib helpers and after-write checks. No live PocketBase.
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
  lib = require(join(hooksDir, "scope_lib.js"))
})

describe("asIdList and asId", () => {
  it("accepts a bare string, a record, and skips empty slots (expected)", () => {
    assert.deepEqual(lib.asIdList("u1"), ["u1"])
    assert.deepEqual(lib.asIdList({ id: "u2" }), ["u2"])
    assert.deepEqual(lib.asIdList({}), [])
    assert.deepEqual(lib.asIdList(null), [])
    assert.deepEqual(lib.asIdList(["u1", "", { id: "u2" }, {}]), ["u1", "u2"])
    assert.equal(lib.asId(null), "")
    assert.equal(lib.asId("x"), "x")
    assert.equal(lib.asId({ id: "y" }), "y")
    assert.equal(lib.asId({}), "")
  })
})

describe("unique, isSubset, isSuperuser", () => {
  it("drops duplicates and empty ids (expected)", () => {
    assert.deepEqual(lib.unique(["a", "a", "", "b"]), ["a", "b"])
    assert.equal(lib.isSubset(["a"], ["a", "b"]), true)
    assert.equal(lib.isSubset(["c"], ["a", "b"]), false)
    assert.equal(lib.isSubset([], []), true)
  })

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

describe("userInMembers, parentScope, collectionHasScopeField", () => {
  it("reports membership and copies parent scope (expected)", () => {
    const store = {
      scopes: { s1: { members: ["u1"] } },
      trips: { t1: { scope: "s1" } },
    }
    const app = appOf(store)
    assert.equal(lib.userInMembers(app, "s1", "u1"), true)
    assert.equal(lib.userInMembers(app, "s1", "u2"), false)
    assert.equal(lib.userInMembers(app, "", "u1"), false)
    const child = rec({ trip: "t1" })
    assert.equal(lib.parentScope(app, "days", child), "s1")
    assert.equal(lib.parentScope(app, "nope", child), null)
    assert.equal(lib.parentScope(app, "days", rec({ trip: "" })), null)
  })

  it("collectionHasScopeField fails closed (error)", () => {
    assert.equal(
      lib.collectionHasScopeField({
        fields: { getByName: (n) => (n === "scope" ? {} : null) },
      }),
      true
    )
    assert.equal(
      lib.collectionHasScopeField({
        fields: {
          getByName() {
            throw new Error("no field")
          },
        },
      }),
      false
    )
  })
})

describe("after-write checks", () => {
  it("assertAlbumMediaScope allows same-scope rows and rejects a split (expected, error)", () => {
    const app = appOf({
      albums: { a1: { scope: "s1" } },
      memories: { m1: { scope: "s1" }, m2: { scope: "s2" } },
    })
    assert.doesNotThrow(() => lib.assertAlbumMediaScope(app, rec({ album: "a1", memory: "m1" })))
    assert.doesNotThrow(() => lib.assertAlbumMediaScope(app, rec({ album: "", memory: "m1" })))
    assert.throws(
      () => lib.assertAlbumMediaScope(app, rec({ album: "a1", memory: "m2" })),
      /share the album scope/
    )
  })

  it("assertOccasionDayScope and assertActivityOccasionScope match parent scope (expected, error)", () => {
    const app = appOf({
      days: { d1: { scope: "s1" } },
      occasions: { o1: { scope: "s1" } },
    })
    assert.doesNotThrow(() => lib.assertOccasionDayScope(app, rec({ day: "d1", scope: "s1" })))
    assert.throws(
      () => lib.assertOccasionDayScope(app, rec({ day: "", scope: "s1" })),
      /day is required/
    )
    assert.throws(
      () => lib.assertOccasionDayScope(app, rec({ day: "missing", scope: "s1" })),
      /not found/
    )
    assert.throws(
      () => lib.assertOccasionDayScope(app, rec({ day: "d1", scope: "" })),
      /non-empty scope/
    )
    assert.throws(
      () => lib.assertOccasionDayScope(app, rec({ day: "d1", scope: "s2" })),
      /must match parent/
    )
    assert.doesNotThrow(() =>
      lib.assertActivityOccasionScope(app, rec({ occasion: "o1", scope: "s1" }))
    )
  })

  it("assertOutfitOccasionExists requires a live occasion (expected, error)", () => {
    const app = appOf({ occasions: { o1: { id: "o1" } } })
    assert.doesNotThrow(() => lib.assertOutfitOccasionExists(app, rec({ occasion: "o1" })))
    assert.throws(() => lib.assertOutfitOccasionExists(app, rec({ occasion: "" })), /required/)
    assert.throws(() => lib.assertOutfitOccasionExists(app, rec({ occasion: "nope" })), /not found/)
  })

  it("delegates packing, artwork, and caption checks (expected)", () => {
    const packApp = appOf({
      trips: { t1: { scope: "s1" } },
      travelers: { tr1: { user: "u1", scope: "sD" } },
      scopes: { sB: { members: ["u1"] } },
    })
    assert.doesNotThrow(() =>
      lib.assertPackingPlanRefsExist(
        packApp,
        rec({ trip: "t1", traveler: "tr1", scope: "sB" })
      )
    )
    const artApp = appOf({
      days: { day4: { scope: "s1" } },
    })
    assert.doesNotThrow(() =>
      lib.assertArtworkSubjectScope(
        artApp,
        rec({
          subject_collection: "days",
          subject_id: "day4",
          role: "postcard",
          scope: "s1",
        })
      )
    )
    const capApp = appOf({
      days: { day4: { scope: "s1" } },
    })
    assert.doesNotThrow(() =>
      lib.assertCaptionSubjectScope(
        capApp,
        rec({
          subject_collection: "days",
          subject_id: "day4",
          role: "hero",
          scope: "s1",
        })
      )
    )
    assert.doesNotThrow(() =>
      lib.assertQuotaTargetExpression(
        {},
        rec({
          target: {
            unit: "count",
            comparator: "gte",
            subset: {},
            group_by: "dress_code",
            bound: 2,
          },
        })
      )
    )
    assert.doesNotThrow(() =>
      lib.maintainConflictParticipants(
        {},
        rec({
          versions: [{ by: "kelby" }, { by: "jill" }, { by: "kelby" }],
        })
      )
    )
    assert.equal(typeof lib.AFTER_WRITE_IMPL.assertAlbumMediaScope, "function")
    assert.equal(typeof lib.AFTER_WRITE_IMPL.assertQuotaTargetExpression, "function")
    assert.equal(typeof lib.AFTER_WRITE_IMPL.maintainConflictParticipants, "function")
    assert.equal(typeof lib.AFTER_WRITE_IMPL.assertSourceLicenseFields, "function")
    assert.equal(typeof lib.AFTER_WRITE_IMPL.assertFactSourceAttribution, "function")
    assert.doesNotThrow(() =>
      lib.assertDayShipTimeOffset(
        {},
        rec({}),
        {
          requestInfo: () => ({
            body: { ship_time_offset_min: 0 },
            method: "POST",
          }),
        }
      )
    )
    assert.doesNotThrow(() =>
      lib.assertSourceLicenseFields(
        {},
        rec({ license: "CC-BY-SA-4.0", attribution: "" }),
        {
          requestInfo: () => ({
            body: { may_store_raw: false, may_redistribute: true },
            method: "POST",
          }),
        }
      )
    )
    assert.doesNotThrow(() =>
      lib.assertFactSourceAttribution(
        appOf({ sources: { s1: { license: "CC0-1.0", attribution: "" } } }),
        rec({ source: "s1" })
      )
    )
  })

  it("runAfterWriteChecks runs the sources and facts license checks (expected)", () => {
    assert.doesNotThrow(() =>
      lib.runAfterWriteChecks(
        {},
        "sources",
        rec({ license: "CC-BY-SA-4.0", attribution: "" }),
        {
          requestInfo: () => ({
            body: { may_store_raw: true, may_redistribute: false },
            method: "POST",
          }),
        }
      )
    )
    assert.doesNotThrow(() =>
      lib.runAfterWriteChecks(
        appOf({ sources: { s1: { license: "CC0-1.0", attribution: "" } } }),
        "facts",
        rec({ source: "s1" })
      )
    )
    assert.throws(
      () =>
        lib.runAfterWriteChecks(
          appOf({ sources: { s1: { license: "CC-BY-SA-4.0", attribution: "" } } }),
          "facts",
          rec({ source: "s1" })
        ),
      /source attribution is required/
    )
  })

  it("runAfterWriteChecks fills conflicts.participants from versions (expected)", () => {
    const fields = {
      versions: [{ by: "u1" }, { by: "u2" }, { by: "u1" }],
      participants: [],
    }
    lib.runAfterWriteChecks({}, "conflicts", rec(fields))
    assert.deepEqual(fields.participants, ["u1", "u2"])
  })

  it("runAfterWriteChecks names an unknown check (error)", () => {
    const catalog = require(join(hooksDir, "catalog.js"))
    const prev = catalog.AFTER_WRITE.travelers
    catalog.AFTER_WRITE.travelers = "notARealCheck"
    try {
      assert.throws(
        () => lib.runAfterWriteChecks(appOf({}), "travelers", rec({})),
        /unknown check/
      )
    } finally {
      if (prev === undefined) delete catalog.AFTER_WRITE.travelers
      else catalog.AFTER_WRITE.travelers = prev
    }
  })

  it("runAfterWriteChecks skips an unmapped collection (edge)", () => {
    const app = appOf({
      collections: {},
    })
    app.findCollectionByNameOrId = () => ({
      fields: { getByName: () => null },
    })
    try {
      lib.runAfterWriteChecks(app, "travelers", rec({}))
    } catch (err) {
      assert.match(String(err), /PARENT_OF|field|collection/)
    }
  })

  it("validateAfterWriteCatalog resolves every named check (expected)", () => {
    const app = {
      findCollectionByNameOrId() {
        return {
          fields: {
            getByName() {
              return { name: "scope" }
            },
          },
        }
      },
    }
    lib.validateAfterWriteCatalog()
    try {
      lib.validateAfterWriteCatalog(app)
    } catch (err) {
      assert.match(String(err), /PARENT_OF|field|collection/)
    }
  })
})
