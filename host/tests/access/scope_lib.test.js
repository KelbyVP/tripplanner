/**
 * Pure scope membership and AFTER_WRITE helpers (no PocketBase I/O).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

class BadRequestError extends Error {
  constructor(msg) {
    super(msg)
    this.name = "BadRequestError"
  }
}

class NotFoundError extends Error {
  constructor(msg) {
    super(msg)
    this.name = "NotFoundError"
  }
}

globalThis.__hooks = hooksDir
globalThis.BadRequestError = BadRequestError
globalThis.NotFoundError = NotFoundError

const lib = require(join(hooksDir, "shared/scope_lib.js"))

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

describe("scope_lib access kernel (Plane 1)", () => {
  function col(name, scoped) {
    return {
      name,
      fields: {
        getByName(field) {
          if (field === "scope" && scoped) return { name: "scope" }
          throw new Error("no field " + field)
        },
      },
    }
  }

  function modelRecord(collectionName, fields, scoped) {
    const r = rec(fields)
    r.collection = () => col(collectionName, scoped !== false)
    return r
  }

  it("kernelSkips holds scopes, users and every system collection (boundary)", () => {
    assert.equal(lib.kernelSkips("scopes"), true)
    assert.equal(lib.kernelSkips("users"), true)
    assert.equal(lib.kernelSkips("_superusers"), true)
    assert.equal(lib.kernelSkips("tasks"), false)
  })

  it("kernelCollection names a scoped collection and skips the rest (expected)", () => {
    assert.equal(lib.kernelCollection(modelRecord("tasks", { id: "t1" })), "tasks")
    assert.equal(lib.kernelCollection(modelRecord("users", { id: "u1" })), "")
    assert.equal(
      lib.kernelCollection(modelRecord("notice_log", { id: "n1" }, false)),
      "",
      "a collection with no scope field is not the kernel's"
    )
  })

  it("applyCreateScope copies a parent scope down and refuses an orphan (error)", () => {
    const app = {
      findRecordById() {
        return rec({ scope: "scopeA" })
      },
    }
    const child = rec({ trip: "trip1" })
    assert.equal(lib.applyCreateScope(app, "days", child), "scopeA")
    assert.equal(child.get("scope"), "scopeA")

    // No PARENT_OF row: the record must carry its own scope.
    assert.equal(lib.applyCreateScope(app, "trips", rec({ scope: "scopeB" })), "scopeB")
    assert.throws(
      () => lib.applyCreateScope(app, "trips", rec({})),
      /scope is required/,
      "an unscoped row must not commit (I5)"
    )
  })

  it("applyUpdateScope holds scope immutable and restores created_by (expected)", () => {
    const app = {
      findRecordById() {
        return rec({ scope: "scopeA", created_by: "u1" })
      },
    }
    const changed = rec({ id: "r1", scope: "scopeD", created_by: "u9" })
    assert.throws(
      () => lib.applyUpdateScope(app, "tasks", changed),
      /scope cannot be changed after create/,
      "contract 6.2: superuser included"
    )
    const kept = rec({ id: "r1", created_by: "u9" })
    assert.equal(lib.applyUpdateScope(app, "tasks", kept), "scopeA")
    assert.equal(kept.get("scope"), "scopeA")
    assert.equal(kept.get("created_by"), "u1", "contract 6.3: created_by is server-owned")
  })

  it("applyUpdateScope keeps an author-less row author-less (edge)", () => {
    const app = {
      findRecordById() {
        return rec({ scope: "scopeA", created_by: "" })
      },
    }
    const row = rec({ id: "r1", created_by: "u9" })
    lib.applyUpdateScope(app, "tasks", row)
    assert.equal(row.get("created_by"), "u9", "nothing stored means nothing to restore")
  })

  it("applyUpdateScope fails closed on a lookup failure and on a corrupt row (error)", () => {
    assert.throws(
      () =>
        lib.applyUpdateScope(
          {
            findRecordById() {
              throw new Error("database is locked")
            },
          },
          "tasks",
          rec({ id: "r1" })
        ),
      /record not found/,
      "swallowing the lookup skipped immutability, the created_by restore and AFTER_WRITE"
    )
    assert.throws(
      () =>
        lib.applyUpdateScope(
          {
            findRecordById() {
              return rec({ scope: "" })
            },
          },
          "tasks",
          rec({ id: "r1", scope: "scopeD" })
        ),
      /stored scope is empty/,
      "this path has no membership check, unlike create"
    )
  })

  it("assertDeleteAdmission admits a scoped row and refuses a scope-less one (C24)", () => {
    assert.equal(lib.assertDeleteAdmission({}, "tasks", rec({ id: "t1", scope: "scopeA" })), "scopeA")
    assert.throws(
      () => lib.assertDeleteAdmission({}, "tasks", rec({ id: "t1", scope: "" })),
      /refusing to delete/,
      "a delete is a write; it fails closed like every other write path"
    )
  })
})
