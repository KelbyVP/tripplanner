/**
 * C1 (SECURITY INVARIANT) and C24: app.save() and app.delete() bypass the
 * scope kernel.
 *
 * The kernel - scope stamping, scope immutability, the created_by restore and
 * the catalog AFTER_WRITE integrity checks - is registered in denorm.pb.js on
 * onRecordCreateRequest and onRecordUpdateRequest. Those hooks fire only for an
 * HTTP request. A hook-side write through app.save() (pipeline/enqueue.js:216
 * and :229 for artworks and captions, reminders_eval_io.js:204 and :248 for
 * tasks) and a hook-side delete through app.delete() (reminders_eval_io.js:174
 * and :235) walk straight past all of it. Model-level onRecordCreate,
 * onRecordUpdate and onRecordDelete fire for both paths; TDD 01 section 6.1
 * moves the kernel there, and calls a delete a write.
 *
 * Every test below drives the MODEL handlers only - never the request handlers -
 * which is exactly what app.save() and app.delete() reach.
 *
 * Two facts constrain what may be asserted here, both measured rather than
 * assumed:
 *
 *  1. core.RecordEvent (pb/pb_data/types.d.ts:9654) carries app, context,
 *     record and type. It has NO auth, NO hasSuperuserAuth(), NO requestInfo()
 *     and NO collection. So only the auth-INDEPENDENT half of the kernel can be
 *     asserted on a model hook: parent scope copy-down, "scope is required",
 *     scope immutability, the created_by restore, and the AFTER_WRITE checks.
 *     The membership check against the requester and the created_by stamp have
 *     no requester on this path and are not asserted here.
 *  2. The substantive delete admission - which parent relation cascades, blocks
 *     or nulls - is TDD 01 steps 1.3 and 1.15, not 1.1. What 1.1 owes the
 *     delete path is the seam itself: a kernel handler that app.delete() cannot
 *     walk around, which fails closed rather than open. That is what the delete
 *     tests assert, and no more.
 */
import { describe, it, beforeEach } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

class ApiError extends Error {
  constructor(name, msg) {
    super(msg)
    this.name = name
    this.value = msg
  }
}

function installGlobals() {
  globalThis.__hooks = hooksDir
  globalThis.BadRequestError = class BadRequestError extends ApiError {
    constructor(msg) {
      super("BadRequestError", msg)
    }
  }
  globalThis.ForbiddenError = class ForbiddenError extends ApiError {
    constructor(msg) {
      super("ForbiddenError", msg)
    }
  }
  globalThis.NotFoundError = class NotFoundError extends ApiError {
    constructor(msg) {
      super("NotFoundError", msg)
    }
  }
}

const registered = {
  create: [],
  update: [],
  delete: [],
  createRequest: [],
  updateRequest: [],
  deleteRequest: [],
  bootstrap: [],
}

function collect(list) {
  return function (handler) {
    const tags = Array.prototype.slice.call(arguments, 1)
    list.push({ handler, tags })
  }
}

installGlobals()
globalThis.onBootstrap = collect(registered.bootstrap)
globalThis.onRecordCreate = collect(registered.create)
globalThis.onRecordUpdate = collect(registered.update)
globalThis.onRecordDelete = collect(registered.delete)
globalThis.onRecordCreateRequest = collect(registered.createRequest)
globalThis.onRecordUpdateRequest = collect(registered.updateRequest)
globalThis.onRecordDeleteRequest = collect(registered.deleteRequest)
globalThis.onRecordsListRequest = () => {}
globalThis.onRecordViewRequest = () => {}
globalThis.onFileDownloadRequest = () => {}
globalThis.onFileTokenRequest = () => {}
globalThis.onRecordAuthRefreshRequest = () => {}
globalThis.onRealtimeSubscribeRequest = () => {}

require(join(hooksDir, "denorm.pb.js"))

/** Handlers that apply to `name`: untagged, or tagged with this collection. */
function forCollection(list, name) {
  return list
    .filter((r) => r.tags.length === 0 || r.tags.indexOf(name) >= 0)
    .map((r) => r.handler)
}

/** A collection stand-in that reports whether it carries a `scope` field. */
function collectionOf(name, scoped) {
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

function recordOf(collectionName, fields, opts) {
  const o = opts || {}
  const sets = {}
  const collection = collectionOf(collectionName, o.scoped !== false)
  return {
    sets,
    record: {
      id: fields.id || "row1",
      collection() {
        return collection
      },
      get(name) {
        if (o.unreadable) throw new Error("record unreadable")
        if (Object.prototype.hasOwnProperty.call(sets, name)) return sets[name]
        return fields[name]
      },
      set(name, value) {
        sets[name] = value
      },
    },
  }
}

/** An app whose stored rows are `store[collection][id]`. */
function appWith(store) {
  return {
    findRecordById(collection, id) {
      const rows = store[collection] || {}
      if (!Object.prototype.hasOwnProperty.call(rows, id)) {
        throw new Error("missing " + collection + "/" + id)
      }
      const fields = rows[id]
      return { id, get: (name) => fields[name] }
    },
  }
}

/**
 * A model-hook event. This is deliberately narrower than a request event: no
 * auth, no hasSuperuserAuth, no requestInfo, no e.collection - because
 * core.RecordEvent has none of them, and app.save()/app.delete() deliver
 * exactly this.
 */
function modelEvent(type, collectionName, fields, store, opts) {
  const built = recordOf(collectionName, fields, opts)
  const calls = { next: 0 }
  return {
    sets: built.sets,
    calls,
    e: {
      type,
      app: appWith(store || {}),
      record: built.record,
      next() {
        calls.next++
      },
    },
  }
}

function runAll(handlers, ctx) {
  for (const h of handlers) h(ctx.e)
}

describe("the scope kernel runs on app.save() and app.delete() (C1, C24)", () => {
  beforeEach(() => {
    installGlobals()
  })

  it("a model create hook is registered for scoped writes (expected)", () => {
    assert.ok(
      registered.create.length > 0,
      "app.save() reaches only model-level onRecordCreate; a request-only kernel is skipped entirely"
    )
  })

  it("a model update hook is registered for scoped writes (expected)", () => {
    assert.ok(
      registered.update.length > 0,
      "app.save() on an existing row reaches only model-level onRecordUpdate"
    )
  })

  it("a model delete hook is registered for scoped writes (C24, expected)", () => {
    assert.ok(
      registered.delete.length > 0,
      "app.delete() reaches only model-level onRecordDelete; delete is a write (TDD 01 section 6.1)"
    )
  })

  it("a create through app.save() is scope-stamped from its parent (expected)", () => {
    const handlers = forCollection(registered.create, "occasions")
    assert.ok(handlers.length > 0, "no model create hook to stamp scope")
    const ctx = modelEvent(
      "create",
      "occasions",
      { id: "o1", day: "d1", created_by: "u1" },
      { days: { d1: { scope: "s1" } }, scopes: { s1: { members: ["u1"] } } }
    )
    runAll(handlers, ctx)
    assert.equal(
      ctx.sets.scope,
      "s1",
      "PARENT_OF copy-down must not depend on the write path (I1)"
    )
    assert.equal(ctx.calls.next, handlers.length)
  })

  it("a create through app.save() with no parent and no scope is refused (edge)", () => {
    const handlers = forCollection(registered.create, "trips")
    assert.ok(handlers.length > 0, "no model create hook to require scope")
    const ctx = modelEvent("create", "trips", { id: "t1", created_by: "u1" }, {})
    assert.throws(() => runAll(handlers, ctx), /scope is required/)
    assert.equal(ctx.calls.next, 0, "an unscoped row must not commit (I5)")
  })

  it("an update through app.save() cannot change scope (expected)", () => {
    const handlers = forCollection(registered.update, "trips")
    assert.ok(handlers.length > 0, "no model update hook to hold scope immutable")
    const ctx = modelEvent(
      "update",
      "trips",
      { id: "t1", scope: "s2", created_by: "u1" },
      { trips: { t1: { scope: "s1", created_by: "u1" } } }
    )
    assert.throws(
      () => runAll(handlers, ctx),
      /scope cannot be changed after create/,
      "contract section 6.2: scope is immutable after create, superuser included"
    )
    assert.equal(ctx.calls.next, 0, "a re-scoped row must not commit (I1, I6)")
  })

  it("an update through app.save() restores a rewritten created_by (expected)", () => {
    const handlers = forCollection(registered.update, "trips")
    assert.ok(handlers.length > 0, "no model update hook to restore created_by")
    const ctx = modelEvent(
      "update",
      "trips",
      { id: "t1", scope: "s1", created_by: "u9" },
      { trips: { t1: { scope: "s1", created_by: "u1" } } }
    )
    runAll(handlers, ctx)
    assert.equal(
      ctx.sets.created_by,
      "u1",
      "contract section 6.3: created_by is server-owned on every write path"
    )
    assert.equal(ctx.calls.next, handlers.length)
  })

  it("a create through app.save() runs its AFTER_WRITE check (expected)", () => {
    const handlers = forCollection(registered.create, "artworks")
    assert.ok(handlers.length > 0, "no model create hook to run AFTER_WRITE")
    const ctx = modelEvent(
      "create",
      "artworks",
      {
        id: "a1",
        scope: "s1",
        created_by: "u1",
        subject_collection: "days",
        subject_id: "d1",
        role: "postcard",
      },
      { days: { d1: { scope: "s2" } }, scopes: { s1: { members: ["u1"] } } }
    )
    assert.throws(
      () => runAll(handlers, ctx),
      /artwork scope must match subject scope/,
      "pipeline/enqueue.js writes artworks with app.save(); the check must still run"
    )
    assert.equal(ctx.calls.next, 0, "a cross-scope artwork must not commit (I6)")
  })

  it("an update through app.save() runs its AFTER_WRITE check (expected)", () => {
    const handlers = forCollection(registered.update, "occasions")
    assert.ok(handlers.length > 0, "no model update hook to run AFTER_WRITE")
    const ctx = modelEvent(
      "update",
      "occasions",
      { id: "o1", scope: "s1", day: "d9", created_by: "u1" },
      {
        occasions: { o1: { scope: "s1", day: "d1", created_by: "u1" } },
        days: { d1: { scope: "s1" }, d9: { scope: "s2" } },
      }
    )
    assert.throws(
      () => runAll(handlers, ctx),
      /scope must match parent scope/,
      "re-parenting across scopes must fail on every write path (Brief 05 K18)"
    )
    assert.equal(ctx.calls.next, 0)
  })

  it("a delete through app.delete() fails closed when admission raises (error)", () => {
    const handlers = forCollection(registered.delete, "tasks")
    assert.ok(
      handlers.length > 0,
      "reminders_eval_io.js:174 and :235 delete tasks with app.delete(); no kernel handler exists on that path"
    )
    const ctx = modelEvent("delete", "tasks", { id: "t1" }, {}, { unreadable: true })
    for (const h of handlers) {
      assert.throws(() => h(ctx.e), /record unreadable/)
    }
    assert.equal(
      ctx.calls.next,
      0,
      "e.next() would commit a delete the kernel could not admit (I5)"
    )
  })

  it("an unscoped collection is left alone on every model hook (boundary)", () => {
    const lists = [registered.create, registered.update, registered.delete]
    for (const list of lists) {
      const handlers = forCollection(list, "notice_log")
      assert.ok(handlers.length > 0, "no model hook registered at all")
      const ctx = modelEvent(
        "create",
        "notice_log",
        { id: "n1" },
        {},
        { scoped: false }
      )
      runAll(handlers, ctx)
      assert.equal(ctx.calls.next, handlers.length)
      assert.deepEqual(ctx.sets, {}, "a collection with no scope field is not the kernel's")
    }
  })

  it("the model hooks read the collection from the record, not e.collection (boundary)", () => {
    // core.RecordEvent has no `collection` field (pb/pb_data/types.d.ts:9654).
    // A handler that reads e.collection.name raises, and PocketBase reports that
    // raise as a 400 on whatever collection was being written - users included.
    // record.collection() (types.d.ts:12937) is the only source available.
    const handlers = forCollection(registered.create, "occasions")
    assert.ok(handlers.length > 0, "no model create hook to check")
    const ctx = modelEvent(
      "create",
      "occasions",
      { id: "o1", day: "d1", created_by: "u1" },
      { days: { d1: { scope: "s1" } }, scopes: { s1: { members: ["u1"] } } }
    )
    assert.equal("collection" in ctx.e, false, "the fixture must not supply e.collection")
    assert.doesNotThrow(() => runAll(handlers, ctx))
    assert.equal(ctx.sets.scope, "s1")
  })
})
