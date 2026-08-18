/**
 * Access kernel decisions. No live PocketBase.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

let lib

before(() => {
  globalThis.__hooks = hooksDir
  lib = require(join(hooksDir, "access/access_lib.js"))
})

describe("membership math and visibility", () => {
  it("asIdList and unique drop empty and duplicate ids (expected)", () => {
    assert.deepEqual(lib.asIdList("u1"), ["u1"])
    assert.deepEqual(lib.asIdList({ id: "u2" }), ["u2"])
    assert.deepEqual(lib.asIdList({}), [])
    assert.deepEqual(lib.unique(["a", "a", "", "b"]), ["a", "b"])
    assert.equal(lib.isSubset(["a"], ["a", "b"]), true)
    assert.equal(lib.isSubset(["c"], ["a", "b"]), false)
    assert.equal(lib.asId(null), "")
    assert.equal(lib.asId("x"), "x")
    assert.equal(lib.asId({ id: "y" }), "y")
    assert.equal(lib.asId({}), "")
  })

  it("visibilitySet is the unique member list (expected)", () => {
    assert.deepEqual(lib.visibilitySet(["u1", "u1", "", { id: "u2" }]), ["u1", "u2"])
    assert.deepEqual(lib.visibilitySet(null), [])
  })

  it("membershipHolds requires owners inside editors inside members (error)", () => {
    assert.equal(lib.membershipHolds(["o"], ["o", "e"], ["o", "e", "m"]), true)
    assert.equal(lib.membershipHolds([], ["e"], ["e"]), false)
    assert.equal(lib.membershipHolds(["o"], ["e"], ["e"]), false)
  })
})

describe("collection skip gate", () => {
  it("skips scopes, users, and underscore collections (edge)", () => {
    assert.equal(lib.shouldSkipCollection("scopes"), true)
    assert.equal(lib.shouldSkipCollection("users"), true)
    assert.equal(lib.shouldSkipCollection("_superusers"), true)
    assert.equal(lib.shouldSkipCollection("days"), false)
    assert.equal(lib.shouldSkipCollection("places"), false)
    assert.equal(lib.shouldSkipCollection(""), true)
    assert.equal(lib.shouldSkipCollection(null), true)
  })

  it("scopedCollectionNames matches every T1–T4 define() collection (expected)", () => {
    const { readdirSync, readFileSync } = require("node:fs")
    const dir = join(root, "pb/pb_migrations")
    const fromDefine = []
    const seen = {}
    for (const file of readdirSync(dir).sort()) {
      if (!file.endsWith(".js")) continue
      const text = readFileSync(join(dir, file), "utf8")
      const re = /define\(app, users, scopes, "([a-z_]+)", "(T\d)"/g
      let m
      while ((m = re.exec(text))) {
        if (m[2] === "T5" || seen[m[1]]) continue
        seen[m[1]] = true
        fromDefine.push(m[1])
      }
    }
    assert.deepEqual(lib.scopedCollectionNames().slice().sort(), fromDefine.slice().sort())
    assert.equal(lib.scopedCollectionNames().includes("places"), false)
    assert.equal(lib.scopedCollectionNames().includes("users"), false)
  })

  it("eventCollection reads record.collection, then e.collection (edge)", () => {
    const col = { name: "days" }
    assert.equal(lib.eventCollection(null), null)
    assert.equal(lib.eventCollection({}), null)
    assert.equal(
      lib.eventCollection({
        record: {
          collection() {
            return col
          },
        },
      }),
      col
    )
    assert.equal(
      lib.eventCollection({
        record: {
          collection() {
            throw new Error("no collection")
          },
        },
        collection: col,
      }),
      col
    )
    assert.equal(lib.eventCollection({ record: { collection: col } }), col)
    assert.equal(lib.eventCollection({ collection: col }), col)
    assert.equal(
      lib.collectionName({
        record: {
          tableName() {
            return "days"
          },
        },
      }),
      "days"
    )
    assert.equal(lib.collectionName({ collection: col }), "days")
    assert.equal(lib.collectionName({}), "")
    assert.equal(
      lib.collectionName({
        collection: {
          get(n) {
            return n === "name" ? "days" : ""
          },
        },
      }),
      "days"
    )
    assert.equal(
      lib.collectionName({
        record: {
          hookTags() {
            return ["colid", "days"]
          },
        },
      }),
      "days"
    )
    assert.equal(
      lib.collectionName({
        record: {
          hookTags() {
            return ["days"]
          },
        },
      }),
      "days"
    )
    assert.equal(
      lib.collectionName({
        record: {
          hookTags() {
            throw new Error("no tags")
          },
          tableName() {
            throw new Error("no table")
          },
        },
      }),
      ""
    )
    assert.equal(
      lib.collectionName({
        collection: {
          get() {
            throw new Error("no name")
          },
        },
      }),
      ""
    )
    assert.equal(lib.collectionName({ collection: { id: "x" } }), "")
    assert.equal(lib.collectionName({ record: { hookTags() { return [] } } }), "")
    assert.equal(
      lib.collectionName({
        record: {
          hookTags() {
            return ["pbc_3142635823"]
          },
        },
      }),
      ""
    )
    assert.equal(
      lib.eventCollection({
        record: {
          collection() {
            return null
          },
        },
        collection: col,
      }),
      col
    )
  })

  it("skipEvent skips a collection with no scope field (edge)", () => {
    const noScope = {
      name: "places",
      fields: {
        getByName() {
          throw new Error("no scope")
        },
      },
    }
    const hasScope = {
      name: "days",
      fields: { getByName: (n) => (n === "scope" ? {} : null) },
    }
    function hasScopeField(col) {
      try {
        return !!col.fields.getByName("scope")
      } catch (err) {
        return false
      }
    }
    assert.equal(lib.skipEvent(noScope, hasScopeField), true)
    assert.equal(lib.skipEvent(hasScope, hasScopeField), false)
    assert.equal(lib.skipEvent({ name: "users" }, hasScopeField), true)
    assert.equal(lib.skipEvent(null, hasScopeField), false)
    assert.equal(lib.skipEvent(hasScope, null), false)
  })
})

describe("scope stamping decision", () => {
  it("stamps the parent scope when a parent exists (expected)", () => {
    const out = lib.decideCreate({
      parentScope: "s1",
      explicitScope: "client",
      createdBy: "u1",
    })
    assert.equal(out.ok, true)
    assert.equal(out.scope, "s1")
    assert.equal(out.createdBy, "u1")
  })

  it("keeps an explicit member scope when there is no parent (expected)", () => {
    const out = lib.decideCreate({
      parentScope: "",
      explicitScope: "s2",
      createdBy: "u1",
    })
    assert.equal(out.ok, true)
    assert.equal(out.scope, "s2")
  })

  it("refuses a create with no scope and no parent (error)", () => {
    const out = lib.decideCreate({
      parentScope: "",
      explicitScope: "",
      createdBy: "u1",
    })
    assert.equal(out.ok, false)
    assert.match(out.error, /scope is required/)
  })

  it("refuses a create with no users created_by (error)", () => {
    const out = lib.decideCreate({
      parentScope: "s1",
      explicitScope: "",
      createdBy: "",
    })
    assert.equal(out.ok, false)
    assert.match(out.error, /created_by/)
    assert.equal(lib.decideCreate().ok, false)
    assert.equal(lib.decideCreate({ createdBy: null, explicitScope: "s1" }).ok, false)
    assert.equal(lib.decideCreate({ createdBy: undefined, explicitScope: "s1" }).ok, false)
    assert.equal(lib.decideCreate({ createdBy: "u1", explicitScope: null }).ok, false)
    assert.equal(lib.decideCreate({ createdBy: "u1", explicitScope: undefined }).ok, false)
  })

  it("throws a create refusal unless Get() is an unread relation (error)", () => {
    const refused = { ok: false, error: "scope is required" }
    assert.equal(lib.createShouldThrow({ ok: true }, "", "u1"), false)
    assert.equal(lib.createShouldThrow(refused, "", "u1"), true)
    assert.equal(lib.createShouldThrow(refused, null, "u1"), true)
    assert.equal(lib.createShouldThrow(refused, undefined, "u1"), true)
    assert.equal(lib.createShouldThrow(refused, "s1", null), true)
    assert.equal(lib.createShouldThrow(refused, "s1", undefined), true)
    assert.equal(lib.createShouldThrow(refused, { relation: true }, "u1"), false)
    assert.equal(lib.createShouldThrow(refused, "s1", { relation: true }), false)
    assert.equal(lib.createShouldThrow(null, "", "u1"), true)
    assert.equal(lib.isUnreadRelation({ relation: true }), true)
    assert.equal(lib.isUnreadRelation({ id: "s1" }), false)
    assert.equal(lib.isUnreadRelation("s1"), false)
    assert.equal(lib.isUnreadRelation(null), false)
    assert.equal(lib.isUnreadRelation([]), false)
  })
})

describe("immutability decision", () => {
  it("restores the stored scope when the write omits it (expected)", () => {
    const out = lib.decideUpdate({
      oldScope: "s1",
      newScope: "",
      oldCreatedBy: "u1",
    })
    assert.equal(out.ok, true)
    assert.equal(out.scope, "s1")
    assert.equal(out.createdBy, "u1")
  })

  it("refuses a scope change, including for a superuser (error)", () => {
    const out = lib.decideUpdate({
      oldScope: "s1",
      newScope: "s2",
      oldCreatedBy: "u1",
      isSuperuser: true,
    })
    assert.equal(out.ok, false)
    assert.match(out.error, /cannot be changed/)
  })

  it("refuses an update when the stored scope is empty (error)", () => {
    const out = lib.decideUpdate({
      oldScope: "",
      newScope: "s1",
      collectionName: "days",
      recordId: "d1",
    })
    assert.equal(out.ok, false)
    assert.match(out.error, /stored scope is empty/)
    assert.match(out.error, /days\/d1/)
    const bare = lib.decideUpdate()
    assert.equal(bare.ok, false)
    assert.match(bare.error, /stored scope is empty on record/)
  })
})

describe("delete admission", () => {
  it("admits a scoped delete so the hook can fire (expected)", () => {
    const out = lib.decideDelete({ collectionName: "days" })
    assert.equal(out.admit, true)
    assert.equal(out.skip, false)
  })

  it("admits a skipped collection without blocking (edge)", () => {
    const out = lib.decideDelete({ collectionName: "users", skip: true })
    assert.equal(out.admit, true)
    assert.equal(out.skip, true)
    const bare = lib.decideDelete()
    assert.equal(bare.admit, true)
    assert.equal(bare.skip, false)
  })
})
