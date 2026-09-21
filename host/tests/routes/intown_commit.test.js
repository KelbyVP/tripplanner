/**
 * Tests for Brief 20 / PR 8: POST /api/tp/intown/commit route.
 */
import { describe, it, before, after } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const intownLib = require(join(root, "host/pb_hooks/intown_lib.js"))
const scopeLib = require(join(root, "host/pb_hooks/scope_lib.js"))

function makeRecord(collection, values) {
  const data = { ...values }
  return {
    id: data.id || "",
    collectionName: collection,
    get: (k) => data[k],
    set: (k, v) => {
      data[k] = v
    },
    collection: () => ({ name: collection }),
    data,
  }
}

function makeApp(seed) {
  const rows = new Map()
  for (const [collection, list] of Object.entries(seed || {})) {
    rows.set(collection, list.map((v) => makeRecord(collection, v)))
  }
  let nextId = 1
  const saved = []
  return {
    rows,
    saved,
    list(collection) {
      return rows.get(collection) || []
    },
    findCollectionByNameOrId(name) {
      return { name, id: name + "Id" }
    },
    findRecordById(collection, id) {
      const found = this.list(collection).find((r) => String(r.id) === String(id))
      if (!found) throw new Error("not found: " + collection + " " + id)
      return found
    },
    save(record) {
      if (!record.id) {
        record.id = "rec_" + nextId++
        record.data.id = record.id
        // Enforce the model hook kernel: assertCreateAuthor!
        const scopeId = record.get("scope")
        if (scopeId && record.collectionName !== "scopes") {
          scopeLib.assertCreateAuthor(this, record.collectionName, record, scopeId)
        }
        const name = record.collectionName
        if (!rows.has(name)) rows.set(name, [])
        rows.get(name).push(record)
      }
      saved.push(record)
    },
  }
}

function makeEvent(app, { auth, body } = {}) {
  const answered = []
  return {
    app,
    auth: auth === undefined ? null : auth,
    answered,
    requestInfo: () => ({ body: body || {} }),
    json(status, payload) {
      answered.push({ status, payload })
      return { status, payload }
    },
  }
}

function authUser(id) {
  const record = makeRecord("users", { id })
  record.id = id
  return record
}

const savedGlobals = {}
before(() => {
  for (const name of ["BadRequestError", "ForbiddenError", "UnauthorizedError", "NotFoundError", "Record"]) {
    savedGlobals[name] = globalThis[name]
  }
  globalThis.BadRequestError = class BadRequestError extends Error {}
  globalThis.ForbiddenError = class ForbiddenError extends Error {}
  globalThis.UnauthorizedError = class UnauthorizedError extends Error {}
  globalThis.NotFoundError = class NotFoundError extends Error {}
  globalThis.Record = function Record(collection) {
    return makeRecord(collection.name, {})
  }
})

after(() => {
  for (const name of Object.keys(savedGlobals)) {
    globalThis[name] = savedGlobals[name]
  }
})

function seedApp() {
  return makeApp({
    scopes: [
      {
        id: "trip1",
        owners: ["alice"],
        editors: ["bob"],
        members: ["alice", "bob", "charlie"],
      },
    ],
    intown_windows: [
      {
        id: "win_halifax",
        scope: "trip1",
        place_name: "Halifax",
        country: "Canada",
      },
    ],
    intown_options: [
      {
        id: "opt_citadel",
        scope: "trip1",
        window: "win_halifax",
        title: "Halifax Citadel",
      },
    ],
    intown_itineraries: [],
    occasions: [],
    activities: [],
  })
}

describe("POST /api/tp/intown/commit authorization and validation", () => {
  it("refuses anonymous callers with 401 Unauthorized", () => {
    const app = seedApp()
    const e = makeEvent(app, { auth: null, body: { window: "win_halifax", days: [] } })
    assert.throws(() => intownLib.postCommit(e), globalThis.UnauthorizedError)
  })

  it("refuses service accounts with 403 Forbidden", () => {
    const app = seedApp()
    const saAuth = makeRecord("_superusers", { id: "sa1" })
    const e = makeEvent(app, { auth: saAuth, body: { window: "win_halifax", days: [] } })
    assert.throws(() => intownLib.postCommit(e), globalThis.ForbiddenError)
  })

  it("refuses invalid proposal without window or days with 400 Bad Request", () => {
    const app = seedApp()
    const e = makeEvent(app, { auth: authUser("bob"), body: { split: false } })
    assert.throws(() => intownLib.postCommit(e), globalThis.BadRequestError)
  })

  it("refuses non-existent window with 404 Not Found", () => {
    const app = seedApp()
    const e = makeEvent(app, { auth: authUser("bob"), body: { window: "non_existent", days: [] } })
    assert.throws(() => intownLib.postCommit(e), globalThis.NotFoundError)
  })

  it("refuses contributor (Charlie) with 403 Forbidden (K10, K38)", () => {
    const app = seedApp()
    const e = makeEvent(app, {
      auth: authUser("charlie"),
      body: { window: "win_halifax", days: [] },
    })
    assert.throws(() => intownLib.postCommit(e), globalThis.ForbiddenError)
  })
})

describe("POST /api/tp/intown/commit execution", () => {
  it("trip editor (Bob) commits proposal, persisting receipt and diary entries", () => {
    const app = seedApp()
    const proposal = {
      window: "win_halifax",
      split: false,
      total_score: 15,
      days: [
        {
          date: "2026-08-11",
          stops: [
            {
              optionId: "opt_citadel",
              slot: "morning",
              startMin: 600,
              endMin: 690,
              party: ["alice", "bob"],
            },
          ],
        },
      ],
    }
    const e = makeEvent(app, { auth: authUser("bob"), body: proposal })
    const res = intownLib.postCommit(e)

    assert.equal(res.status, 200)
    assert.equal(res.payload.ok, true)
    assert.equal(res.payload.stops_committed, 1)

    // Check receipt in intown_itineraries
    const receipts = app.list("intown_itineraries")
    assert.equal(receipts.length, 1)
    assert.equal(receipts[0].get("scope"), "trip1")
    assert.equal(receipts[0].get("created_by"), "bob")
    assert.equal(receipts[0].get("committed_by"), "bob")
    assert.equal(receipts[0].get("is_split"), false)
    assert.equal(receipts[0].get("status"), "accepted")
    assert.equal(receipts[0].get("total_score"), 15)
    assert.deepEqual(receipts[0].get("proposal"), proposal)
    assert.equal(receipts[0].get("receipt")?.stops_committed, 1)
    assert.equal(receipts[0].get("receipt")?.itinerary_id, receipts[0].id)
    assert.ok(receipts[0].get("receipt")?.itinerary_id)

    // Check occasions and activities created
    const occasions = app.list("occasions")
    assert.equal(occasions.length, 1)
    assert.equal(occasions[0].get("created_by"), "bob")
    assert.equal(occasions[0].get("title"), "Halifax Citadel")
    assert.equal(occasions[0].get("status"), "planned")

    const activities = app.list("activities")
    assert.equal(activities.length, 1)
    assert.equal(activities[0].get("created_by"), "bob")
    assert.equal(activities[0].get("occasion"), occasions[0].id)
    assert.deepEqual(activities[0].get("party"), ["alice", "bob"])
    assert.equal(activities[0].get("status"), "planned")
  })

  it("trip owner (Alice) commits proposal successfully", () => {
    const app = seedApp()
    const proposal = {
      window: "win_halifax",
      split: true,
      total_score: 25,
      days: [],
    }
    const e = makeEvent(app, { auth: authUser("alice"), body: proposal })
    const res = intownLib.postCommit(e)

    assert.equal(res.status, 200)
    assert.equal(res.payload.ok, true)
    assert.equal(res.payload.stops_committed, 0)
    assert.equal(app.list("intown_itineraries")[0].get("created_by"), "alice")
  })
})

describe("Brief 20 / PR 8 migration schema conformance", () => {
  it("022_intown.js declares all schema fields that postCommit sets on intown_itineraries", () => {
    const fs = require("fs")
    const migrationText = fs.readFileSync(join(root, "host/pb_migrations/022_intown.js"), "utf8")
    const expectedFields = [
      "accepted_at",
      "committed_by",
      "is_split",
      "total_score",
      "proposal",
      "receipt",
      "status",
    ]
    for (const f of expectedFields) {
      assert.ok(
        migrationText.includes(`name: "${f}"`),
        `022_intown.js must declare field '${f}'`
      )
    }
  })

  it("022_intown.js declares activity_level on intown_options", () => {
    const fs = require("fs")
    const migrationText = fs.readFileSync(join(root, "host/pb_migrations/022_intown.js"), "utf8")
    assert.ok(
      migrationText.includes(`name: "activity_level"`),
      "022_intown.js must declare activity_level on intown_options"
    )
  })
})
