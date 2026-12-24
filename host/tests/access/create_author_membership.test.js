/**
 * Author admission at create (PR #58 review finding).
 *
 * The create kernel admitted a row without admitting its author: the
 * membership check (userInMembers) had exactly one call site, on the request
 * plane, and even there only for a non-superuser writing a row that names its
 * own scope. A superuser HTTP create checked presence only, a child collection
 * checked nothing, and every hook-side app.save() checked nothing. The fix is
 * auth-independent and lives at model create: created_by must be non-empty and
 * a member of the row's effective scope. A model hook has no auth, so the rule
 * is a predicate over the record and its scope, nothing else.
 *
 * Delete is untouched (a delete has no author to admit) and update is
 * untouched (created_by is server-owned and restored from the stored row).
 */
import { describe, it, before, beforeEach } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"
import {
  hasPb,
  authAdmin,
  createUser,
  bootstrap,
  makeStamp,
  errStatus,
} from "../support/index.js"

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
  bootstrap: [],
}

function collect(list) {
  return (handler) => list.push(handler)
}

installGlobals()
globalThis.onBootstrap = collect(registered.bootstrap)
globalThis.onRecordCreate = collect(registered.create)
globalThis.onRecordUpdate = collect(registered.update)
globalThis.onRecordDelete = collect(registered.delete)
globalThis.onRecordCreateRequest = collect(registered.createRequest)
globalThis.onRecordUpdateRequest = collect(registered.updateRequest)
globalThis.onRecordDeleteRequest = collect([])
globalThis.onRecordsListRequest = () => {}
globalThis.onRecordViewRequest = () => {}
globalThis.onFileDownloadRequest = () => {}
globalThis.onFileTokenRequest = () => {}
globalThis.onRecordAuthRefreshRequest = () => {}
globalThis.onRealtimeSubscribeRequest = () => {}

require(join(hooksDir, "denorm.pb.js"))

function collectionOf(name) {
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

function recordOf(collectionName, fields) {
  const collection = collectionOf(collectionName)
  const sets = {}
  return {
    sets,
    record: {
      id: fields.id || "row1",
      collection: () => collection,
      get(name) {
        if (Object.prototype.hasOwnProperty.call(sets, name)) return sets[name]
        return fields[name]
      },
      set(name, value) {
        sets[name] = value
      },
    },
  }
}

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
    findCollectionByNameOrId() {
      throw new Error("schema not ready")
    },
  }
}

function modelEvent(type, collectionName, fields, store) {
  const built = recordOf(collectionName, fields)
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

describe("model create admits the author, not just the row", () => {
  beforeEach(() => {
    installGlobals()
  })

  it("a hook-side create naming a non-member author is refused (error)", () => {
    const ctx = modelEvent(
      "create",
      "expenses",
      { id: "e1", scope: "s1", created_by: "u9" },
      { scopes: { s1: { members: ["u1", "u2"] } } }
    )
    assert.throws(
      () => runAll(registered.create, ctx),
      /created_by must be a member/,
      "app.save() must not admit a row whose author is outside its scope"
    )
    assert.equal(ctx.calls.next, 0, "a non-member-authored row must not commit")
  })

  it("a hook-side create with an empty author is refused (error)", () => {
    const ctx = modelEvent(
      "create",
      "expenses",
      { id: "e1", scope: "s1" },
      { scopes: { s1: { members: ["u1"] } } }
    )
    assert.throws(
      () => runAll(registered.create, ctx),
      /created_by is required/,
      "saveNoValidate skips field validation; the kernel must still require an author"
    )
    assert.equal(ctx.calls.next, 0)
  })

  it("a member author passes (expected)", () => {
    const ctx = modelEvent(
      "create",
      "expenses",
      { id: "e1", scope: "s1", created_by: "u1" },
      { scopes: { s1: { members: ["u1", "u2"] } } }
    )
    runAll(registered.create, ctx)
    assert.equal(ctx.calls.next, registered.create.length)
  })

  it("a child create is checked against the PARENT's scope (error)", () => {
    // The request plane skips membership for a PARENT_OF child on the theory
    // that membership was checked at parent create - but that checked the
    // PARENT's author, not this row's. The model plane closes it.
    const ctx = modelEvent(
      "create",
      "occasions",
      { id: "o1", day: "d1", created_by: "u9" },
      {
        days: { d1: { scope: "s1" } },
        scopes: { s1: { members: ["u1"] } },
      }
    )
    assert.throws(
      () => runAll(registered.create, ctx),
      /created_by must be a member/,
      "the derived parent scope is the scope the author must belong to"
    )
    assert.equal(ctx.calls.next, 0)
  })

  it("a child create by a member of the parent scope passes (expected)", () => {
    const ctx = modelEvent(
      "create",
      "occasions",
      { id: "o1", day: "d1", created_by: "u1" },
      {
        days: { d1: { scope: "s1" } },
        scopes: { s1: { members: ["u1"] } },
      }
    )
    runAll(registered.create, ctx)
    assert.equal(ctx.sets.scope, "s1")
    assert.equal(ctx.calls.next, registered.create.length)
  })

  it("a missing scope row fails closed, never open (error)", () => {
    const ctx = modelEvent(
      "create",
      "expenses",
      { id: "e1", scope: "sX", created_by: "u1" },
      { scopes: {} }
    )
    assert.throws(
      () => runAll(registered.create, ctx),
      /missing scopes\/sX/,
      "an unreadable scope must refuse the write, not skip the check"
    )
    assert.equal(ctx.calls.next, 0)
  })

  it("delete admission is unchanged: stored scope only, no author (boundary)", () => {
    // A delete has no author to admit.
    const ctx = modelEvent("delete", "tasks", { id: "t1", scope: "s1" }, {})
    runAll(registered.delete, ctx)
    assert.equal(ctx.calls.next, registered.delete.length)
  })

  it("update is unchanged: a non-member author is rewritten, not rejected (boundary)", () => {
    // created_by is server-owned; applyUpdateScope restores the stored value,
    // so there is nothing left to admit on update.
    const ctx = modelEvent(
      "update",
      "expenses",
      { id: "e1", scope: "s1", created_by: "u9" },
      { expenses: { e1: { scope: "s1", created_by: "u1" } } }
    )
    runAll(registered.update, ctx)
    assert.equal(ctx.sets.created_by, "u1")
    assert.equal(ctx.calls.next, registered.update.length)
  })
})

describe("author admission over live HTTP", { skip: !hasPb }, () => {
  let admin
  let fx
  let outsider
  const stamp = makeStamp()

  before(async () => {
    admin = await authAdmin()
    fx = await bootstrap({ prefix: "authadm", stamp, trip: true })
    outsider = await createUser(admin, {
      key: "outsider",
      email: `authadm-outsider-${stamp}@tripplanner.test`,
    })
  })

  it("a superuser create naming a non-member author is a 400 (error)", async () => {
    // Superuser is break-glass for seed, not a second access model: the model
    // plane is auth-independent, so the same predicate applies. Today the
    // request plane checks only that created_by is present.
    await assert.rejects(
      admin.collection("trips").create({
        scope: fx.scope.id,
        created_by: outsider.id,
        type: "cruise",
        name: `authadm nonmember ${stamp}`,
        start: "2026-09-26",
        end: "2026-10-12",
      }),
      (err) => errStatus(err) === 400
    )
  })

  it("a superuser create naming a member author lands (expected)", async () => {
    const owner = fx.users[Object.keys(fx.users)[0]]
    const rec = await admin.collection("trips").create({
      scope: fx.scope.id,
      created_by: owner.id,
      type: "cruise",
      name: `authadm member ${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    assert.equal(rec.created_by, owner.id)
  })

  it("a superuser task naming a cross-scope document is a 400 (error)", async () => {
    const owner = fx.users[Object.keys(fx.users)[0]]
    const otherScope = await admin.collection("scopes").create({
      label: `authadm-other-${stamp}`,
      members: [outsider.id],
      editors: [outsider.id],
      owners: [outsider.id],
      enabled_modules: ["timeline"],
    })
    const foreignDoc = await admin.collection("documents").create({
      scope: otherScope.id,
      created_by: outsider.id,
      kind: "other",
    })
    await assert.rejects(
      admin.collection("tasks").create({
        scope: fx.scope.id,
        created_by: owner.id,
        title: `authadm cross-scope ${stamp}`,
        document: foreignDoc.id,
      }),
      (err) => errStatus(err) === 400
    )
  })
})
