/**
 * Wired reminder evaluation I/O: created_by resolution, cutover, race.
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

// upsertTask now pre-checks author membership before any I/O (the kernel's
// assertCreateAuthor would otherwise reject after the cutover delete), so
// every create-path fake app must resolve the scope row.
const memberScopes = (col, id) => {
  if (col === "scopes") return new Rec({ id, members: ["user1"] })
  throw new Error("missing " + col + "/" + id)
}

const notice = {
  title: "plain",
  module: "documents",
  source: "watch",
  concern_key: "watch:d1:30",
  fire_date: "2026-08-11",
  deadline: "2026-09-10",
  remediation_days: 0,
  buffer_days: 0,
  offset_days: 30,
  scope_id: "scope1",
  created_by: "user1",
}

describe("reminders_eval_io.js I/O", () => {
  let wired

  before(() => {
    globalThis.__hooks = hooksDir
    globalThis.Record = Rec
    wired = require(join(hooksDir, "reminders_eval_io.js"))
  })

  it("resolves created_by from document, traveler, then scope owners (expected)", () => {
    const app = {
      findRecordById(col, id) {
        if (col === "documents" && id === "d1") return new Rec({ created_by: "fromDoc" })
        if (col === "travelers" && id === "t1") return new Rec({ user: "fromTrav", created_by: "tby" })
        if (col === "travelers" && id === "t2") return new Rec({ user: "", created_by: "tby" })
        if (col === "scopes" && id === "s1") return new Rec({ owners: ["own1"] })
        throw new Error("missing " + col + " " + id)
      },
    }
    assert.equal(
      wired.resolveCreatedBy(app, { document_id: "d1" }, { asId }),
      "fromDoc"
    )
    assert.equal(
      wired.resolveCreatedBy(app, { traveler_id: "t1" }, { asId }),
      "fromTrav"
    )
    assert.equal(
      wired.resolveCreatedBy(app, { traveler_id: "t2" }, { asId }),
      "tby"
    )
    assert.equal(
      wired.resolveCreatedBy(app, { scope_id: "s1" }, { asId }),
      "own1"
    )
    assert.equal(wired.resolveCreatedBy(app, {}, { asId }), "")
  })

  it("created_by lookups raise rather than skipping the notice (error)", () => {
    const boom = {
      findRecordById() {
        throw new Error("lookup down")
      },
    }
    assert.throws(
      () => wired.resolveCreatedBy(boom, { document_id: "d1" }, { asId }),
      /lookup down/
    )
    assert.throws(
      () => wired.resolveCreatedBy(boom, { traveler_id: "t1" }, { asId }),
      /lookup down/
    )
    assert.throws(
      () => wired.resolveCreatedBy(boom, { scope_id: "s1" }, { asId }),
      /lookup down/
    )
  })

  it("skips a terminal existing task and a notice with no scope (edge)", () => {
    const existing = new Rec({ id: "t1", scope: "scope1", state: "confirmed" })
    const app = {
      findRecordsByFilter() {
        return [existing]
      },
    }
    assert.equal(
      wired.upsertTask(app, notice, { asId }),
      existing
    )
    const noScope = {
      findRecordsByFilter() {
        return []
      },
    }
    assert.equal(
      wired.upsertTask(noScope, { ...notice, scope_id: "" }, { asId }),
      null
    )
    assert.equal(
      wired.upsertTask(noScope, { ...notice, concern_key: "" }, { asId }),
      null
    )
  })

  it("deletes a cash_order on a scope mismatch and recreates it (expected)", () => {
    const existing = new Rec({
      id: "old",
      scope: "scopeOld",
      state: "due",
    })
    const deleted = []
    const saved = []
    const app = {
      findRecordsByFilter() {
        return [existing]
      },
      findRecordById: memberScopes,
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      delete(rec) {
        deleted.push(rec.id)
      },
      save(rec) {
        saved.push(rec)
        return rec
      },
    }
    const cashNotice = {
      ...notice,
      concern_key: "trip:trip1:cash_order",
      scope_id: "scopeNew",
      created_by: "user1",
    }
    const out = wired.upsertTask(app, cashNotice, { asId })
    assert.deepEqual(deleted, ["old"])
    assert.equal(saved.length, 1)
    assert.equal(out.get("scope"), "scopeNew")
  })

  it("a failed cutover delete raises (error)", () => {
    const existing = new Rec({ id: "old", scope: "scopeOld", state: "due" })
    const app = {
      findRecordsByFilter() {
        return [existing]
      },
      findRecordById: memberScopes,
      delete() {
        throw new Error("delete down")
      },
    }
    assert.throws(
      () =>
        wired.upsertTask(
          app,
          {
            ...notice,
            concern_key: "trip:trip1:cash_order",
            scope_id: "scopeNew",
          },
          { asId }
        ),
      /delete down/
    )
  })

  it("skips create when created_by cannot be resolved (boundary)", () => {
    const app = {
      findRecordsByFilter() {
        return []
      },
      findRecordById(col) {
        if (col === "scopes") return new Rec({ owners: [] })
        throw new Error("missing")
      },
    }
    assert.equal(
      wired.upsertTask(app, { ...notice, created_by: "" }, { asId }),
      null
    )
  })

  it("rejects create when Record is unavailable (error)", () => {
    const prev = globalThis.Record
    delete globalThis.Record
    try {
      const app = {
        findRecordsByFilter() {
          return []
        },
        findRecordById: memberScopes,
        findCollectionByNameOrId() {
          return { name: "tasks" }
        },
      }
      assert.throws(
        () => wired.upsertTask(app, notice, { asId }),
        /Record constructor unavailable/
      )
    } finally {
      globalThis.Record = prev
    }
  })

  it("a save race updates the winner unless it is terminal (expected)", () => {
    const raced = new Rec({ id: "r1", scope: "scope1", state: "due" })
    let saves = 0
    const app = {
      findRecordsByFilter() {
        return saves === 0 ? [] : [raced]
      },
      findRecordById: memberScopes,
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save() {
        saves++
        if (saves === 1) throw new Error("unique concern_key")
        return raced
      },
    }
    const out = wired.upsertTask(app, notice, { asId })
    assert.equal(out.id, "r1")
    assert.equal(out.get("state"), "due")
  })

  it("a save race returns a confirmed winner and rethrows a missing winner (error)", () => {
    const confirmed = new Rec({ id: "c1", scope: "scope1", state: "confirmed" })
    const appTerm = {
      findRecordsByFilter() {
        return [confirmed]
      },
      findRecordById: memberScopes,
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save() {
        throw new Error("unique concern_key")
      },
    }
    // first lookup empty so we take the create path, then race lookup returns confirmed
    let n = 0
    appTerm.findRecordsByFilter = () => {
      n++
      return n === 1 ? [] : [confirmed]
    }
    assert.equal(wired.upsertTask(appTerm, notice, { asId }).id, "c1")

    const appMiss = {
      findRecordsByFilter() {
        return []
      },
      findRecordById: memberScopes,
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save() {
        throw new Error("unique concern_key")
      },
    }
    assert.throws(() => wired.upsertTask(appMiss, notice, { asId }), /unique concern_key/)
  })

  it("a save race on a scope-mismatched cash_order deletes the winner (edge)", () => {
    const raced = new Rec({ id: "r2", scope: "scopeOld", state: "due" })
    let n = 0
    const deleted = []
    const app = {
      findRecordsByFilter() {
        n++
        return n === 1 ? [] : [raced]
      },
      findRecordById: memberScopes,
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save() {
        throw new Error("unique concern_key")
      },
      delete(rec) {
        deleted.push(rec.id)
      },
    }
    assert.throws(
      () =>
        wired.upsertTask(
          app,
          {
            ...notice,
            concern_key: "trip:trip1:cash_order",
            scope_id: "scopeNew",
          },
          { asId }
        ),
      /unique concern_key/
    )
    assert.deepEqual(deleted, ["r2"])
  })

  it("a race lookup or delete failure raises (error)", () => {
    let n = 0
    const appLookup = {
      findRecordsByFilter() {
        n++
        if (n === 1) return []
        throw new Error("race lookup down")
      },
      findRecordById: memberScopes,
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save() {
        throw new Error("unique concern_key")
      },
    }
    assert.throws(() => wired.upsertTask(appLookup, notice, { asId }), /race lookup down/)

    n = 0
    const raced = new Rec({ id: "r3", scope: "scopeOld", state: "due" })
    const appDel = {
      findRecordsByFilter() {
        n++
        return n === 1 ? [] : [raced]
      },
      findRecordById: memberScopes,
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save() {
        throw new Error("unique concern_key")
      },
      delete() {
        throw new Error("race delete down")
      },
    }
    assert.throws(
      () =>
        wired.upsertTask(
          appDel,
          {
            ...notice,
            concern_key: "trip:trip1:cash_order",
            scope_id: "scopeNew",
          },
          { asId }
        ),
      /race delete down/
    )
  })

  it("a failed save on an existing task raises (error)", () => {
    const existing = new Rec({ id: "t1", scope: "scope1", state: "due" })
    const app = {
      findRecordsByFilter() {
        return [existing]
      },
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save() {
        throw new Error("save down")
      },
    }
    assert.throws(() => wired.upsertTask(app, notice, { asId }), /save down/)
  })

  it("a save race returns a dismissed winner (edge)", () => {
    const dismissed = new Rec({ id: "d9", scope: "scope1", state: "dismissed" })
    let n = 0
    const app = {
      findRecordsByFilter() {
        n++
        return n === 1 ? [] : [dismissed]
      },
      findRecordById: memberScopes,
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      save() {
        throw new Error("unique concern_key")
      },
    }
    assert.equal(wired.upsertTask(app, notice, { asId }).id, "d9")
  })

  it("upsertTask returns existing on an unknown skip reason (edge)", () => {
    const cutPath = require.resolve(join(hooksDir, "reminders/task_cutover_lib.js"))
    const cutPathFwd = require.resolve(String(hooksDir).replace(/\\/g, "/") + "/reminders/task_cutover_lib.js")
    const prev = require.cache[cutPath]
    const prevFwd = require.cache[cutPathFwd]
    const existing = new Rec({ id: "keep", scope: "scope1", state: "due" })
    const stub = {
      id: cutPath,
      filename: cutPath,
      loaded: true,
      exports: {
        sanitizeCashOrderNotice: (n) => n,
        planTaskUpsert: () => ({ action: "skip", reason: "other", notice }),
      },
    }
    require.cache[cutPath] = stub
    require.cache[cutPathFwd] = stub
    try {
      const app = {
        findRecordsByFilter() {
          return [existing]
        },
      }
      assert.equal(wired.upsertTask(app, notice, { asId }), existing)
    } finally {
      require.cache[cutPath] = prev
      require.cache[cutPathFwd] = prevFwd
    }
  })

  it("hookRequire uses a relative path when __hooks is empty (edge)", () => {
    const prev = globalThis.__hooks
    globalThis.__hooks = ""
    globalThis.Record = Rec
    try {
      const saved = []
      const app = {
        findRecordsByFilter() {
          return []
        },
        findRecordById: memberScopes,
        findCollectionByNameOrId() {
          return { name: "tasks" }
        },
        save(rec) {
          saved.push(rec)
          return rec
        },
      }
      const out = wired.upsertTask(app, notice, { asId })
      assert.ok(out)
      assert.equal(saved.length, 1)
    } finally {
      globalThis.__hooks = prev
    }
  })

  it("upsertTask raises when findRecordsByFilter is missing (error)", () => {
    assert.throws(
      () => wired.upsertTask({}, notice, { asId }),
      /findRecordsByFilter unavailable/
    )
  })

  it("runEvaluation walks every collection and continues after a failed upsert (expected)", () => {
    const saved = []
    const app = {
      findAllRecords(name) {
        if (name === "documents") {
          return [
            new Rec({
              id: "d1",
              kind: "other",
              expires_on: "2026-09-10",
              watch_rule: [30],
              traveler: "t1",
              scope: "s1",
              created_by: "user1",
            }),
          ]
        }
        if (name === "travelers") {
          return [
            new Rec({
              id: "t1",
              user: "u1",
              scope: "s1",
              nationality: "US",
            }),
          ]
        }
        if (name === "trips") {
          return [
            new Rec({
              id: "trip1",
              scope: "s1",
              start: "2026-09-26",
              end: "2026-10-12",
              reservation: "NCL",
            }),
          ]
        }
        if (name === "days") {
          return [
            new Rec({
              trip: "trip1",
              date: "2026-09-29",
              country: "Canada",
              kind: "port",
            }),
          ]
        }
        if (name === "scopes") {
          return [new Rec({ id: "s1", members: ["u1"], trip: "trip1", owners: ["u1"] })]
        }
        if (name === "cash_plans") {
          return [
            new Rec({
              id: "cp1",
              trip: "trip1",
              scope: "s1",
              country: "Canada",
              currency: "CAD",
              amount: 100,
              pack_version: "2026.08.1",
            }),
          ]
        }
        return []
      },
      findRecordsByFilter() {
        return []
      },
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      findRecordById() {
        throw new Error("missing")
      },
      save(rec) {
        if (saved.length === 0) {
          saved.push("fail")
          throw new Error("first upsert boom")
        }
        saved.push(rec)
        return rec
      },
    }
    const out = wired.runEvaluation(app, "2026-08-11")
    assert.ok(out.notices >= 1)
  })

  it("runEvaluation skips empty nationality and a load failure raises (error)", () => {
    const app = {
      findAllRecords(name) {
        if (name === "travelers") {
          return [new Rec({ id: "t1", user: "u1", scope: "s1", nationality: "" })]
        }
        if (name === "trips") {
          return [new Rec({ id: "trip1", scope: "s1", start: "2026-09-26", end: "2026-10-12", reservation: "" })]
        }
        if (name === "days") {
          return [new Rec({ trip: "trip1", date: "", country: "", kind: "sea" })]
        }
        if (name === "scopes") {
          return [new Rec({ id: "s1", members: ["u1"], trip: "trip1", owners: [""] })]
        }
        if (name === "cash_plans") {
          return [new Rec({ id: "cp1", trip: "trip1", scope: "s1", country: "", currency: "", amount: 0, pack_version: "" })]
        }
        if (name === "documents") return []
        return []
      },
      findRecordsByFilter() {
        return []
      },
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      findRecordById() {
        return new Rec({ owners: [""], created_by: "", user: "" })
      },
      save(rec) {
        return rec
      },
    }
    const out = wired.runEvaluation(app, "2026-08-11")
    assert.equal(typeof out.notices, "number")
    assert.throws(
      () =>
        wired.runEvaluation({
          findAllRecords() {
            throw new Error("load down")
          },
        }),
      /load down/
    )
    assert.equal(
      wired.resolveCreatedBy(
        {
          findRecordById(col) {
            if (col === "documents") return new Rec({ created_by: "" })
            if (col === "travelers") return new Rec({ user: "", created_by: "" })
            if (col === "scopes") return new Rec({ owners: [{ id: "" }] })
            throw new Error("missing")
          },
        },
        { created_by: "", document_id: "d1", traveler_id: "t1", scope_id: "s1" },
        { asId }
      ),
      ""
    )
    const existing = new Rec({ id: "t1", scope: "scope1", state: "" })
    const updated = wired.upsertTask(
      {
        findRecordsByFilter() {
          return [existing]
        },
        findCollectionByNameOrId() {
          return { name: "tasks" }
        },
        save(rec) {
          return rec
        },
      },
      notice
    )
    assert.equal(updated.id, "t1")
  })
})
