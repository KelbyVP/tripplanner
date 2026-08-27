/**
 * Gap C2: tasks.status must be derived for engine writes as well as requests.
 *
 * The reminder engine writes tasks with app.save() (reminders_eval_io.js:204).
 * app.save() skips onRecordCreateRequest and onRecordUpdateRequest, so a
 * request-only derivation leaves an engine-written task with a null or stale
 * status. Model-level onRecordCreate and onRecordUpdate fire for both paths.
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

const registered = {
  create: [],
  update: [],
  createRequest: [],
  updateRequest: [],
}

function collect(list) {
  return function (handler) {
    var tags = Array.prototype.slice.call(arguments, 1)
    list.push({ handler: handler, tags: tags })
  }
}

globalThis.__hooks = hooksDir
globalThis.onRecordCreate = collect(registered.create)
globalThis.onRecordUpdate = collect(registered.update)
globalThis.onRecordCreateRequest = collect(registered.createRequest)
globalThis.onRecordUpdateRequest = collect(registered.updateRequest)

require(join(hooksDir, "reminders_deliver.pb.js"))

function forTasks(list) {
  return list
    .filter((r) => r.tags.length === 0 || r.tags.indexOf("tasks") >= 0)
    .map((r) => r.handler)
}

/** Fake event over a tasks record. `sets` records every write. */
function taskEvent(fields, appOver) {
  const sets = {}
  const calls = { next: 0, saved: [] }
  const e = {
    collection: { name: "tasks" },
    record: {
      id: fields.id || "task1",
      get(name) {
        if (Object.prototype.hasOwnProperty.call(sets, name)) return sets[name]
        return fields[name]
      },
      set(name, value) {
        sets[name] = value
      },
    },
    app: Object.assign(
      {
        findRecordById() {
          throw new Error("no document")
        },
        save(rec) {
          calls.saved.push(rec)
        },
      },
      appOver || {}
    ),
    next() {
      calls.next++
    },
  }
  return { e, sets, calls }
}

describe("tasks status is derived for engine writes (gap C2)", () => {
  it("a model create hook is registered for tasks (expected)", () => {
    assert.ok(
      forTasks(registered.create).length > 0,
      "app.save() only reaches model-level onRecordCreate"
    )
    assert.ok(
      forTasks(registered.update).length > 0,
      "app.save() only reaches model-level onRecordUpdate"
    )
  })

  it("an engine create derives status from every state (expected)", () => {
    const handlers = forTasks(registered.create)
    for (const state of [
      ["due", "open"],
      ["sent", "open"],
      ["confirmed", "done"],
      ["dismissed", "skipped"],
    ]) {
      const ctx = taskEvent({ state: state[0] })
      for (const h of handlers) h(ctx.e)
      assert.equal(ctx.sets.status, state[1], "state " + state[0])
      assert.equal(ctx.calls.next, handlers.length)
    }
  })

  it("an engine update derives status from every state (expected)", () => {
    const handlers = forTasks(registered.update)
    for (const state of [
      ["due", "open"],
      ["confirmed", "done"],
      ["dismissed", "skipped"],
    ]) {
      const ctx = taskEvent({ state: state[0], concern_key: "entry:t:r:c:tr" })
      for (const h of handlers) h(ctx.e)
      assert.equal(ctx.sets.status, state[1], "state " + state[0])
      assert.equal(ctx.calls.next, handlers.length)
    }
  })

  it("a task with no state does not keep a stale status (gap C22)", () => {
    for (const list of [registered.create, registered.update]) {
      const handlers = forTasks(list)
      for (const fields of [{ state: "", status: "done" }, { status: "skipped" }]) {
        const ctx = taskEvent(fields)
        for (const h of handlers) h(ctx.e)
        assert.equal(ctx.sets.status, "open")
        assert.equal(ctx.calls.next, handlers.length)
      }
    }
  })

  it("a status derivation throw rejects the write (gap C22)", () => {
    const handlers = forTasks(registered.create).concat(forTasks(registered.update))
    let nexted = 0
    const e = {
      collection: { name: "tasks" },
      record: {
        id: "task9",
        get() {
          throw new Error("record unreadable")
        },
        set() {},
      },
      app: {
        findRecordById() {
          throw new Error("no document")
        },
        save() {},
      },
      next() {
        nexted++
      },
    }
    for (const h of handlers) {
      assert.throws(() => h(e), /record unreadable/)
    }
    assert.equal(nexted, 0, "e.next() would commit the write with a stale status")
  })

  it("the request hooks no longer hand-stamp status (boundary)", () => {
    for (const list of [registered.createRequest, registered.updateRequest]) {
      for (const entry of list) {
        const ctx = taskEvent({ state: "due" })
        entry.handler(ctx.e)
        assert.equal(
          "status" in ctx.sets,
          false,
          "status derivation belongs to the model hook only"
        )
      }
    }
  })

  it("the model hooks filter by tag, not by e.collection (boundary)", () => {
    // core.RecordEvent carries app, context, record, and type only. It has no
    // collection field, so a handler that reads e.collection.name raises, and
    // PocketBase reports that raise as a 400 on the collection being written -
    // users included. The collection filter must be the tag argument.
    for (const list of [registered.create, registered.update]) {
      assert.ok(list.length > 0)
      for (const entry of list) {
        assert.deepEqual(entry.tags, ["tasks"])
      }
    }
    const handlers = forTasks(registered.create).concat(forTasks(registered.update))
    const ctx = taskEvent({ state: "due" })
    delete ctx.e.collection
    for (const h of handlers) assert.doesNotThrow(() => h(ctx.e))
    assert.equal(ctx.sets.status, "open")
    assert.equal(ctx.calls.next, handlers.length)
  })

  it("the confirm stamp still runs on the update request (expected)", () => {
    const stamped = []
    const doc = {
      id: "doc1",
      set(name, value) {
        stamped.push([name, value])
      },
    }
    const ctx = taskEvent(
      { state: "confirmed", concern_key: "watch:doc1:365", document: "doc1" },
      {
        findRecordById() {
          return doc
        },
        save(rec) {
          stamped.push(["saved", rec.id])
        },
      }
    )
    for (const entry of registered.updateRequest) entry.handler(ctx.e)
    assert.ok(
      stamped.some((s) => s[0] === "last_confirmed_on"),
      "watch: confirm must stamp the document"
    )
    assert.ok(stamped.some((s) => s[0] === "saved" && s[1] === "doc1"))
  })

  it("stamps last_confirmed_on from an explicit today with no module patching", () => {
    const stamped = []
    const doc = {
      id: "doc1",
      set(name, value) {
        stamped.push([name, value])
      },
    }
    const ctx = taskEvent(
      { state: "confirmed", concern_key: "watch:doc1:365", document: "doc1" },
      {
        findRecordById() {
          return doc
        },
        save(rec) {
          stamped.push(["saved", rec.id])
        },
      }
    )
    ctx.e.today = "2026-08-11"
    for (const entry of registered.updateRequest) entry.handler(ctx.e)
    assert.deepEqual(
      stamped.filter((s) => s[0] === "last_confirmed_on"),
      [["last_confirmed_on", "2026-08-11"]]
    )
  })

  it("a non-tasks update request is ignored (boundary)", () => {
    for (const entry of registered.updateRequest) {
      let nexted = 0
      entry.handler({
        collection: { name: "documents" },
        record: { get() { return "due" }, set() {} },
        app: {},
        next() {
          nexted++
        },
      })
      assert.equal(nexted, 1)
    }
  })

  it("a failed document stamp is logged and the write still nexts (error)", () => {
    const ctx = taskEvent(
      { state: "confirmed", concern_key: "watch:doc1:365", document: "doc1" },
      {
        findRecordById() {
          throw new Error("documents down")
        },
      }
    )
    const lines = []
    const orig = console.log
    console.log = function () {
      lines.push(Array.prototype.join.call(arguments, " "))
    }
    try {
      for (const entry of registered.updateRequest) entry.handler(ctx.e)
    } finally {
      console.log = orig
    }
    assert.equal(ctx.calls.next, registered.updateRequest.length)
    assert.ok(lines.some((l) => /confirm document stamp failed/.test(l)))
  })

  it("an outer stamp throw is logged and the write still nexts (error)", () => {
    const e = {
      collection: { name: "tasks" },
      record: {
        get() {
          throw new Error("record unreadable")
        },
        set() {},
      },
      app: {},
      next() {},
    }
    const lines = []
    const orig = console.log
    console.log = function () {
      lines.push(Array.prototype.join.call(arguments, " "))
    }
    try {
      for (const entry of registered.updateRequest) entry.handler(e)
    } finally {
      console.log = orig
    }
    assert.ok(lines.some((l) => /confirm stamp on update failed/.test(l)))
  })
})
