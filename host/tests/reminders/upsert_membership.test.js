/**
 * upsertTask must not hand the kernel an author it will refuse.
 *
 * The kernel (scope_lib.assertCreateAuthor, on the model create hook) is the
 * enforcement site: created_by non-empty and a member of the row's scope. But
 * upsertTask orders its I/O delete-first on a cash_order cutover, so a kernel
 * rejection at app.save() would arrive AFTER app.delete(existingRec) - silent
 * task loss. The membership pre-check here is caller ordering, not a second
 * enforcement site: resolve the author, and when the row would be created,
 * skip VISIBLY (named log line) before anything is deleted.
 *
 * scopes.owners is not proven a subset of members, so the owners[0] fallback
 * in resolveCreatedBy may resolve a non-member; that skip is the correct
 * fail-closed outcome and must be visible, never silent.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

function Rec(fields) {
  this.id = fields.id
  this._f = Object.assign({}, fields)
  this.get = (k) => this._f[k]
  this.set = (k, v) => {
    this._f[k] = v
  }
}

const asId = (x) => (x == null ? "" : typeof x === "string" ? x : x.id || "")

function makeApp(opts) {
  const calls = { saved: [], deleted: [] }
  const app = {
    calls,
    findRecordsByFilter() {
      return opts.existing ? [opts.existing] : []
    },
    findRecordById(col, id) {
      const rows = (opts.store || {})[col] || {}
      if (!Object.prototype.hasOwnProperty.call(rows, id)) {
        throw new Error("missing " + col + "/" + id)
      }
      return new Rec(Object.assign({ id }, rows[id]))
    },
    findCollectionByNameOrId(name) {
      return { name }
    },
    save(rec) {
      calls.saved.push(rec)
    },
    delete(rec) {
      calls.deleted.push(rec)
    },
  }
  return app
}

describe("upsertTask author membership (wired)", () => {
  let wired

  before(() => {
    globalThis.__hooks = hooksDir
    globalThis.Record = Rec
    wired = require(join(hooksDir, "reminders_eval_io.js"))
  })

  it("a resolved non-member author skips the create and writes no row (error)", () => {
    // traveler.user resolves, but is not in scope_id.members.
    const app = makeApp({
      existing: null,
      store: {
        travelers: { tr1: { user: "outsider" } },
        scopes: { s1: { members: ["u1", "u2"] } },
      },
    })
    const out = wired.upsertTask(
      app,
      {
        title: "plain",
        module: "documents",
        source: "watch",
        concern_key: "watch:d1:30",
        scope_id: "s1",
        traveler_id: "tr1",
      },
      { asId }
    )
    assert.equal(out, null)
    assert.equal(app.calls.saved.length, 0, "no row may be written for a non-member author")
    assert.equal(app.calls.deleted.length, 0)
  })

  it("a cash_order cutover with a non-member author preserves the existing row (error)", () => {
    // Today the delete lands first (line order), and only app.save() fails -
    // the old task is gone and nothing replaces it. The pre-check must skip
    // BEFORE the delete.
    const existing = new Rec({
      id: "t1",
      scope: "s_old",
      state: "open",
      created_by: "u1",
    })
    const app = makeApp({
      existing,
      store: {
        scopes: {
          s1: { members: ["u1"] },
        },
      },
    })
    const out = wired.upsertTask(
      app,
      {
        title: "cash",
        module: "cash",
        source: "trip",
        concern_key: "trip1:cash_order",
        scope_id: "s1",
        // No author anywhere: s1 has no owners, so resolveCreatedBy returns "".
        created_by: "",
      },
      { asId }
    )
    // owners missing on s1 -> resolveCreatedBy returns "" -> skip.
    assert.equal(out, existing, "the existing task must survive the skipped cutover")
    assert.equal(app.calls.deleted.length, 0, "the delete must not run before admission is known")
    assert.equal(app.calls.saved.length, 0)
  })

  it("a cutover whose owners[0] fallback is a non-member skips before deleting (error)", () => {
    const existing = new Rec({
      id: "t1",
      scope: "s_old",
      state: "open",
      created_by: "u1",
    })
    const app = makeApp({
      existing,
      store: {
        scopes: {
          s1: { members: ["u1"], owners: ["ghost_owner"] },
        },
      },
    })
    const out = wired.upsertTask(
      app,
      {
        title: "cash",
        module: "cash",
        source: "trip",
        concern_key: "trip1:cash_order",
        scope_id: "s1",
      },
      { asId }
    )
    assert.equal(out, existing)
    assert.equal(app.calls.deleted.length, 0)
    assert.equal(app.calls.saved.length, 0)
  })

  it("a member author still creates the row (expected)", () => {
    const app = makeApp({
      existing: null,
      store: {
        travelers: { tr1: { user: "u1" } },
        scopes: { s1: { members: ["u1"] } },
      },
    })
    const out = wired.upsertTask(
      app,
      {
        title: "plain",
        module: "documents",
        source: "watch",
        concern_key: "watch:d1:30",
        scope_id: "s1",
        traveler_id: "tr1",
      },
      { asId }
    )
    assert.ok(out, "a member-authored notice must still write")
    assert.equal(app.calls.saved.length, 1)
    assert.equal(out.get("created_by"), "u1")
    assert.equal(out.get("scope"), "s1")
  })

  it("a plain update of an existing row needs no author admission (boundary)", () => {
    // created_by is immutable after create; an update writes no author.
    const existing = new Rec({
      id: "t1",
      scope: "s1",
      state: "open",
      created_by: "legacy_nonmember",
    })
    const app = makeApp({
      existing,
      store: { scopes: { s1: { members: ["u1"] } } },
    })
    const out = wired.upsertTask(
      app,
      {
        title: "plain",
        module: "documents",
        source: "watch",
        concern_key: "watch:d1:30",
        scope_id: "s1",
      },
      { asId }
    )
    assert.equal(out, existing)
    assert.equal(app.calls.saved.length, 1, "the legacy row keeps updating")
  })
})
