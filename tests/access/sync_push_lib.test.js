/**
 * Pure sync-push helpers. No live PocketBase.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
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
class UnauthorizedError extends ApiError {
  constructor(msg) {
    super(msg)
    this.name = "UnauthorizedError"
  }
}
class NotFoundError extends ApiError {
  constructor(msg) {
    super(msg)
    this.name = "NotFoundError"
  }
}

globalThis.BadRequestError = BadRequestError
globalThis.ForbiddenError = ForbiddenError
globalThis.UnauthorizedError = UnauthorizedError
globalThis.NotFoundError = NotFoundError
globalThis.__hooks = hooksDir

let lib

before(() => {
  lib = require(join(hooksDir, "sync_push_lib.js"))
})

function fakeRecord(collection, fields) {
  const data = { ...fields }
  return {
    id: data.id || "",
    collection,
    data,
    get(name) {
      return data[name]
    },
    set(name, value) {
      data[name] = value
      if (name === "id") this.id = value
    },
  }
}

function fieldsList(list) {
  const arr = list.slice()
  arr.getByName = function (name) {
    return arr.find((f) => f.name === name) || null
  }
  return arr
}

function fakeCollection(name, extraFields) {
  const fields = fieldsList(extraFields || [])
  return { id: name, name, fields }
}

function fakeApp(seed) {
  const store = {
    users: (seed.users || []).slice(),
    scopes: (seed.scopes || []).slice(),
    devices: (seed.devices || []).slice(),
    trips: (seed.trips || []).slice(),
    days: (seed.days || []).slice(),
    conflicts: (seed.conflicts || []).slice(),
    expenses: (seed.expenses || []).slice(),
    attribute_packs: (seed.attribute_packs || []).slice(),
    memories: (seed.memories || []).slice(),
    documents: (seed.documents || []).slice(),
    packing_plans: (seed.packing_plans || []).slice(),
  }
  let n = 0
  const collections = {
    days: fakeCollection("days", [
      { name: "place_name", type: "text" },
      { name: "country", type: "text" },
      { name: "trip", type: "relation" },
    ]),
    memories: fakeCollection("memories", [{ name: "media", type: "file" }]),
    documents: fakeCollection("documents", [{ name: "file", type: "file" }]),
    conflicts: fakeCollection("conflicts", []),
    devices: fakeCollection("devices", []),
    trips: fakeCollection("trips", []),
    expenses: fakeCollection("expenses", []),
    attribute_packs: fakeCollection("attribute_packs", []),
    packing_plans: fakeCollection("packing_plans", [
      { name: "lines", type: "json" },
      { name: "prefs", type: "json" },
    ]),
  }
  const app = {
    findRecordById(col, id) {
      const row = (store[col] || []).find((r) => r.id === id)
      if (!row) throw new Error("missing " + col + "/" + id)
      return row
    },
    findFirstRecordByFilter(col, filter, params) {
      const rows = store[col] || []
      let hit = null
      if (col === "conflicts" && params) {
        hit = rows.find(
          (r) =>
            r.get("entity_ref") === params.ref && r.get("field") === params.f
        )
      }
      if (!hit) throw new Error("missing")
      return hit
    },
    findCollectionByNameOrId(name) {
      if (collections[name]) return collections[name]
      return fakeCollection(name, [])
    },
    findAllRecords(col) {
      return store[col] || []
    },
    save(rec) {
      if (!rec.id) {
        rec.id = "id" + ++n
        rec.set("id", rec.id)
      }
      const name =
        rec.collection && rec.collection.name
          ? rec.collection.name
          : rec.collection
      const list = store[name] || (store[name] = [])
      if (list.indexOf(rec) < 0) list.push(rec)
    },
    delete(rec) {
      const name =
        rec.collection && rec.collection.name
          ? rec.collection.name
          : rec.collection
      const list = store[name] || []
      const i = list.findIndex((r) => r === rec || r.id === rec.id)
      if (i >= 0) list.splice(i, 1)
    },
    runInTransaction(fn) {
      return fn(app)
    },
    store,
  }
  return app
}

function pushEvent(app, body, opts) {
  opts = opts || {}
  return {
    auth: opts.auth === undefined ? { id: "u-kelby" } : opts.auth,
    app,
    hasSuperuserAuth() {
      return !!opts.superuser
    },
    requestInfo() {
      return { body }
    },
    json(status, payload) {
      this.status = status
      this.body = payload
      return payload
    },
  }
}

function seedWorld(opts) {
  opts = opts || {}
  const user = fakeRecord("users", { id: "u-kelby" })
  const other = fakeRecord("users", { id: "u-jill" })
  const scope = fakeRecord("scopes", {
    id: "sHome",
    members: opts.members || ["u-kelby"],
    editors: opts.editors || ["u-kelby"],
    owners: opts.owners || ["u-kelby"],
  })
  const trip = fakeRecord("trips", {
    id: "tr1",
    scope: "sHome",
    created_by: "u-kelby",
  })
  const device = fakeRecord("devices", {
    id: "dev1",
    user: "u-kelby",
    scope: "sHome",
    created_by: "u-kelby",
  })
  const device2 = fakeRecord("devices", {
    id: "dev2",
    user: "u-kelby",
    scope: "sHome",
    created_by: "u-kelby",
  })
  const foreign = fakeRecord("devices", {
    id: "dev-j",
    user: "u-jill",
    scope: "sHome",
    created_by: "u-jill",
  })
  const day = fakeRecord("days", {
    id: "day1",
    scope: "sHome",
    created_by: opts.createdBy || "u-kelby",
    trip: "tr1",
    place_name: opts.placeName || "Halifax",
    country: opts.country || "Canada",
    rev: opts.rev == null ? 1 : opts.rev,
    contested_fields: opts.contested || [],
    updated: "2026-08-18T10:00:00.000Z",
  })
  const expense = fakeRecord("expenses", {
    id: "exp1",
    scope: "sHome",
    created_by: "u-kelby",
    note: "taxi",
    rev: 1,
    contested_fields: [],
  })
  const pack = fakeRecord("attribute_packs", {
    id: "pack1",
    scope: "sHome",
    created_by: "u-kelby",
    rev: 1,
    contested_fields: [],
  })
  const memory = fakeRecord("memories", {
    id: "mem1",
    scope: "sHome",
    created_by: "u-kelby",
    rev: 1,
    contested_fields: [],
  })
  const plan = fakeRecord("packing_plans", {
    id: "plan1",
    scope: "sHome",
    created_by: "u-kelby",
    trip: "tr1",
    lines: opts.lines || [{ qty: 1, item: "socks" }],
    prefs: opts.prefs || { rain: true },
    rev: opts.planRev == null ? 2 : opts.planRev,
    contested_fields: [],
    updated: "2026-08-18T10:00:00.000Z",
  })
  const app = fakeApp({
    users: [user, other],
    scopes: [scope],
    trips: [trip],
    devices: [device, device2, foreign],
    days: [day],
    expenses: [expense],
    attribute_packs: [pack],
    memories: [memory],
    packing_plans: [plan],
  })
  return { app, user, other, scope, trip, device, device2, foreign, day, expense, pack, memory, plan }
}

function envelope(extra) {
  return Object.assign(
    {
      collection: "days",
      uuid: "day1",
      user_id: "u-kelby",
      device_id: "dev1",
      updated_at: "2026-08-18T12:00:00.000Z",
      deleted: false,
      base_rev: 1,
      changed: { place_name: "Bedford" },
      base_json: { place_name: "Halifax" },
    },
    extra || {}
  )
}

describe("MERGE_SUBJECTS and COLLECTION_TEMPLATE", () => {
  it("names traveler writes and keeps T6 and pipeline rows out (expected)", () => {
    assert.equal(lib.MERGE_SUBJECTS.days, true)
    assert.equal(lib.MERGE_SUBJECTS.album_exclusions, true)
    assert.equal(lib.MERGE_SUBJECTS.share_proposals, true)
    assert.equal(lib.MERGE_SUBJECTS.conflicts, undefined)
    assert.equal(lib.MERGE_SUBJECTS.artworks, undefined)
    assert.equal(lib.MERGE_SUBJECTS.captions, undefined)
    assert.equal(lib.MERGE_SUBJECTS.devices, undefined)
    assert.equal(lib.COLLECTION_TEMPLATE.days, "T1")
    assert.equal(lib.COLLECTION_TEMPLATE.expenses, "T2")
    assert.equal(lib.COLLECTION_TEMPLATE.attribute_packs, "T3")
    assert.equal(lib.COLLECTION_TEMPLATE.memories, "T4")
    assert.equal(lib.COLLECTION_TEMPLATE.share_proposals, "T4")
    assert.equal(lib.COLLECTION_TEMPLATE.album_exclusions, "T1")
  })
})

describe("mergeField", () => {
  it("applies when base_rev equals rev (expected)", () => {
    assert.equal(
      lib.mergeField({
        baseRev: 2,
        serverRev: 2,
        baseValue: "Halifax",
        serverValue: "Halifax",
        incomingValue: "Bedford",
        deleted: false,
        serverDeleted: false,
        alreadyContested: false,
      }),
      "applied"
    )
  })

  it("applies an independent later write (expected)", () => {
    assert.equal(
      lib.mergeField({
        baseRev: 1,
        serverRev: 2,
        baseValue: "Halifax",
        serverValue: "Halifax",
        incomingValue: "Bedford",
        deleted: false,
        serverDeleted: false,
        alreadyContested: false,
      }),
      "applied"
    )
  })

  it("marks convergent when incoming already matches the server (expected)", () => {
    assert.equal(
      lib.mergeField({
        baseRev: 1,
        serverRev: 2,
        baseValue: "Halifax",
        serverValue: "Dartmouth",
        incomingValue: "Dartmouth",
        deleted: false,
        serverDeleted: false,
        alreadyContested: false,
      }),
      "convergent"
    )
  })

  it("conflicts when both sides changed the field (expected)", () => {
    assert.equal(
      lib.mergeField({
        baseRev: 1,
        serverRev: 2,
        baseValue: "Halifax",
        serverValue: "Dartmouth",
        incomingValue: "Bedford",
        deleted: false,
        serverDeleted: false,
        alreadyContested: false,
      }),
      "conflict"
    )
  })

  it("returns delete_applied on a sequential delete (expected)", () => {
    assert.equal(
      lib.mergeField({
        baseRev: 3,
        serverRev: 3,
        baseValue: "Halifax",
        serverValue: "Halifax",
        incomingValue: "Halifax",
        deleted: true,
        serverDeleted: false,
        alreadyContested: false,
      }),
      "delete_applied"
    )
  })

  it("returns delete_conflict when a delete meets a later write (expected)", () => {
    assert.equal(
      lib.mergeField({
        baseRev: 1,
        serverRev: 2,
        baseValue: "Halifax",
        serverValue: "Dartmouth",
        incomingValue: "Halifax",
        deleted: true,
        serverDeleted: false,
        alreadyContested: false,
      }),
      "delete_conflict"
    )
  })

  it("returns delete_conflict when an edit meets a deleted server row (expected)", () => {
    assert.equal(
      lib.mergeField({
        baseRev: 1,
        serverRev: 2,
        baseValue: "Halifax",
        serverValue: "Halifax",
        incomingValue: "Bedford",
        deleted: false,
        serverDeleted: true,
        alreadyContested: false,
      }),
      "delete_conflict"
    )
  })

  it("keeps an already-contested field as conflict even when base_rev equals rev (expected)", () => {
    assert.equal(
      lib.mergeField({
        baseRev: 3,
        serverRev: 3,
        baseValue: "Dartmouth",
        serverValue: "Dartmouth",
        incomingValue: "Halifax",
        deleted: false,
        serverDeleted: false,
        alreadyContested: true,
      }),
      "conflict"
    )
  })

  it("does not sequential-apply an already-contested field (edge)", () => {
    const outcome = lib.mergeField({
      baseRev: 3,
      serverRev: 3,
      baseValue: "Dartmouth",
      serverValue: "Dartmouth",
      incomingValue: "Halifax",
      deleted: false,
      serverDeleted: false,
      alreadyContested: true,
    })
    assert.equal(outcome, "conflict")
    assert.notEqual(outcome, "applied")
  })
})

describe("valuesEqual and normalizeValue", () => {
  it("treats a relation object as its id (expected)", () => {
    assert.equal(lib.valuesEqual({ id: "abc" }, "abc"), true)
    assert.equal(
      lib.valuesEqual(
        { id: "abc", collectionId: "col", collectionName: "days" },
        "abc"
      ),
      true
    )
  })

  it("does not treat null and missing as equal (edge)", () => {
    assert.equal(lib.valuesEqual(null, undefined), false)
    assert.equal(lib.valuesEqual(null, null), true)
    assert.equal(lib.valuesEqual("Halifax", "Dartmouth"), false)
  })

  it("normalizes date strings and Date objects (edge)", () => {
    const iso = "2026-09-27T00:00:00.000Z"
    assert.equal(lib.valuesEqual(new Date(iso), iso), true)
    assert.equal(lib.valuesEqual("2026-09-27 00:00:00.000Z", iso), true)
    assert.equal(lib.valuesEqual("Halifax", "Halifax"), true)
  })

  it("compares nested objects after normalize (edge)", () => {
    assert.equal(lib.valuesEqual({ a: 1, b: 2 }, { b: 2, a: 1 }), true)
    assert.equal(lib.valuesEqual({ a: 1 }, { a: 2 }), false)
    assert.equal(lib.valuesEqual(["x"], ["x"]), true)
  })
})

describe("parsePushRequest", () => {
  it("accepts a well-formed envelope (expected)", () => {
    const parsed = lib.parsePushRequest(envelope())
    assert.equal(parsed.ok, true)
    assert.equal(parsed.collection, "days")
    assert.equal(parsed.uuid, "day1")
    assert.equal(parsed.base_rev, 1)
    assert.equal(parsed.changed.place_name, "Bedford")
  })

  it("rejects missing fields, empty changed, and an unknown collection (error)", () => {
    assert.equal(lib.parsePushRequest(null).ok, false)
    assert.match(lib.parsePushRequest({}).error, /collection/)
    assert.match(
      lib.parsePushRequest(envelope({ collection: "conflicts" })).error,
      /merge subject/
    )
    assert.match(lib.parsePushRequest(envelope({ uuid: "" })).error, /uuid/)
    assert.match(lib.parsePushRequest(envelope({ user_id: "" })).error, /user_id/)
    assert.match(
      lib.parsePushRequest(envelope({ device_id: "" })).error,
      /device_id/
    )
    assert.match(
      lib.parsePushRequest(envelope({ changed: {} })).error,
      /changed/
    )
    assert.equal(lib.parsePushRequest(envelope({ changed: {}, deleted: true })).ok, true)
  })

  it("rejects a non-integer base_rev and a server-owned changed key (error)", () => {
    assert.match(
      lib.parsePushRequest(envelope({ base_rev: 1.5 })).error,
      /base_rev/
    )
    assert.match(
      lib.parsePushRequest(envelope({ base_rev: -1 })).error,
      /base_rev/
    )
    assert.match(
      lib.parsePushRequest(envelope({ changed: { rev: 9 }, base_json: { rev: 1 } })).error,
      /server-owned|rev/
    )
    assert.match(
      lib.parsePushRequest(
        envelope({ changed: { scope: "sX" }, base_json: { scope: "sHome" } })
      ).error,
      /server-owned|scope/
    )
    assert.match(
      lib.parsePushRequest(
        envelope({
          changed: { created_by: "u-x" },
          base_json: { created_by: "u-kelby" },
        })
      ).error,
      /server-owned|created_by/
    )
  })

  it("allows scope in changed only when base_rev is 0 (expected)", () => {
    const create = lib.parsePushRequest(
      envelope({
        collection: "trips",
        uuid: "tr-new",
        base_rev: 0,
        changed: {
          type: "cruise",
          name: "Escape",
          start: "2026-09-26",
          end: "2026-10-12",
          scope: "sHome",
        },
      })
    )
    assert.equal(create.ok, true)
    assert.equal(create.changed.scope, "sHome")
    assert.match(
      lib.parsePushRequest(
        envelope({
          collection: "trips",
          uuid: "tr1",
          base_rev: 1,
          changed: { scope: "sHome" },
          base_json: { scope: "sHome" },
        })
      ).error,
      /server-owned|scope/
    )
  })

  it("rejects a file-typed changed key (error)", () => {
    const memories = fakeCollection("memories", [{ name: "media", type: "file" }])
    const documents = fakeCollection("documents", [{ name: "file", type: "file" }])
    const mem = lib.parsePushRequest(
      envelope({
        collection: "memories",
        uuid: "mem1",
        changed: { media: "shot.jpg" },
        base_json: { media: "" },
      }),
      memories
    )
    assert.equal(mem.ok, false)
    assert.match(mem.error, /file/)
    const doc = lib.parsePushRequest(
      envelope({
        collection: "documents",
        uuid: "doc1",
        changed: { file: "visa.pdf" },
        base_json: { file: "" },
      }),
      documents
    )
    assert.equal(doc.ok, false)
    assert.match(doc.error, /file/)
  })
})

describe("refuseRawUpdate", () => {
  it("lets a superuser through (expected)", () => {
    let next = 0
    const e = {
      hasSuperuserAuth() {
        return true
      },
      collection: { name: "days" },
      record: { id: "day1" },
      auth: { id: "u-kelby" },
      next() {
        next += 1
      },
    }
    lib.refuseRawUpdate(e)
    assert.equal(next, 1)
  })

  it("lets an exempt collection through (expected)", () => {
    let next = 0
    const e = {
      hasSuperuserAuth() {
        return false
      },
      collection: { name: "conflicts" },
      record: { id: "cnf1" },
      auth: { id: "u-kelby" },
      next() {
        next += 1
      },
    }
    lib.refuseRawUpdate(e)
    assert.equal(next, 1)
  })

  it("refuses a merge subject with the skip-route text (expected)", () => {
    const e = {
      hasSuperuserAuth() {
        return false
      },
      collection: { name: "days" },
      record: { id: "day1" },
      auth: { id: "u-kelby" },
      next() {},
    }
    assert.throws(
      () => lib.refuseRawUpdate(e),
      (err) => {
        assert.equal(err.name, "ForbiddenError")
        assert.match(String(err.value), /this collection updates through POST \/api\/tp\/sync\/push/)
        return true
      }
    )
  })
})

describe("assertMayPush", () => {
  it("admits a T1 editor who is a current member (expected)", () => {
    const { app, day } = seedWorld()
    lib.assertMayPush(app, "days", day, "u-kelby")
  })

  it("refuses a T1 member who is not an editor (error)", () => {
    const { app, day } = seedWorld({
      members: ["u-kelby", "u-jill"],
      editors: ["u-kelby"],
      owners: ["u-kelby"],
    })
    assert.throws(() => lib.assertMayPush(app, "days", day, "u-jill"), ForbiddenError)
  })

  it("admits T2 and T4 only for created_by (expected)", () => {
    const { app, expense, memory } = seedWorld({
      members: ["u-kelby", "u-jill"],
      editors: ["u-kelby"],
      owners: ["u-kelby"],
    })
    lib.assertMayPush(app, "expenses", expense, "u-kelby")
    lib.assertMayPush(app, "memories", memory, "u-kelby")
    assert.throws(
      () => lib.assertMayPush(app, "expenses", expense, "u-jill"),
      ForbiddenError
    )
  })

  it("admits T3 only for an owner (expected)", () => {
    const { app, pack } = seedWorld({
      members: ["u-kelby", "u-jill"],
      editors: ["u-kelby", "u-jill"],
      owners: ["u-kelby"],
    })
    lib.assertMayPush(app, "attribute_packs", pack, "u-kelby")
    assert.throws(
      () => lib.assertMayPush(app, "attribute_packs", pack, "u-jill"),
      ForbiddenError
    )
  })

  it("refuses a departed editor (error)", () => {
    const { app, day, scope } = seedWorld({
      members: ["u-jill"],
      editors: ["u-kelby"],
      owners: ["u-jill"],
    })
    scope.set("members", ["u-jill"])
    assert.throws(() => lib.assertMayPush(app, "days", day, "u-kelby"), ForbiddenError)
  })
})

describe("shouldSkipDuplicateVersion", () => {
  it("skips the last entry from the same device with the same value (expected)", () => {
    const versions = [
      { rev: 2, value: "Dartmouth", by: "u-kelby", device_id: "dev1" },
    ]
    assert.equal(
      lib.shouldSkipDuplicateVersion(versions, "dev1", "Dartmouth"),
      true
    )
    assert.equal(
      lib.shouldSkipDuplicateVersion(versions, "dev1", "Halifax"),
      false
    )
    assert.equal(
      lib.shouldSkipDuplicateVersion(versions, "dev2", "Dartmouth"),
      false
    )
    assert.equal(lib.shouldSkipDuplicateVersion([], "dev1", "x"), false)
  })
})

describe("handlePush", () => {
  before(() => {
    globalThis.Record = function Record(col) {
      const name = col && col.name ? col.name : col
      return fakeRecord(name, {})
    }
  })

  it("conflicts Halifax / Dartmouth / Bedford and keeps Dartmouth (expected)", () => {
    const { app, day } = seedWorld({ placeName: "Dartmouth", rev: 2 })
    const e = pushEvent(
      app,
      envelope({
        base_rev: 1,
        changed: { place_name: "Bedford" },
        base_json: { place_name: "Halifax" },
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    assert.equal(day.get("place_name"), "Dartmouth")
    assert.equal(day.get("rev"), 3)
    assert.equal(day.get("contested_fields").includes("place_name"), true)
    assert.equal(e.body.fields.place_name.outcome, "conflict")
    assert.equal(app.store.conflicts.length, 1)
    const versions = app.store.conflicts[0].get("versions")
    assert.equal(versions.length, 2)
    assert.equal(versions[0].value, "Dartmouth")
    assert.equal(versions[0].by, "u-kelby")
    assert.equal(versions[1].value, "Bedford")
    assert.equal(versions[1].device_id, "dev1")
    assert.equal(app.store.conflicts[0].get("rev") > 0, true)
  })

  it("applies a sequential write when base_rev equals rev (expected)", () => {
    const { app, day } = seedWorld({ placeName: "Halifax", rev: 1 })
    const e = pushEvent(
      app,
      envelope({
        base_rev: 1,
        changed: { place_name: "Bedford" },
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    assert.equal(day.get("place_name"), "Bedford")
    assert.equal(day.get("rev"), 2)
    assert.equal((day.get("contested_fields") || []).length, 0)
    assert.equal(e.body.fields.place_name.outcome, "applied")
    assert.equal(app.store.conflicts.length, 0)
  })

  it("merges an independent field and leaves the other (expected)", () => {
    const { app, day } = seedWorld({
      placeName: "Halifax",
      country: "US",
      rev: 2,
    })
    const e = pushEvent(
      app,
      envelope({
        base_rev: 1,
        changed: { place_name: "Bedford" },
        base_json: { place_name: "Halifax" },
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    assert.equal(day.get("place_name"), "Bedford")
    assert.equal(day.get("country"), "US")
    assert.equal(e.body.fields.place_name.outcome, "applied")
    assert.equal((day.get("contested_fields") || []).length, 0)
  })

  it("applies a convergent value without a conflict row (expected)", () => {
    const { app, day } = seedWorld({ placeName: "Dartmouth", rev: 2 })
    const e = pushEvent(
      app,
      envelope({
        base_rev: 1,
        changed: { place_name: "Dartmouth" },
        base_json: { place_name: "Halifax" },
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    assert.equal(day.get("place_name"), "Dartmouth")
    assert.equal(e.body.fields.place_name.outcome, "convergent")
    assert.equal(app.store.conflicts.length, 0)
  })

  it("keeps the stored value when an already-contested field is pushed again (expected)", () => {
    const { app, day } = seedWorld({
      placeName: "Dartmouth",
      rev: 3,
      contested: ["place_name"],
    })
    const existing = fakeRecord("conflicts", {
      id: "cnf1",
      entity_ref: "days/day1",
      field: "place_name",
      versions: [
        { rev: 2, value: "Dartmouth", by: "u-kelby", device_id: "" },
        { rev: 3, value: "Bedford", by: "u-kelby", device_id: "dev1" },
      ],
      rev: 1,
      scope: "sHome",
      created_by: "u-kelby",
    })
    app.store.conflicts.push(existing)
    const e = pushEvent(
      app,
      envelope({
        base_rev: 3,
        changed: { place_name: "Halifax" },
        base_json: { place_name: "Dartmouth" },
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    assert.equal(day.get("place_name"), "Dartmouth")
    assert.equal(day.get("contested_fields").includes("place_name"), true)
    const versions = existing.get("versions")
    assert.equal(versions[versions.length - 1].value, "Halifax")
  })

  it("reads contested_fields from JSONRaw bytes (edge)", () => {
    const { app, day } = seedWorld({
      placeName: "Dartmouth",
      rev: 3,
      contested: Array.from(Buffer.from('["place_name"]', "utf8")),
    })
    const e = pushEvent(
      app,
      envelope({
        base_rev: 3,
        changed: { place_name: "Halifax" },
        updated_at: "",
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    assert.equal(day.get("place_name"), "Dartmouth")
    assert.equal(e.body.fields.place_name.outcome, "conflict")
  })

  it("skips a duplicate last version from the same device (edge)", () => {
    const { app, day } = seedWorld({
      placeName: "Dartmouth",
      rev: 3,
      contested: ["place_name"],
    })
    const existing = fakeRecord("conflicts", {
      id: "cnf1",
      entity_ref: "days/day1",
      field: "place_name",
      versions: [
        { rev: 2, value: "Dartmouth", by: "u-kelby", device_id: "" },
        { rev: 3, value: "Bedford", by: "u-kelby", device_id: "dev1" },
      ],
      rev: 2,
      scope: "sHome",
      created_by: "u-kelby",
    })
    app.store.conflicts.push(existing)
    const e = pushEvent(
      app,
      envelope({
        base_rev: 3,
        changed: { place_name: "Bedford" },
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    assert.equal(day.get("place_name"), "Dartmouth")
    assert.equal(existing.get("versions").length, 2)
  })

  it("treats same-user two-device as a conflict (expected)", () => {
    const { app, day } = seedWorld({ placeName: "Bedford", rev: 2 })
    const e = pushEvent(
      app,
      envelope({
        device_id: "dev2",
        base_rev: 1,
        changed: { place_name: "Dartmouth" },
        base_json: { place_name: "Halifax" },
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    assert.equal(day.get("place_name"), "Bedford")
    assert.equal(e.body.fields.place_name.outcome, "conflict")
  })

  it("returns 400 with the delete token and writes nothing (expected)", () => {
    const { app, day } = seedWorld({ placeName: "Halifax", rev: 1 })
    const e = pushEvent(
      app,
      envelope({
        deleted: true,
        changed: {},
        base_rev: 1,
      })
    )
    assert.throws(
      () => lib.handlePush(e),
      (err) => {
        assert.equal(err.name, "BadRequestError")
        assert.equal(err.value, "deletes are not enabled")
        return true
      }
    )
    assert.equal(day.get("place_name"), "Halifax")
    assert.equal(day.get("rev"), 1)
    assert.equal(app.store.conflicts.length, 0)
  })

  it("opens __deleted on a delete_conflict and keeps the row (expected)", () => {
    const { app, day } = seedWorld({ placeName: "Dartmouth", rev: 2 })
    const e = pushEvent(
      app,
      envelope({
        deleted: true,
        changed: {},
        base_rev: 1,
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    assert.equal(day.get("place_name"), "Dartmouth")
    assert.equal(day.get("contested_fields").includes("__deleted"), true)
    assert.equal(app.store.conflicts[0].get("field"), "__deleted")
  })

  it("creates a trip from an explicit scope in changed (expected)", () => {
    const { app } = seedWorld()
    const e = pushEvent(
      app,
      envelope({
        collection: "trips",
        uuid: "tr-new",
        base_rev: 0,
        changed: {
          type: "cruise",
          name: "Escape",
          start: "2026-09-26",
          end: "2026-10-12",
          scope: "sHome",
        },
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    const created = app.store.trips.find((t) => t.id === "tr-new")
    assert.ok(created)
    assert.equal(created.get("scope"), "sHome")
    assert.equal(created.get("created_by"), "u-kelby")
    assert.equal(created.get("rev"), 1)
  })

  it("refuses scope in changed on an update even when base_rev is 0 (error)", () => {
    const { app, day } = seedWorld({ rev: 0, placeName: "Halifax" })
    assert.throws(
      () =>
        lib.handlePush(
          pushEvent(
            app,
            envelope({
              base_rev: 0,
              changed: { scope: "sHome", place_name: "Bedford" },
            })
          )
        ),
      (err) => {
        assert.equal(err.name, "BadRequestError")
        assert.match(String(err.value), /server-owned|scope/)
        return true
      }
    )
    assert.equal(day.get("place_name"), "Halifax")
  })

  it("applies an independent packing_plans.lines JSON field from JSONRaw (expected)", () => {
    const ancestor = [{ qty: 1, item: "socks" }]
    const incoming = [{ qty: 2, item: "socks" }]
    const { app, plan } = seedWorld({
      lines: Array.from(Buffer.from(JSON.stringify(ancestor), "utf8")),
      prefs: { rain: true },
      planRev: 2,
    })
    const e = pushEvent(
      app,
      envelope({
        collection: "packing_plans",
        uuid: "plan1",
        base_rev: 1,
        changed: { lines: incoming },
        base_json: { lines: ancestor },
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    assert.equal(e.body.fields.lines.outcome, "applied")
    assert.deepEqual(plan.get("lines"), incoming)
    assert.equal((plan.get("contested_fields") || []).length, 0)
  })

  it("stores the parsed JSON incumbent on a lines conflict (expected)", () => {
    const serverLines = [{ qty: 1, item: "socks" }]
    const { app, plan } = seedWorld({
      lines: Array.from(Buffer.from(JSON.stringify(serverLines), "utf8")),
      planRev: 2,
    })
    const e = pushEvent(
      app,
      envelope({
        collection: "packing_plans",
        uuid: "plan1",
        base_rev: 1,
        changed: { lines: [{ qty: 2, item: "socks" }] },
        base_json: { lines: [{ qty: 0, item: "socks" }] },
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    assert.equal(e.body.fields.lines.outcome, "conflict")
    assert.deepEqual(plan.get("lines"), Array.from(Buffer.from(JSON.stringify(serverLines), "utf8")))
    const versions = app.store.conflicts[0].get("versions")
    assert.deepEqual(versions[0].value, serverLines)
    assert.equal(Array.isArray(versions[0].value), true)
  })

  it("creates a missing row when base_rev is 0 (expected)", () => {
    const { app } = seedWorld()
    const e = pushEvent(
      app,
      envelope({
        uuid: "day-new",
        base_rev: 0,
        changed: {
          trip: "tr1",
          place_name: "Halifax",
          date: "2026-09-27",
          kind: "port",
          segment_time_offset_min: -180,
        },
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    const created = app.store.days.find((d) => d.id === "day-new")
    assert.ok(created)
    assert.equal(created.get("place_name"), "Halifax")
    assert.equal(created.get("created_by"), "u-kelby")
    assert.equal(created.get("rev"), 1)
    assert.deepEqual(created.get("contested_fields") || [], [])
  })

  it("refuses a days create whose changed omits segment_time_offset_min (error)", () => {
    const { app } = seedWorld()
    assert.throws(
      () =>
        lib.handlePush(
          pushEvent(
            app,
            envelope({
              uuid: "day-omit",
              base_rev: 0,
              changed: { trip: "tr1", date: "2026-09-27", kind: "port" },
            })
          )
        ),
      (err) =>
        err instanceof BadRequestError &&
        /days\.segment_time_offset_min is required/.test(String(err.message))
    )
    assert.equal(
      (app.store.days || []).some((d) => d.id === "day-omit"),
      false
    )
  })

  it("stores a days create with segment_time_offset_min 0 (expected)", () => {
    const { app } = seedWorld()
    const e = pushEvent(
      app,
      envelope({
        uuid: "day-zero",
        base_rev: 0,
        changed: {
          trip: "tr1",
          date: "2026-09-27",
          kind: "port",
          segment_time_offset_min: 0,
        },
      })
    )
    lib.handlePush(e)
    assert.equal(e.status, 200)
    const created = app.store.days.find((d) => d.id === "day-zero")
    assert.ok(created)
    assert.equal(created.get("segment_time_offset_min"), 0)
  })

  it("refuses a days merge that sets segment_time_offset_min to null (error)", () => {
    const { app } = seedWorld()
    assert.throws(
      () =>
        lib.handlePush(
          pushEvent(
            app,
            envelope({
              base_rev: 1,
              changed: { segment_time_offset_min: null },
              base_json: { segment_time_offset_min: -180 },
            })
          )
        ),
      (err) =>
        err instanceof BadRequestError &&
        /days\.segment_time_offset_min is required/.test(String(err.message))
    )
  })

  it("returns 404 when the subject is missing and base_rev is greater than 0 (error)", () => {
    const { app } = seedWorld()
    assert.throws(
      () =>
        lib.handlePush(
          pushEvent(app, envelope({ uuid: "missing", base_rev: 1 }))
        ),
      NotFoundError
    )
  })

  it("refuses a superuser session and a missing auth (error)", () => {
    const { app } = seedWorld()
    assert.throws(
      () => lib.handlePush(pushEvent(app, envelope(), { superuser: true })),
      ForbiddenError
    )
    assert.throws(
      () => lib.handlePush(pushEvent(app, envelope(), { auth: null })),
      UnauthorizedError
    )
    assert.throws(() => lib.handlePush(null), BadRequestError)
  })

  it("refuses a mismatched user_id and a foreign device (error)", () => {
    const { app, day } = seedWorld()
    assert.throws(
      () =>
        lib.handlePush(pushEvent(app, envelope({ user_id: "u-jill" }))),
      ForbiddenError
    )
    assert.throws(
      () =>
        lib.handlePush(pushEvent(app, envelope({ device_id: "dev-j" }))),
      ForbiddenError
    )
    assert.throws(
      () =>
        lib.handlePush(pushEvent(app, envelope({ device_id: "no-such" }))),
      ForbiddenError
    )
    assert.equal(day.get("place_name"), "Halifax")
  })

  it("refuses a base_rev ahead of the server and a missing base_json (error)", () => {
    const { app, day } = seedWorld({ rev: 2, placeName: "Dartmouth" })
    assert.throws(
      () => lib.handlePush(pushEvent(app, envelope({ base_rev: 9 }))),
      BadRequestError
    )
    assert.throws(
      () =>
        lib.handlePush(
          pushEvent(
            app,
            envelope({
              base_rev: 1,
              changed: { place_name: "Bedford" },
              base_json: {},
            })
          )
        ),
      BadRequestError
    )
    assert.equal(day.get("place_name"), "Dartmouth")
  })

  it("refuses a member who is not an editor (error)", () => {
    const { app, day } = seedWorld({
      members: ["u-kelby", "u-jill"],
      editors: ["u-kelby"],
      owners: ["u-kelby"],
    })
    const e = pushEvent(app, envelope({ user_id: "u-jill", device_id: "dev-j" }), {
      auth: { id: "u-jill" },
    })
    assert.throws(() => lib.handlePush(e), ForbiddenError)
    assert.equal(day.get("place_name"), "Halifax")
  })

  it("covers request body miss, no-transaction rollback, and Record miss (edge)", () => {
    const { app } = seedWorld()
    const boom = pushEvent(app, envelope())
    boom.requestInfo = () => {
      throw new Error("no body")
    }
    assert.throws(() => lib.handlePush(boom), BadRequestError)

    const noInfo = { app, auth: { id: "u-kelby" }, hasSuperuserAuth: () => false }
    assert.throws(() => lib.handlePush(noInfo), BadRequestError)

    delete app.runInTransaction
    const realSave = app.save
    app.save = function (rec) {
      realSave(rec)
      if (rec.collection === "conflicts") throw new Error("conflict write failed")
    }
    const { day } = seedWorld({ placeName: "Dartmouth", rev: 2 })
    const app2 = seedWorld({ placeName: "Dartmouth", rev: 2 }).app
    delete app2.runInTransaction
    const save2 = app2.save
    app2.save = function (rec) {
      save2(rec)
      if (rec.collection === "conflicts") throw new Error("conflict write failed")
    }
    assert.throws(
      () =>
        lib.handlePush(
          pushEvent(
            app2,
            envelope({
              base_rev: 1,
              changed: { place_name: "Bedford" },
              base_json: { place_name: "Halifax" },
            })
          )
        ),
      /conflict write failed/
    )
    assert.equal(app2.store.days[0].get("place_name"), "Dartmouth")

    const prev = globalThis.Record
    globalThis.Record = undefined
    try {
      assert.throws(
        () =>
          lib.handlePush(
            pushEvent(
              seedWorld().app,
              envelope({
                uuid: "day-new2",
                base_rev: 0,
                changed: { trip: "tr1", place_name: "Halifax" },
              })
            )
          ),
        /Record constructor unavailable/
      )
    } finally {
      globalThis.Record = prev
    }
    void day
    void realSave
  })
})

describe("json coerce and leftover branches", () => {
  it("coerces JSONRaw bytes and string() wrappers (expected)", () => {
    const bytes = Array.from(Buffer.from('["place_name"]', "utf8"))
    assert.deepEqual(lib.asStringList(bytes), ["place_name"])
    assert.deepEqual(
      lib.asVersions({
        string() {
          return '[{"rev":1}]'
        },
      }),
      [{ rev: 1 }]
    )
    assert.deepEqual(lib.asStringList("not-json"), [])
    assert.deepEqual(lib.asVersions("not-json"), [])
    assert.deepEqual(lib.asStringList(null), [])
    assert.deepEqual(lib.asVersions(null), [])
    assert.deepEqual(lib.asStringList({ foo: 1 }), [])
    assert.deepEqual(lib.asVersions({ foo: 1 }), [])
    assert.equal(lib.coerceJsonRaw(null), null)
    assert.deepEqual(lib.coerceJsonRaw(["place_name"]), ["place_name"])
    const boom = {
      string() {
        throw new Error("nope")
      },
    }
    assert.equal(lib.coerceJsonRaw(boom), boom)
  })

  it("covers asId, asIdList, and relation-shape leftovers (edge)", () => {
    assert.equal(lib.asId(null), "")
    assert.equal(lib.asId("abc"), "abc")
    assert.equal(lib.asId({ id: "x" }), "x")
    assert.equal(lib.asId({}), "")
    assert.deepEqual(lib.asIdList(null), [])
    assert.deepEqual(lib.asIdList("u1"), ["u1"])
    assert.deepEqual(lib.asIdList({ id: "u1" }), ["u1"])
    assert.deepEqual(lib.asIdList({ foo: 1 }), [])
    assert.deepEqual(lib.asIdList(["u1", { id: "u2" }, null, {}]), ["u1", "u2"])
    assert.equal(lib.valuesEqual({ id: "x", extra: 1 }, "x"), false)
    assert.equal(lib.mergeField(null), "applied")
    assert.equal(
      lib.mergeField({
        baseRev: 9,
        serverRev: 1,
        baseValue: "a",
        serverValue: "b",
        incomingValue: "c",
      }),
      "conflict"
    )
    const zeroDate = {
      isZero() {
        return true
      },
    }
    assert.equal(lib.normalizeValue(zeroDate), zeroDate)
    const dated = {
      isZero() {
        throw new Error("isZero failed")
      },
      string() {
        return "2026-09-27T00:00:00.000Z"
      },
    }
    assert.equal(lib.normalizeValue(dated), "2026-09-27T00:00:00.000Z")
    const stringBoom = {
      string() {
        throw new Error("string failed")
      },
    }
    assert.equal(typeof lib.normalizeValue(stringBoom), "object")
  })

  it("covers leftover coerce, refuse, and handlePush branches (edge)", () => {
    const objBytes = Array.from(Buffer.from('{"a":1}', "utf8"))
    assert.equal(lib.coerceJsonRaw(objBytes), '{"a":1}')
    assert.deepEqual(lib.asStringList(["place_name", "", null]), ["place_name"])
    assert.equal(typeof lib.normalizeValue("2026-99-99"), "string")
    assert.equal(lib.shouldSkipDuplicateVersion([null], "dev1", "x"), false)
    assert.equal(lib.shouldSkipDuplicateVersion(null, "dev1", "x"), false)
    let next = 0
    lib.refuseRawUpdate({
      hasSuperuserAuth() {
        return false
      },
      collection: {},
      next() {
        next += 1
      },
    })
    assert.equal(next, 1)
    const { app } = seedWorld()
    assert.throws(
      () =>
        lib.handlePush(
          pushEvent(
            app,
            envelope({ uuid: "gone", deleted: true, changed: {}, base_rev: 0 })
          )
        ),
      BadRequestError
    )
    app.findCollectionByNameOrId = function () {
      throw new Error("no schema")
    }
    const e = pushEvent(
      app,
      envelope({
        base_rev: 1,
        changed: { place_name: "Bedford" },
      })
    )
    e.hasSuperuserAuth = function () {
      throw new Error("auth probe failed")
    }
    lib.handlePush(e)
    assert.equal(e.status, 200)
  })

  it("covers parse leftovers, refuse miss, and unknown template (error)", () => {
    assert.equal(
      lib.parsePushRequest(envelope({ deleted: true, changed: null })).ok,
      true
    )
    assert.match(
      lib.parsePushRequest(envelope({ base_json: ["nope"] })).error,
      /base_json/
    )
    assert.match(
      lib.parsePushRequest(envelope({ changed: ["nope"] })).error,
      /changed/
    )
    assert.equal(lib.fileFieldNames(null).length, 0)
    assert.equal(lib.fileFieldNames({ fields: [null, { type: "text" }] }).length, 0)
    lib.refuseRawUpdate(null)
    let next = 0
    lib.refuseRawUpdate({
      hasSuperuserAuth() {
        throw new Error("auth probe failed")
      },
      collection: { name: "conflicts" },
      next() {
        next += 1
      },
    })
    assert.equal(next, 1)
    const { app, day } = seedWorld()
    assert.throws(
      () => lib.assertMayPush(app, "not-a-col", day, "u-kelby"),
      ForbiddenError
    )
  })
})

describe("sync_push.pb.js route registration", () => {
  it("registers POST /api/tp/sync/push and the refuse hook", () => {
    const routes = []
    const updateHooks = []
    globalThis.routerAdd = function (method, path, handler, mw) {
      routes.push({ method, path, handler, mw })
    }
    globalThis.onRecordUpdateRequest = function (handler) {
      updateHooks.push(handler)
    }
    globalThis.$apis = {
      requireAuth(col) {
        return { kind: "requireAuth", col }
      },
    }
    require(join(hooksDir, "sync_push.pb.js"))
    assert.equal(routes.length, 1)
    assert.equal(routes[0].method, "POST")
    assert.equal(routes[0].path, "/api/tp/sync/push")
    assert.equal(routes[0].mw.kind, "requireAuth")
    assert.equal(routes[0].mw.col, "users")
    assert.equal(updateHooks.length, 1)

    globalThis.Record = function Record(col) {
      const name = col && col.name ? col.name : col
      return fakeRecord(name, {})
    }
    const { app, day } = seedWorld({ placeName: "Halifax", rev: 1 })
    const e = pushEvent(
      app,
      envelope({
        base_rev: 1,
        changed: { place_name: "Bedford" },
      })
    )
    routes[0].handler(e)
    assert.equal(e.status, 200)
    assert.equal(day.get("place_name"), "Bedford")

    let next = 0
    assert.throws(
      () =>
        updateHooks[0]({
          hasSuperuserAuth() {
            return false
          },
          collection: { name: "days" },
          record: { id: "day1" },
          auth: { id: "u-kelby" },
          next() {
            next += 1
          },
        }),
      ForbiddenError
    )
    assert.equal(next, 0)
  })
})
