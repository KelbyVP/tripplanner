/**
 * Gap C22: reject a status derivation throw and a task with no state.
 *
 * The model hooks must not catch, log, and call e.next(). A raise must reject
 * the write. A missing state must not leave a stale status in place.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")
const util = require(join(hooksDir, "reminders_util.js"))

const registered = {
  create: [],
  update: [],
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
globalThis.onRecordCreateRequest = function () {}
globalThis.onRecordUpdateRequest = function () {}

require(join(hooksDir, "reminders_deliver.pb.js"))

function forTasks(list) {
  return list
    .filter((r) => r.tags.length === 0 || r.tags.indexOf("tasks") >= 0)
    .map((r) => r.handler)
}

/** Fake event over a tasks record. `sets` records every write. */
function taskEvent(fields) {
  const sets = {}
  const calls = { next: 0 }
  const e = {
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
    next() {
      calls.next++
    },
  }
  return { e, sets, calls }
}

function withThrowingDerive(fn) {
  const orig = util.statusFromState
  util.statusFromState = function () {
    throw new Error("derive boom")
  }
  try {
    fn()
  } finally {
    util.statusFromState = orig
  }
}

describe("status derivation rejects a throw and a task with no state (gap C22)", () => {
  it("a create still derives status when state is present (expected)", () => {
    const handlers = forTasks(registered.create)
    const ctx = taskEvent({ state: "confirmed" })
    for (const h of handlers) h(ctx.e)
    assert.equal(ctx.sets.status, "done")
    assert.equal(ctx.calls.next, handlers.length)
  })

  it("an update still derives status when state is present (expected)", () => {
    const handlers = forTasks(registered.update)
    const ctx = taskEvent({ state: "dismissed", status: "open" })
    for (const h of handlers) h(ctx.e)
    assert.equal(ctx.sets.status, "skipped")
    assert.equal(ctx.calls.next, handlers.length)
  })

  it("a create whose status derivation throws is rejected (error)", () => {
    const handlers = forTasks(registered.create)
    assert.ok(handlers.length > 0)
    const ctx = taskEvent({ state: "due", status: "done" })
    withThrowingDerive(() => {
      for (const h of handlers) {
        assert.throws(() => h(ctx.e), /derive boom/)
      }
    })
    assert.equal(ctx.calls.next, 0, "a raise must not call e.next()")
    assert.equal("status" in ctx.sets, false, "a raise must not keep a stale status")
  })

  it("an update whose status derivation throws is rejected (error)", () => {
    const handlers = forTasks(registered.update)
    assert.ok(handlers.length > 0)
    const ctx = taskEvent({ state: "due", status: "done" })
    withThrowingDerive(() => {
      for (const h of handlers) {
        assert.throws(() => h(ctx.e), /derive boom/)
      }
    })
    assert.equal(ctx.calls.next, 0, "a raise must not call e.next()")
    assert.equal("status" in ctx.sets, false, "a raise must not keep a stale status")
  })

  it("a create with no state is rejected and does not keep a stale status (error)", () => {
    const handlers = forTasks(registered.create)
    const ctx = taskEvent({ status: "done" })
    for (const h of handlers) {
      assert.throws(() => h(ctx.e), /state/i)
    }
    assert.equal(ctx.calls.next, 0)
    assert.equal("status" in ctx.sets, false)
    assert.equal(ctx.e.record.get("status"), "done")
  })

  it("an update with no state is rejected and does not keep a stale status (error)", () => {
    const handlers = forTasks(registered.update)
    const ctx = taskEvent({ status: "done" })
    for (const h of handlers) {
      assert.throws(() => h(ctx.e), /state/i)
    }
    assert.equal(ctx.calls.next, 0)
    assert.equal("status" in ctx.sets, false)
    assert.equal(ctx.e.record.get("status"), "done")
  })

  it("an empty state is rejected the same as a missing state (edge)", () => {
    const handlers = forTasks(registered.create).concat(forTasks(registered.update))
    const ctx = taskEvent({ state: "", status: "skipped" })
    for (const h of handlers) {
      assert.throws(() => h(ctx.e), /state/i)
    }
    assert.equal(ctx.calls.next, 0)
    assert.equal("status" in ctx.sets, false)
    assert.equal(ctx.e.record.get("status"), "skipped")
  })
})
