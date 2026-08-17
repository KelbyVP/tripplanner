/**
 * Gap C2: tasks.status must be derived for engine writes as well as requests.
 *
 * The reminder engine writes tasks with app.save() (reminders_eval_lib.js:204).
 * app.save() skips onRecordCreateRequest and onRecordUpdateRequest, so a
 * request-only derivation leaves an engine-written task with a null or stale
 * status. Model-level onRecordCreate and onRecordUpdate fire for both paths.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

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

describe("reminders_deliver confirm stamp", () => {
  it("skips a non-tasks update request and logs a stamp failure (edge, error)", () => {
    const [req] = forTasks(registered.updateRequest)
    let nexted = 0
    req({ collection: { name: "days" }, next: () => nexted++ })
    assert.equal(nexted, 1)
    const lines = []
    const orig = console.log
    console.log = function () {
      lines.push(Array.prototype.join.call(arguments, " "))
    }
    try {
      req({
        collection: { name: "tasks" },
        record: {
          get(name) {
            if (name === "state") return "confirmed"
            if (name === "concern_key") return "watch:d:1"
            if (name === "document") return "d1"
            return null
          },
        },
        app: {
          findRecordById() {
            throw new Error("doc down")
          },
        },
        today: "2026-01-02",
        next: () => nexted++,
      })
      req({
        collection: { name: "tasks" },
        record: {
          get() {
            throw new Error("record down")
          },
        },
        next: () => nexted++,
      })
    } finally {
      console.log = orig
    }
    assert.ok(lines.some((l) => /stamp failed|confirm stamp/.test(l)))
    assert.equal(nexted, 3)
  })
})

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

  it("a task with no state is rejected and does not keep a stale status (error)", () => {
    const handlers = forTasks(registered.create).concat(forTasks(registered.update))
    const ctx = taskEvent({ state: "", status: "done" })
    for (const h of handlers) {
      assert.throws(() => h(ctx.e), /state/i)
    }
    assert.equal("status" in ctx.sets, false)
    assert.equal(ctx.calls.next, 0)
  })

  it("a record that throws is raised, not continued (error)", () => {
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
    assert.equal(nexted, 0)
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
})
