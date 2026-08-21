/**
 * Pure scope membership and AFTER_WRITE helpers. A live PocketBase
 * write never loads this file into Node's coverage map.
 */
import { describe, it } from "node:test"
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
    this.name = "BadRequestError"
  }
}

globalThis.__hooks = hooksDir
globalThis.BadRequestError = BadRequestError

const lib = require(join(hooksDir, "scope_lib.js"))

function rec(fields) {
  return {
    id: fields.id,
    get(name) {
      return fields[name]
    },
    set(name, value) {
      fields[name] = value
    },
    original() {
      if (fields._originalThrow) throw new Error("original failed")
      if (fields._original === undefined) return rec(fields)
      if (fields._original === null) return null
      return rec(fields._original)
    },
  }
}

describe("scope_lib membership helpers", () => {
  it("asIdList accepts a bare id, a record, and mixed lists (expected)", () => {
    assert.deepEqual(lib.asIdList(null), [])
    assert.deepEqual(lib.asIdList(""), [])
    assert.deepEqual(lib.asIdList("u1"), ["u1"])
    assert.deepEqual(lib.asIdList({ id: "u2" }), ["u2"])
    assert.deepEqual(lib.asIdList({ name: "nope" }), [])
    assert.deepEqual(lib.asIdList(["u1", "", { id: "u2" }, { x: 1 }, null]), ["u1", "u2"])
  })

  it("unique and isSubset skip empties and report a missing id (edge)", () => {
    assert.deepEqual(lib.unique(["u1", "", "u1", "u2"]), ["u1", "u2"])
    assert.equal(lib.isSubset(["u1"], ["u1", "u2"]), true)
    assert.equal(lib.isSubset(["u3"], ["u1", "u2"]), false)
    assert.equal(lib.asId(null), "")
    assert.equal(lib.asId("u1"), "u1")
    assert.equal(lib.asId({ id: "u2" }), "u2")
    assert.equal(lib.asId({ name: "nope" }), "")
  })

  it("isSuperuser reads hasSuperuserAuth and fails closed (error)", () => {
    assert.equal(lib.isSuperuser({}), false)
    assert.equal(
      lib.isSuperuser({
        hasSuperuserAuth() {
          throw new Error("no auth context")
        },
      }),
      false
    )
    assert.equal(lib.isSuperuser({ hasSuperuserAuth: () => true }), true)
  })

  it("requestBody returns the body or null when the request is unreadable (boundary)", () => {
    assert.equal(lib.requestBody({}), null)
    assert.equal(
      lib.requestBody({
        requestInfo() {
          throw new Error("no request")
        },
      }),
      null
    )
    assert.equal(lib.requestBody({ requestInfo: () => ({}) }), null)
    assert.deepEqual(
      lib.requestBody({ requestInfo: () => ({ body: { members: ["u1"] } }) }),
      { members: ["u1"] }
    )
  })

  it("resolvedIdList prefers the body, then a modifier, then stored lists (expected)", () => {
    const existing = rec({ members: ["old"] })
    const record = rec({ members: ["mod"] })
    assert.deepEqual(
      lib.resolvedIdList(
        { requestInfo: () => ({ body: { members: ["body"] } }), record },
        existing,
        "members"
      ),
      ["body"]
    )
    assert.deepEqual(
      lib.resolvedIdList(
        { requestInfo: () => ({ body: { "members-": ["old"] } }), record },
        existing,
        "members"
      ),
      ["mod"]
    )
    assert.deepEqual(
      lib.resolvedIdList({ requestInfo: () => ({ body: {} }), record }, existing, "members"),
      ["old"]
    )
    assert.deepEqual(
      lib.resolvedIdList({ requestInfo: () => ({ body: {} }), record }, null, "members"),
      ["mod"]
    )
  })

  it("assertMembershipInvariant names create vs update and rejects a broken chain (error)", () => {
    assert.throws(
      () => lib.assertMembershipInvariant([], [], [], "create"),
      /at least one owner/
    )
    assert.throws(
      () => lib.assertMembershipInvariant([], [], [], "update"),
      /cannot remove the last owner/
    )
    assert.throws(
      () => lib.assertMembershipInvariant(["o1"], ["e1"], ["m1"], "update"),
      /owners ⊆ editors ⊆ members/
    )
    const sets = lib.assertMembershipInvariant(
      ["o1", "o1"],
      ["o1", "e1"],
      ["o1", "e1", "m1"],
      "create"
    )
    assert.deepEqual(sets.owners, ["o1"])
    assert.deepEqual(sets.editors, ["o1", "e1"])
  })
})

describe("scope_lib peer recompute", () => {
  it("previousMembers fails closed when original() is missing (error)", () => {
    assert.throws(() => lib.previousMembers(rec({ _originalThrow: true })), /original\(\) failed/)
    assert.throws(() => lib.previousMembers(rec({ _original: null })), /original\(\) empty/)
    assert.deepEqual(
      lib.previousMembers(rec({ members: ["u1"], _original: { members: ["u0"] } })),
      ["u0"]
    )
  })

  it("recomputeVisiblePeers skips a deleted user and falls back when saveNoValidate fails (expected)", () => {
    lib.recomputeVisiblePeers({ findAllRecords() { return [] } }, [])
    const saved = []
    const users = {
      u1: rec({ id: "u1", visible_peers: [] }),
    }
    const app = {
      findAllRecords() {
        return [rec({ members: ["u1", "u2"] })]
      },
      findRecordById(col, id) {
        if (id === "gone") throw new Error("deleted")
        if (!users[id]) throw new Error("missing " + id)
        return users[id]
      },
      saveNoValidate() {
        throw new Error("no validate path")
      },
      save(user) {
        saved.push(user.get("visible_peers").slice())
      },
    }
    lib.recomputeVisiblePeers(app, ["u1", "gone"])
    assert.deepEqual(saved, [["u2"]])
  })

  it("userInMembers and collectionHasScopeField fail closed (edge)", () => {
    assert.equal(lib.userInMembers({}, "", "u1"), false)
    const app = {
      findRecordById() {
        return rec({ members: ["u1"] })
      },
    }
    assert.equal(lib.userInMembers(app, "s1", "u1"), true)
    assert.equal(lib.userInMembers(app, "s1", "u9"), false)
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
    assert.equal(
      lib.collectionHasScopeField({
        fields: { getByName: () => ({ name: "scope" }) },
      }),
      true
    )
  })

  it("parentScope copies the parent scope when PARENT_OF names the collection (expected)", () => {
    const app = {
      findRecordById(col, id) {
        assert.equal(col, "trips")
        assert.equal(id, "trip1")
        return rec({ scope: "scopeA" })
      },
    }
    assert.equal(lib.parentScope(app, "days", rec({ trip: "trip1" })), "scopeA")
    assert.equal(lib.parentScope(app, "users", rec({ trip: "trip1" })), null)
    assert.equal(lib.parentScope(app, "days", rec({ trip: "" })), null)
  })
})

describe("scope_lib AFTER_WRITE checks", () => {
  it("assertAlbumMediaScope rejects a cross-scope memory (error)", () => {
    lib.assertAlbumMediaScope({}, rec({ album: "", memory: "m1" }))
    const app = {
      findRecordById(col) {
        return rec({ scope: col === "albums" ? "a" : "b" })
      },
    }
    assert.throws(
      () => lib.assertAlbumMediaScope(app, rec({ album: "al1", memory: "m1" })),
      /share the album scope/
    )
    const same = {
      findRecordById() {
        return rec({ scope: "s1" })
      },
    }
    lib.assertAlbumMediaScope(same, rec({ album: "al1", memory: "m1" }))
  })

  it("assertChildParentScopeEqual requires both scopes and matching ids (error)", () => {
    assert.throws(
      () => lib.assertOccasionDayScope({}, rec({ day: "" })),
      /day is required/
    )
    assert.throws(
      () =>
        lib.assertOccasionDayScope(
          {
            findRecordById() {
              throw new Error("missing")
            },
          },
          rec({ day: "d1" })
        ),
      /day not found/
    )
    assert.throws(
      () =>
        lib.assertActivityOccasionScope(
          {
            findRecordById() {
              return rec({ scope: "" })
            },
          },
          rec({ occasion: "o1", scope: "" })
        ),
      /non-empty scope/
    )
    assert.throws(
      () =>
        lib.assertOccasionDayScope(
          {
            findRecordById() {
              return rec({ scope: "parent" })
            },
          },
          rec({ day: "d1", scope: "child" })
        ),
      /must match parent scope/
    )
    lib.assertOccasionDayScope(
      {
        findRecordById() {
          return rec({ scope: "s1" })
        },
      },
      rec({ day: "d1", scope: "s1" })
    )
  })

  it("assertOutfitOccasionExists requires a live occasion (error)", () => {
    assert.throws(() => lib.assertOutfitOccasionExists({}, rec({ occasion: "" })), /required/)
    assert.throws(
      () =>
        lib.assertOutfitOccasionExists(
          {
            findRecordById() {
              throw new Error("missing")
            },
          },
          rec({ occasion: "gone" })
        ),
      /not found/
    )
    lib.assertOutfitOccasionExists(
      {
        findRecordById() {
          return rec({ id: "o1" })
        },
      },
      rec({ occasion: "o1" })
    )
  })

  it("runAfterWriteChecks no-ops an unknown collection and runs a named check (expected)", () => {
    const app = {
      findCollectionByNameOrId() {
        throw new Error("schema not ready")
      },
    }
    lib.runAfterWriteChecks(app, "trips", rec({}))
    assert.throws(
      () => lib.runAfterWriteChecks(app, "outfits", rec({ occasion: "" })),
      /outfit.occasion is required/
    )
  })

  it("validateAfterWriteCatalog rejects an unknown check name (error)", () => {
    lib.validateAfterWriteCatalog(null)
    const app = {
      findCollectionByNameOrId() {
        throw new Error("schema not ready")
      },
    }
    lib.validateAfterWriteCatalog(app)
    const catalog = require(`${hooksDir}/catalog.js`)
    const orig = catalog.AFTER_WRITE.album_media
    catalog.AFTER_WRITE.album_media = "noSuchFn"
    try {
      assert.throws(() => lib.validateAfterWriteCatalog(null), /unknown check/)
    } finally {
      catalog.AFTER_WRITE.album_media = orig
    }
  })
})
