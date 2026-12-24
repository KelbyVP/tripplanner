/**
 * The kernel must run exactly once per write, on every write path.
 *
 * Moving enforcement to model hooks (C1, C24) created a second place a check
 * could run from. An HTTP create now fires onRecordCreateRequest AND, inside
 * that same save, onRecordCreate. Had the AFTER_WRITE call been left on both,
 * every integrity check would fire twice for an HTTP write and once for a
 * hook-side app.save() - two behaviours, not one - and a check with a side
 * effect (a later ENRICH_OF or a counter) would double it silently.
 *
 * denorm.pb.js avoids that by making the two levels disjoint rather than
 * layered: the model hook owns everything auth-independent (scope derivation,
 * immutability, the created_by restore, AFTER_WRITE, delete admission) and the
 * request hook owns only what needs a requester (the created_by stamp, the
 * membership check, the superuser author rule). This file counts invocations
 * across a full HTTP-shaped write to hold that split in place.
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

const catalog = require(join(hooksDir, "catalog.js"))
const dispatch = require(join(hooksDir, "dispatch/after_write.js"))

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
  return {
    id: fields.id,
    collection: () => collection,
    get: (name) => fields[name],
    set: (name, value) => {
      fields[name] = value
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

/**
 * Count how many times the AFTER_WRITE check named for `collection` is called
 * while `run` executes, by swapping the catalog entry for a counting stub.
 */
function countChecks(collectionName, run) {
  const impl = dispatch.AFTER_WRITE_IMPL
  const original = catalog.AFTER_WRITE[collectionName]
  const stubName = "countingStub"
  let calls = 0
  impl[stubName] = () => {
    calls++
  }
  catalog.AFTER_WRITE[collectionName] = stubName
  try {
    run()
  } finally {
    if (original === undefined) delete catalog.AFTER_WRITE[collectionName]
    else catalog.AFTER_WRITE[collectionName] = original
    delete impl[stubName]
  }
  return calls
}

/** An authenticated HTTP create: the request hook, then the model hook. */
function httpCreate(collectionName, fields, store) {
  const record = recordOf(collectionName, fields)
  const app = appWith(store)
  const nexts = { request: 0, model: 0 }
  const requestEvent = {
    app,
    record,
    collection: collectionOf(collectionName),
    auth: { id: "u1" },
    requestInfo: () => ({ body: {} }),
    next: () => {
      nexts.request++
    },
  }
  for (const h of registered.createRequest) h(requestEvent)
  const modelEvent = {
    app,
    record,
    type: "create",
    next: () => {
      nexts.model++
    },
  }
  for (const h of registered.create) h(modelEvent)
  return { record, fields, nexts }
}

/** The same write reached the way pipeline/enqueue.js reaches it. */
function hookSaveCreate(collectionName, fields, store) {
  const record = recordOf(collectionName, fields)
  const app = appWith(store)
  let nexts = 0
  for (const h of registered.create) {
    h({
      app,
      record,
      type: "create",
      next: () => {
        nexts++
      },
    })
  }
  return { record, fields, nexts }
}

describe("the kernel runs once per write, not once per hook level", () => {
  beforeEach(() => {
    installGlobals()
  })

  it("an HTTP create runs its AFTER_WRITE check exactly once (expected)", () => {
    const store = { scopes: { s1: { members: ["u1"] } } }
    const calls = countChecks("expenses", () => {
      const out = httpCreate("expenses", { id: "e1", scope: "s1" }, store)
      assert.equal(out.nexts.request, registered.createRequest.length)
      assert.equal(out.nexts.model, registered.create.length)
    })
    assert.equal(
      calls,
      1,
      "the request hook and the model hook both ran; only one of them may call AFTER_WRITE"
    )
  })

  it("a hook-side app.save() create runs the same check exactly once (expected)", () => {
    const store = { scopes: { s1: { members: ["u1"] } } }
    const calls = countChecks("expenses", () => {
      const out = hookSaveCreate(
        "expenses",
        { id: "e1", scope: "s1", created_by: "u1" },
        store
      )
      assert.equal(out.nexts, registered.create.length)
    })
    assert.equal(calls, 1, "app.save() must reach the check, and reach it once (C1)")
  })

  it("an HTTP update runs its AFTER_WRITE check exactly once (expected)", () => {
    const store = { expenses: { e1: { scope: "s1", created_by: "u1" } } }
    const calls = countChecks("expenses", () => {
      const record = recordOf("expenses", { id: "e1", scope: "s1" })
      const app = appWith(store)
      let requestNexts = 0
      let modelNexts = 0
      for (const h of registered.updateRequest) {
        h({
          app,
          record,
          collection: collectionOf("expenses"),
          auth: { id: "u1" },
          next: () => {
            requestNexts++
          },
        })
      }
      for (const h of registered.update) {
        h({
          app,
          record,
          type: "update",
          next: () => {
            modelNexts++
          },
        })
      }
      assert.equal(requestNexts, registered.updateRequest.length)
      assert.equal(modelNexts, registered.update.length)
    })
    assert.equal(calls, 1)
  })

  it("the request hooks call no AFTER_WRITE check at all (boundary)", () => {
    const store = { scopes: { s1: { members: ["u1"] } } }
    const calls = countChecks("expenses", () => {
      const record = recordOf("expenses", { id: "e1", scope: "s1" })
      const app = appWith(store)
      for (const h of registered.createRequest) {
        h({
          app,
          record,
          collection: collectionOf("expenses"),
          auth: { id: "u1" },
          requestInfo: () => ({ body: {} }),
          next: () => {},
        })
      }
    })
    assert.equal(
      calls,
      0,
      "AFTER_WRITE has one call site per event type, on the model hook (denorm.pb.js)"
    )
  })

  it("the request half still stamps created_by from the caller (expected)", () => {
    // The auth-dependent half cannot move: a model hook has no requester.
    // Contract 6.3 and isolation assertion 5 depend on this staying put.
    const store = { scopes: { s1: { members: ["u1"] } } }
    const out = httpCreate("expenses", { id: "e1", scope: "s1", created_by: "u9" }, store)
    assert.equal(
      out.fields.created_by,
      "u1",
      "created_by must be the authenticated caller, not what the client sent"
    )
  })

  it("a hook-side create gets no created_by stamp, but its author is admitted (boundary)", () => {
    // app.save() has no requester to stamp - the record's own created_by
    // stands. It is no longer unchecked, though: the model half admits the
    // named AUTHOR against the row's scope, auth-independently, so a hook-side
    // write can no longer plant an outsider author (PR #58 review finding).
    const store = { scopes: { s1: { members: ["u1", "u9"] } } }
    const out = hookSaveCreate(
      "expenses",
      { id: "e1", scope: "s1", created_by: "u9" },
      store
    )
    assert.equal(out.fields.created_by, "u9", "no requester, so no stamp")
    assert.equal(out.nexts, registered.create.length)
    assert.throws(
      () =>
        hookSaveCreate(
          "expenses",
          { id: "e3", scope: "s1", created_by: "outsider" },
          store
        ),
      /created_by must be a member/,
      "a hook-side create must admit its author against the scope"
    )
    assert.throws(
      () => hookSaveCreate("expenses", { id: "e2" }, {}),
      /scope is required/,
      "an unscoped hook-side create must still fail closed (I5)"
    )
  })
})

/**
 * The request half in full. It keeps exactly the checks that need a requester,
 * and nothing else - a model hook has no e.auth, no e.hasSuperuserAuth() and no
 * e.requestInfo() to run them with.
 */
describe("the request half keeps the auth-dependent checks and only those", () => {
  beforeEach(() => {
    installGlobals()
  })

  function requestEvent(collectionName, fields, store, opts) {
    const o = opts || {}
    const collection = o.scoped === false ? unscopedCollection(collectionName) : collectionOf(collectionName)
    let nexts = 0
    return {
      fields,
      count: () => nexts,
      e: {
        app: appWith(store || {}),
        record: recordOf(collectionName, fields),
        collection,
        auth: o.auth === undefined ? { id: "u1" } : o.auth,
        hasSuperuserAuth: () => !!o.superuser,
        requestInfo: () => ({ body: o.body || {} }),
        next: () => {
          nexts++
        },
      },
    }
  }

  function unscopedCollection(name) {
    return {
      name,
      fields: {
        getByName(field) {
          throw new Error("no field " + field)
        },
      },
    }
  }

  function runCreate(ctx) {
    for (const h of registered.createRequest) h(ctx.e)
  }

  function runUpdate(ctx) {
    for (const h of registered.updateRequest) h(ctx.e)
  }

  it("passes scopes, users and system collections straight through (boundary)", () => {
    for (const name of ["scopes", "users", "_superusers"]) {
      const create = requestEvent(name, { id: "x1" }, {})
      runCreate(create)
      assert.equal(create.count(), registered.createRequest.length, name)
      const update = requestEvent(name, { id: "x1" }, {})
      runUpdate(update)
      assert.equal(update.count(), registered.updateRequest.length, name)
    }
  })

  it("passes a collection with no scope field straight through (boundary)", () => {
    const create = requestEvent("notice_log", { id: "n1" }, {}, { scoped: false })
    runCreate(create)
    assert.equal(create.count(), registered.createRequest.length)
    assert.equal(create.fields.created_by, undefined, "an unscoped row is not the kernel's")
    const update = requestEvent("notice_log", { id: "n1" }, {}, { scoped: false })
    runUpdate(update)
    assert.equal(update.count(), registered.updateRequest.length)
  })

  it("makes a superuser name a real author, and never stamps its own id (expected)", () => {
    // _superusers ids are not users ids; stamping one yields missing_rel_records.
    const missing = requestEvent("expenses", { id: "e1", scope: "s1" }, {}, {
      superuser: true,
      auth: { id: "sudo1" },
    })
    assert.throws(() => runCreate(missing), /created_by is required/)
    assert.equal(missing.count(), 0)

    const named = requestEvent("expenses", { id: "e1", scope: "s1", created_by: "u2" }, {}, {
      superuser: true,
      auth: { id: "sudo1" },
    })
    runCreate(named)
    assert.equal(named.count(), registered.createRequest.length)
    assert.equal(named.fields.created_by, "u2", "superuser is break-glass, not a second identity")
  })

  it("refuses an unauthenticated write on create and on update (error)", () => {
    const create = requestEvent("expenses", { id: "e1", scope: "s1" }, {}, { auth: null })
    assert.throws(() => runCreate(create), /authentication required/)
    assert.equal(create.count(), 0)

    const blank = requestEvent("expenses", { id: "e1", scope: "s1" }, {}, { auth: {} })
    assert.throws(() => runCreate(blank), /authentication required/)

    const update = requestEvent("expenses", { id: "e1" }, {}, { auth: null })
    assert.throws(() => runUpdate(update), /authentication required/)
    assert.equal(update.count(), 0)
  })

  it("lets a superuser update without an auth id (expected)", () => {
    const update = requestEvent("expenses", { id: "e1" }, {}, {
      superuser: true,
      auth: null,
    })
    runUpdate(update)
    assert.equal(update.count(), registered.updateRequest.length)
  })

  it("refuses a scope the caller does not belong to, and a create with none (error)", () => {
    const outsider = requestEvent("expenses", { id: "e1", scope: "s9" }, {
      scopes: { s9: { members: ["someone_else"] } },
    })
    assert.throws(() => runCreate(outsider), /not a member of the requested scope/)
    assert.equal(outsider.count(), 0)

    // A create that names NO scope is refused by the MODEL hook, not here.
    // `runCreate` runs the request handlers only, and the request half stopped
    // authoring that 400 in Phase 1: repeating the model hook's refusal was a
    // second author of one message, and it was scope enforcement on a *Request
    // hook, which the phase exits by not doing. It passes through, and
    // applyCreateScope on the model hook is what fails the write.
    const orphan = requestEvent("expenses", { id: "e1" }, {})
    assert.doesNotThrow(() => runCreate(orphan))
    const scope = require(join(hooksDir, "shared/scope_lib.js"))
    assert.throws(
      () => scope.applyCreateScope(orphan.e.app, "expenses", orphan.e.record),
      /scope is required/
    )
  })

  it("skips the membership check for a child that inherits its parent scope (expected)", () => {
    // days.trip is in PARENT_OF: membership of that scope was checked when the
    // parent was created, and the model hook copies the scope down.
    const child = requestEvent(
      "days",
      { id: "d1", trip: "t1" },
      { trips: { t1: { scope: "s1" } } },
      // C13 (step 1.16): a `days` create names its offset in the BODY, which is
      // the one place absence is still visible.
      { body: { segment_time_offset_min: -240 } }
    )
    runCreate(child)
    assert.equal(child.count(), registered.createRequest.length)
    assert.equal(child.fields.created_by, "u1")
  })

  it("refuses a days create whose body leaves the offset unsaid (error)", () => {
    // The body guard runs on the request hook, before Plane 1, and it fires for
    // a child that inherits its scope as much as for a row that names one.
    const child = requestEvent("days", { id: "d1", trip: "t1" }, {
      trips: { t1: { scope: "s1" } },
    })
    assert.throws(() => runCreate(child), /must be named on create \(C13\)/)
    assert.equal(child.count(), 0)
  })

  it("validates the AFTER_WRITE catalog at boot (expected)", () => {
    assert.ok(registered.bootstrap.length > 0, "no onBootstrap handler registered")
    let nexts = 0
    for (const h of registered.bootstrap) {
      h({
        app: {
          findCollectionByNameOrId() {
            throw new Error("schema not ready")
          },
        },
        next: () => {
          nexts++
        },
      })
    }
    assert.equal(nexts, registered.bootstrap.length)

    const original = catalog.AFTER_WRITE.album_media
    catalog.AFTER_WRITE.album_media = "noSuchFn"
    try {
      assert.throws(
        () =>
          registered.bootstrap[0]({
            app: null,
            next: () => {},
          }),
        /unknown check/,
        "a typo in catalog.js must fail at boot, not at the first write that needed the guard"
      )
    } finally {
      catalog.AFTER_WRITE.album_media = original
    }
  })
})
