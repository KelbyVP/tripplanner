/**
 * Model hooks stamp scope, refuse a scope change, and run after-write
 * checks on app.save(). Delete hooks fire for app.delete().
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readdirSync, readFileSync } from "node:fs"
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
class NotFoundError extends ApiError {
  constructor(msg) {
    super(msg)
    this.name = "NotFoundError"
  }
}

const registered = {
  create: [],
  update: [],
  delete: [],
}

function collect(list) {
  return function (handler) {
    const tags = Array.prototype.slice.call(arguments, 1)
    list.push({ handler, tags })
  }
}

globalThis.__hooks = hooksDir
globalThis.BadRequestError = BadRequestError
globalThis.ForbiddenError = ForbiddenError
globalThis.NotFoundError = NotFoundError
globalThis.onRecordCreate = collect(registered.create)
globalThis.onRecordUpdate = collect(registered.update)
globalThis.onRecordDelete = collect(registered.delete)

require(join(hooksDir, "access/access.pb.js"))

/** T1–T4 collections from define() calls. T5 has no scope field. */
function scopedCollectionNames() {
  const dir = join(root, "pb/pb_migrations")
  const names = []
  const seen = {}
  for (const file of readdirSync(dir).sort()) {
    if (!file.endsWith(".js")) continue
    const text = readFileSync(join(dir, file), "utf8")
    const re = /define\(app, users, scopes, "([a-z_]+)", "(T\d)"/g
    let m
    while ((m = re.exec(text))) {
      if (m[2] === "T5" || seen[m[1]]) continue
      seen[m[1]] = true
      names.push(m[1])
    }
  }
  return names
}

function scopedCollection(name) {
  return {
    name,
    fields: {
      getByName(field) {
        if (field === "scope") return { name: "scope" }
        throw new Error("no field " + field)
      },
    },
  }
}

function unscopedCollection(name) {
  return {
    name,
    fields: {
      getByName() {
        throw new Error("no scope")
      },
    },
  }
}

function rec(fields, collection) {
  const data = { ...fields }
  return {
    id: data.id,
    get(name) {
      return data[name]
    },
    set(name, value) {
      data[name] = value
    },
    collection() {
      return collection
    },
    data,
  }
}

function modelEvent(fields, collection, appOver) {
  const col = collection || scopedCollection(fields._collection || "days")
  const record = rec(fields, col)
  const calls = { next: 0 }
  const e = {
    record,
    app: Object.assign(
      {
        findRecordById() {
          throw new Error("missing")
        },
      },
      appOver || {}
    ),
    next() {
      calls.next++
    },
  }
  return { e, record, calls, col }
}

function handlers(list) {
  return list.map((r) => r.handler)
}

function handlerFor(list, name) {
  const entry =
    list.find((r) => r.tags.indexOf(name) >= 0) ||
    list.find((r) => r.tags.length === 0)
  assert.ok(entry, "missing hook for " + name)
  return entry.handler
}

describe("access model hooks register for app.save and app.delete", () => {
  it("registers tagged create, update, and delete hooks (expected)", () => {
    assert.ok(registered.create.length > 0, "app.save() only reaches onRecordCreate")
    assert.ok(registered.update.length > 0, "app.save() only reaches onRecordUpdate")
    assert.ok(registered.delete.length > 0, "app.delete() only reaches onRecordDelete")
    const access = require(join(hooksDir, "access/access_lib.js"))
    const names = access.scopedCollectionNames()
    assert.equal(registered.create.length, 1)
    assert.equal(registered.update.length, 1)
    assert.equal(registered.delete.length, 1)
    assert.deepEqual(registered.create[0].tags, names)
    assert.deepEqual(registered.update[0].tags, names)
    assert.deepEqual(registered.delete[0].tags, names)
    const before = registered.create.length
    require(join(hooksDir, "access.pb.js"))
    require(join(hooksDir, "access/access.pb.js")).register()
    assert.equal(registered.create.length, before)
  })

  it("continues when the record cannot name its collection (edge)", () => {
    let nexted = 0
    const e = {
      record: {
        get() {
          return ""
        },
        set() {},
      },
      next() {
        nexted++
      },
    }
    handlerFor(registered.create, "trips")(e)
    assert.equal(nexted, 1)
  })
})

describe("create via the model hook stamps scope", () => {
  it("stamps parent scope for each scoped collection (expected)", () => {
    const names = scopedCollectionNames()
    assert.ok(names.length > 10, "discover scoped collections from define()")
    assert.ok(names.includes("days"))
    assert.ok(names.includes("tasks"))
    assert.equal(names.includes("places"), false)
    const after = []
    const scopeLib = require(join(hooksDir, "dispatch_lib.js"))
    const orig = scopeLib.runAfterWriteChecks
    scopeLib.runAfterWriteChecks = function (app, name, record) {
      after.push(name)
    }
    try {
      for (const name of names) {
        const ctx = modelEvent(
          { trip: "", day: "", occasion: "", album: "", pack: "", device: "", traveler: "", scope: "s1", created_by: "u1" },
          scopedCollection(name)
        )
        handlerFor(registered.create, name)(ctx.e)
        assert.equal(ctx.record.data.scope, "s1", name)
        assert.equal(ctx.calls.next, 1, name)
      }
    } finally {
      scopeLib.runAfterWriteChecks = orig
    }
    assert.deepEqual(after.sort(), names.slice().sort())
  })

  it("stamps scope from the parent trip on a day create (expected)", () => {
    const ctx = modelEvent(
      { trip: "t1", scope: "", created_by: "u1" },
      scopedCollection("days"),
      {
        findRecordById(col, id) {
          if (col === "trips" && id === "t1") return rec({ scope: "s1" })
          throw new Error("missing " + col)
        },
      }
    )
    handlerFor(registered.create, "days")(ctx.e)
    assert.equal(ctx.record.data.scope, "s1")
    assert.equal(ctx.calls.next, 1)
  })

  it("refuses a create without scope and without parent (error)", () => {
    const ctx = modelEvent(
      { scope: "", created_by: "u1" },
      scopedCollection("trips")
    )
    assert.throws(() => handlerFor(registered.create, "trips")(ctx.e), /scope is required/)
    assert.equal(ctx.calls.next, 0)
  })

  it("resolves the collection from hookTags when collection() is absent (edge)", () => {
    const fields = { scope: "s1", created_by: "u1" }
    const col = scopedCollection("trips")
    const e = {
      record: {
        get(name) {
          return fields[name]
        },
        set(name, value) {
          fields[name] = value
        },
        hookTags() {
          return ["idtrips", "trips"]
        },
      },
      app: {
        findCollectionByNameOrId(name) {
          assert.equal(name, "trips")
          return col
        },
        findRecordById() {
          throw new Error("missing")
        },
      },
      next() {},
    }
    const scopeLib = require(join(hooksDir, "dispatch_lib.js"))
    const orig = scopeLib.runAfterWriteChecks
    scopeLib.runAfterWriteChecks = function () {}
    try {
      handlerFor(registered.create, "trips")(e)
    } finally {
      scopeLib.runAfterWriteChecks = orig
    }
    assert.equal(fields.scope, "s1")
  })

  it("refuses a create that has no users created_by (error)", () => {
    const ctx = modelEvent(
      { scope: "s1", created_by: "" },
      scopedCollection("trips")
    )
    assert.throws(() => handlerFor(registered.create, "trips")(ctx.e), /created_by/)
    assert.equal(ctx.calls.next, 0)
  })

  it("refuses a create when scope or created_by is null or undefined (error)", () => {
    for (const missing of [null, undefined]) {
      const noScope = modelEvent(
        { scope: missing, created_by: "u1" },
        scopedCollection("trips")
      )
      assert.throws(
        () => handlerFor(registered.create, "trips")(noScope.e),
        /scope is required/
      )
      assert.equal(noScope.calls.next, 0)

      const noAuthor = modelEvent(
        { scope: "s1", created_by: missing },
        scopedCollection("trips")
      )
      assert.throws(
        () => handlerFor(registered.create, "trips")(noAuthor.e),
        /created_by/
      )
      assert.equal(noAuthor.calls.next, 0)
    }
  })

  it("does not swallow a PocketBase ApiError that has no name (error)", () => {
    const Orig = globalThis.BadRequestError
    function ApiError(msg) {
      this.code = 400
      this.message = msg
      this.data = {}
      this.value = msg
    }
    globalThis.BadRequestError = ApiError
    try {
      const ctx = modelEvent(
        { scope: null, created_by: "u1" },
        scopedCollection("trips")
      )
      assert.throws(
        () => handlerFor(registered.create, "trips")(ctx.e),
        (err) => err && err.code === 400 && /scope is required/.test(err.message)
      )
      assert.equal(ctx.calls.next, 0)
    } finally {
      globalThis.BadRequestError = Orig
    }
  })

  it("refuses a parent lookup failure (error)", () => {
    const ctx = modelEvent(
      { trip: "t1", scope: "s1", created_by: "u1" },
      scopedCollection("days"),
      {
        findRecordById() {
          throw new Error("database locked")
        },
      }
    )
    assert.throws(() => handlerFor(registered.create, "days")(ctx.e), /database locked/)
    assert.equal(ctx.calls.next, 0)
  })

  it("continues when created_by is an unread relation object (edge)", () => {
    const ctx = modelEvent(
      { scope: { relation: true }, created_by: { relation: true } },
      scopedCollection("trips")
    )
    handlerFor(registered.create, "trips")(ctx.e)
    assert.equal(ctx.calls.next, 1)
  })
})

describe("update via the model hook is immutable", () => {
  it("refuses a scope change, including for a superuser (error)", () => {
    const names = scopedCollectionNames()
    for (const name of names) {
      const existing = rec({ scope: "s1", created_by: "u1" })
      const ctx = modelEvent(
        { id: "row1", scope: "s2", created_by: "u1" },
        scopedCollection(name),
        {
          findRecordById() {
            return existing
          },
        }
      )
      ctx.e.hasSuperuserAuth = () => true
      assert.throws(
        () => handlerFor(registered.update, name)(ctx.e),
        /cannot be changed/,
        name
      )
      assert.equal(ctx.calls.next, 0, name)
    }
  })

  it("restores created_by and keeps the stored scope (expected)", () => {
    const existing = rec({ scope: "s1", created_by: "u1" })
    const ctx = modelEvent(
      { id: "d1", scope: "s1", created_by: "hacker" },
      scopedCollection("days"),
      {
        findRecordById() {
          return existing
        },
      }
    )
    const scopeLib = require(join(hooksDir, "dispatch_lib.js"))
    const orig = scopeLib.runAfterWriteChecks
    scopeLib.runAfterWriteChecks = function () {}
    try {
      handlerFor(registered.update, "days")(ctx.e)
    } finally {
      scopeLib.runAfterWriteChecks = orig
    }
    assert.equal(ctx.record.data.scope, "s1")
    assert.equal(ctx.record.data.created_by, "u1")
    assert.equal(ctx.calls.next, 1)

    const emptyAuthor = rec({ scope: "s1", created_by: "" })
    const keep = modelEvent(
      { id: "d2", scope: "s1", created_by: "hacker" },
      scopedCollection("days"),
      {
        findRecordById() {
          return emptyAuthor
        },
      }
    )
    handlerFor(registered.update, "days")(keep.e)
    assert.equal(keep.record.data.created_by, "hacker")
  })

  it("refuses an update when the stored scope is empty (error)", () => {
    const ctx = modelEvent(
      { id: "d1", scope: "s1", created_by: "u1" },
      scopedCollection("days"),
      {
        findRecordById() {
          return rec({ scope: "", created_by: "u1" })
        },
      }
    )
    assert.throws(() => handlerFor(registered.update, "days")(ctx.e), /stored scope is empty/)
    assert.equal(ctx.calls.next, 0)
  })

  it("refuses a missing row fail-closed (error)", () => {
    const ctx = modelEvent({ id: "gone", scope: "s1", created_by: "u1" }, scopedCollection("days"))
    assert.throws(() => handlerFor(registered.update, "days")(ctx.e), /record not found/)
    assert.equal(ctx.calls.next, 0)
  })

  it("fail-closes findRecordById on sql no rows and on a lock (error)", () => {
    for (const msg of ["sql: no rows in result set", "database locked"]) {
      const ctx = modelEvent(
        { id: "d1", scope: "s1", created_by: "u1" },
        scopedCollection("days"),
        {
          findRecordById() {
            throw new Error(msg)
          },
        }
      )
      assert.throws(() => handlerFor(registered.update, "days")(ctx.e), /record not found/)
      assert.equal(ctx.calls.next, 0, msg)
    }
  })

  it("does not swallow an after-write error on update (error)", () => {
    const existing = rec({ scope: "s1", created_by: "u1" })
    const ctx = modelEvent(
      { id: "d1", scope: "s1", created_by: "u1" },
      scopedCollection("days"),
      {
        findRecordById() {
          return existing
        },
      }
    )
    const scopeLib = require(join(hooksDir, "dispatch_lib.js"))
    const orig = scopeLib.runAfterWriteChecks
    scopeLib.runAfterWriteChecks = function () {
      throw new Error("check failed")
    }
    try {
      assert.throws(() => handlerFor(registered.update, "days")(ctx.e), /check failed/)
    } finally {
      scopeLib.runAfterWriteChecks = orig
    }
    assert.equal(ctx.calls.next, 0)
  })
})

describe("after-write checks run on the model path", () => {
  it("runs the occasions AFTER_WRITE check after stamping (expected)", () => {
    const ctx = modelEvent(
      { day: "d1", scope: "", created_by: "u1" },
      scopedCollection("occasions"),
      {
        findRecordById(col, id) {
          if (col === "days" && id === "d1") return rec({ scope: "s1" })
          throw new Error("missing " + col)
        },
      }
    )
    handlerFor(registered.create, "occasions")(ctx.e)
    assert.equal(ctx.record.data.scope, "s1")
    assert.equal(ctx.calls.next, 1)
  })

  it("refuses an occasion whose day is missing (error)", () => {
    const ctx = modelEvent(
      { day: "", scope: "s1", created_by: "u1" },
      scopedCollection("occasions")
    )
    assert.throws(
      () => handlerFor(registered.create, "occasions")(ctx.e),
      /occasion\.day is required/
    )
    assert.equal(ctx.calls.next, 0)
  })
})

describe("delete hook fires for a scoped collection", () => {
  it("calls next for every scoped collection (expected)", () => {
    const names = scopedCollectionNames()
    for (const name of names) {
      const ctx = modelEvent({ id: "row1", scope: "s1" }, scopedCollection(name))
      handlerFor(registered.delete, name)(ctx.e)
      assert.equal(ctx.calls.next, 1, name)
    }
  })

})

describe("unscoped collections are skipped", () => {
  it("skips users, scopes, T5 places, and underscore internals (edge)", () => {
    const skipped = [
      unscopedCollection("users"),
      unscopedCollection("scopes"),
      unscopedCollection("places"),
      unscopedCollection("_superusers"),
    ]
    for (const col of skipped) {
      const ctx = modelEvent({ scope: "", created_by: "" }, col)
      for (const h of handlers(registered.create)) h(ctx.e)
      for (const h of handlers(registered.update)) h(ctx.e)
      for (const h of handlers(registered.delete)) h(ctx.e)
      assert.equal(ctx.record.data.scope, "", col.name)
      assert.equal(
        ctx.calls.next,
        handlers(registered.create).length +
          handlers(registered.update).length +
          handlers(registered.delete).length,
        col.name
      )
    }
  })
})

describe("engine save sites carry no hand-copied stamp", () => {
  it("remaining app.save and app.delete sites do not copy the kernel (boundary)", () => {
    const files = [
      "pb/pb_hooks/reminders_eval.pb.js",
      "pb/pb_hooks/reminders_eval_lib.js",
      "pb/pb_hooks/reminders_deliver.pb.js",
      "pb/pb_hooks/pipeline/enqueue.js",
      "pb/pb_hooks/artwork_prompt_lib.js",
      "pb/pb_hooks/sync_push_lib.js",
      "pb/pb_hooks/register_lib.js",
    ]
    const forbidden = /scope cannot be changed after create|stored scope is empty|runAfterWriteChecks/
    const hits = []
    for (const rel of files) {
      const text = readFileSync(join(root, rel), "utf8")
      if (forbidden.test(text)) hits.push(rel)
    }
    assert.deepEqual(hits, [])
  })
})
