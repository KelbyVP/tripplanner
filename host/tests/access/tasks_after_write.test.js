/**
 * tasks AFTER_WRITE: the task's scope must equal its source document's scope.
 *
 * tasks had no AFTER_WRITE entry at all, so nothing tied tasks.scope to the
 * document the task points at - reminders_eval could write a task into any
 * scope_id its notice carried. Document is scope-equality; traveler is
 * existence-only, because reminders_lib legitimately emits trip-scoped notices
 * naming a personal-scope traveler (and trips are excluded for the same
 * reason). The check body lives in after_write_lib.js and is routed by
 * dispatch/after_write.js from the catalog row, so it runs on the model plane
 * for HTTP and app.save() alike.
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

installGlobals()

const catalog = require(join(hooksDir, "catalog.js"))
const dispatch = require(join(hooksDir, "dispatch/after_write.js"))
const checks = require(join(hooksDir, "shared/after_write_lib.js"))

function recordOf(fields) {
  return {
    id: fields.id || "t1",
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
  }
}

describe("tasks are routed to assertTaskSourceScope", () => {
  beforeEach(() => {
    installGlobals()
  })

  it("catalog.AFTER_WRITE names the tasks check (expected)", () => {
    assert.equal(
      catalog.AFTER_WRITE.tasks,
      "assertTaskSourceScope",
      "tasks had no AFTER_WRITE entry; nothing tied its scope to its document"
    )
  })

  it("dispatch resolves the name to the after_write_lib body (expected)", () => {
    assert.equal(
      dispatch.AFTER_WRITE_IMPL.assertTaskSourceScope,
      checks.assertTaskSourceScope,
      "a name in catalog.js that dispatch cannot resolve is a boot failure"
    )
    assert.equal(typeof checks.assertTaskSourceScope, "function")
  })
})

describe("assertTaskSourceScope", () => {
  beforeEach(() => {
    installGlobals()
  })

  it("refuses a task whose document lives in another scope (error)", () => {
    const app = appWith({ documents: { d1: { scope: "s2" } } })
    const rec = recordOf({ scope: "s1", document: "d1" })
    assert.throws(
      () => checks.assertTaskSourceScope(app, rec),
      /task scope must equal its source document's scope/
    )
  })

  it("refuses re-pointing an existing task at a cross-scope document (error)", () => {
    // Same body runs on update: the model hook calls AFTER_WRITE for both.
    const app = appWith({
      documents: { d1: { scope: "s1" }, d9: { scope: "s2" } },
    })
    const rec = recordOf({ scope: "s1", document: "d9" })
    assert.throws(
      () => checks.assertTaskSourceScope(app, rec),
      /task scope must equal its source document's scope/
    )
  })

  it("passes a task whose document shares its scope (expected)", () => {
    const app = appWith({ documents: { d1: { scope: "s1" } } })
    const rec = recordOf({ scope: "s1", document: "d1" })
    assert.doesNotThrow(() => checks.assertTaskSourceScope(app, rec))
  })

  it("a dangling document id fails closed (error)", () => {
    const app = appWith({ documents: {} })
    const rec = recordOf({ scope: "s1", document: "dX" })
    assert.throws(
      () => checks.assertTaskSourceScope(app, rec),
      /tasks\.document not found/
    )
  })

  it("traveler is existence-only: a personal-scope traveler on a trip-scope task passes (boundary)", () => {
    const app = appWith({ travelers: { tr1: { scope: "personal" } } })
    const rec = recordOf({ scope: "trip-scope", traveler: "tr1" })
    assert.doesNotThrow(() => checks.assertTaskSourceScope(app, rec))
  })

  it("a dangling traveler id fails closed (error)", () => {
    const app = appWith({ travelers: {} })
    const rec = recordOf({ scope: "s1", traveler: "trX" })
    assert.throws(
      () => checks.assertTaskSourceScope(app, rec),
      /tasks\.traveler not found/
    )
  })

  it("a task with neither document nor traveler passes (boundary)", () => {
    const app = appWith({})
    const rec = recordOf({ scope: "s1" })
    assert.doesNotThrow(() => checks.assertTaskSourceScope(app, rec))
  })

  it("runs from the dispatch engine for the tasks collection (expected)", () => {
    // The engine path, exactly as denorm's model hooks reach it - with the
    // boot-time catalog validation stubbed the way kernel_single_run does.
    const app = appWith({ documents: { d1: { scope: "s2" } } })
    app.findCollectionByNameOrId = () => {
      throw new Error("schema not ready")
    }
    const rec = recordOf({ scope: "s1", document: "d1" })
    assert.throws(
      () => dispatch.runAfterWriteChecks(app, "tasks", rec),
      /task scope must equal its source document's scope/
    )
  })
})
