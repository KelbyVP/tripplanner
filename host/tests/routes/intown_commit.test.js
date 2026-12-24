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
const intownLib = require(join(root, "host/pb_hooks/intown/intown_lib.js"))
const intownPack = require(join(root, "host/pb_hooks/intown_pack.js"))
const scopeLib = require(join(root, "host/pb_hooks/shared/scope_lib.js"))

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
    findRecordsByFilter(collection, _filter, _sort, _limit, _offset, params) {
      return this.list(collection).filter((r) => !params || r.get("scope") === params.scope)
    },
    findFirstRecordByFilter(collection, _filter, params) {
      if (collection === "invites") {
        const inv = this.list("invites").find(
          (r) => String(r.get("user")) === String(params && params.u) && r.get("redeemed") === true
        )
        if (!inv) throw new Error("sql: no rows in result set")
        return inv
      }
      const found = this.list(collection).find(
        (r) =>
          r.get("scope") === params.scope &&
          r.get("place_name") === params.place &&
          r.get("country") === params.country &&
          r.get("first_date") === params.first &&
          r.get("last_date") === params.last
      )
      if (!found) throw new Error("sql: no rows in result set")
      return found
    },
      deleted: [],
      delete(record) {
        this.deleted.push(record)
        const list = rows.get(record.collectionName) || []
        const at = list.indexOf(record)
        if (at >= 0) list.splice(at, 1)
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
    days: [
      { id: "day_2026_08_11", scope: "trip1", date: "2026-08-11", kind: "port" },
      { id: "day_2026_09_28", scope: "trip1", date: "2026-09-28", kind: "port" },
    ],
    intown_windows: [
      {
        id: "win_halifax",
        scope: "trip1",
        place_name: "Halifax",
        country: "Canada",
        day_ids: ["day_2026_08_11", "day_2026_09_28"],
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

    // Check occasions and activities created against real 002/008 schema
    const occasions = app.list("occasions")
    assert.equal(occasions.length, 1)
    assert.equal(occasions[0].get("created_by"), "bob")
    assert.equal(occasions[0].get("day"), "day_2026_08_11")
    assert.equal(occasions[0].get("kind"), "excursion")
    assert.equal(occasions[0].get("label"), "Halifax Citadel")
    assert.equal(occasions[0].get("start"), "10:00")
    assert.equal(occasions[0].get("end"), "11:30")

    const activities = app.list("activities")
    assert.equal(activities.length, 1)
    assert.equal(activities[0].get("created_by"), "bob")
    assert.equal(activities[0].get("occasion"), occasions[0].id)
    assert.equal(activities[0].get("name"), "Halifax Citadel")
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

describe("groupWindows, the option pack, and a days rebuild", () => {
  it("folds consecutive days and skips a day that cannot be ashore", () => {
    assert.deepEqual(intownLib.groupWindows(null), [])
    assert.deepEqual(intownLib.groupWindows([]), [])
    const windows = intownLib.groupWindows([
      {
        id: "b",
        date: "2026-09-28T12:00:00Z",
        place_name: "Halifax",
        country: "Canada",
        is_moving: false,
        spends_local_cash: true,
      },
      {
        id: "a",
        date: "2026-09-28",
        place_name: "Halifax",
        country: "Canada",
        is_moving: false,
      },
      {
        id: "sea",
        date: "2026-09-29",
        place_name: "  ",
        country: "Canada",
        is_moving: true,
        spends_local_cash: false,
      },
      {
        id: "mot",
        date: "",
        place_name: "Motril",
        country: "Spain",
        is_moving: false,
        spends_local_cash: true,
      },
      {
        id: "bcn",
        date: "2026-10-02",
        place_name: "Barcelona",
        country: "Spain",
        is_moving: false,
        spends_local_cash: true,
      },
      { id: "z", date: "2026-10-03", place_name: "Barcelona", country: "Spain" },
      { date: "2026-10-03", place_name: "Barcelona", country: "Spain" },
      { id: "same", date: "2026-10-04" },
      { id: "same", place_name: "Lisbon" },
      { id: "eq", date: "2026-11-01", place_name: "A", country: "C" },
      { id: "eq", date: "2026-11-01", place_name: "A", country: "C" },
    ])
    assert.ok(windows.length >= 3)
    const halifax = windows.find((w) => w.place_name === "Halifax")
    assert.deepEqual(halifax.day_ids, ["a", "b"])
    assert.equal(windows.some((w) => w.place_name === "Motril"), true)
    assert.equal(windows.some((w) => w.place_name === "Barcelona"), true)
  })

  it("resolves a town both ways and filters options by place", () => {
    assert.equal(intownPack.getTownCoords("Canada", "Halifax").lat, 44.643)
    assert.equal(intownPack.getTownCoords("Nowhere", "Gone"), null)
    const halifax = intownPack.getOptionsForPlace("Canada", "Halifax")
    assert.ok(halifax.length > 0)
    assert.ok(halifax.every((opt) => opt.place_name === "Halifax"))
    assert.deepEqual(intownPack.getOptionsForPlace("Nowhere", "Gone"), [])
  })

  it("mayCommit accepts an editor or an owner and refuses the rest", () => {
    const scope = {
      get(key) {
        if (key === "editors") return ["bob"]
        if (key === "owners") return ["alice"]
        return []
      },
    }
    assert.equal(intownLib.mayCommit(null, scope), false)
    assert.equal(intownLib.mayCommit({ id: "" }, scope), false)
    assert.equal(intownLib.mayCommit({ id: "bob" }, scope), true)
    assert.equal(intownLib.mayCommit({ id: "alice" }, scope), true)
    assert.equal(intownLib.mayCommit({ id: "charlie" }, scope), false)
    // Goja string slice / non-Array iterable normalization via scopeLib.asIdList
    assert.equal(
      intownLib.mayCommit({ id: "bob" }, { get: (k) => (k === "editors" ? "bob" : []) }),
      true
    )
    assert.equal(
      intownLib.mayCommit({ id: "bob" }, { get: () => "not-a-list" }),
      false
    )
    assert.equal(intownLib.mayCommit({ id: "bob" }, { get: () => undefined }), false)
  })

  it("rebuilds a new window from the day, then leaves an existing one alone", () => {
    const app = makeApp({
      scopes: [{ id: "trip1", owners: ["alice"], editors: ["bob"], members: ["alice", "bob"] }],
      days: [
        {
          id: "day1",
          scope: "trip1",
          trip: "t_escape",
          date: "2026-09-28",
          place_name: "Halifax",
          country: "Canada",
          kind: "port",
        },
        {
          id: "day2_sea",
          scope: "trip1",
          trip: "t_escape",
          date: "2026-09-29",
          place_name: "Atlantic",
          country: "",
          kind: "sea",
        },
        {
          id: "day_other_trip",
          scope: "trip1",
          trip: "t_other",
          date: "2026-11-01",
          place_name: "Barcelona",
          country: "Spain",
          kind: "port",
        },
      ],
      intown_windows: [
        {
          id: "win_stale",
          scope: "trip1",
          trip: "t_escape",
          place_name: "OldPort",
          country: "Canada",
          first_date: "2026-09-27",
          last_date: "2026-09-27",
        },
        {
          id: "win_committed",
          scope: "trip1",
          trip: "t_escape",
          place_name: "CommittedPort",
          country: "Canada",
          first_date: "2026-09-26",
          last_date: "2026-09-26",
        },
      ],
      intown_votes: [
        {
          id: "vote_stale",
          scope: "trip1",
          window: "win_stale",
          marks: {},
        },
      ],
      intown_itineraries: [
        {
          id: "itin_committed",
          scope: "trip1",
          window: "win_committed",
          status: "accepted",
        },
      ],
      intown_options: [
        {
          id: "opt_stale",
          scope: "trip1",
          window: "win_stale",
          option_id: "old",
          title: "Old",
          kind: "activity",
        },
      ],
    })
    const day = makeRecord("days", {
      id: "day1",
      scope: "trip1",
      trip: "t_escape",
      created_by: "alice",
    })
    intownLib.rebuildInTownWindows(app, null)
    intownLib.rebuildInTownWindows(app, makeRecord("days", { id: "day1" }))
    intownLib.rebuildInTownWindows(app, day)
    assert.equal(
      app.list("intown_windows").length,
      2,
      "stale unvoted window removed, committed window preserved, other trip ignored"
    )
    const winNames = app.list("intown_windows").map((w) => w.get("place_name")).sort()
    assert.deepEqual(winNames, ["CommittedPort", "Halifax"])
    const halifaxWin = app.list("intown_windows").find((w) => w.get("place_name") === "Halifax")
    assert.equal(halifaxWin.get("trip"), "t_escape")
    assert.ok(app.list("intown_options").every((o) => o.get("window") !== "win_stale"))
    assert.equal(app.list("intown_votes").length, 0)
    assert.ok(app.list("intown_options").length > 0)
    const optionsAfter = app.list("intown_options").length
    intownLib.rebuildInTownWindows(app, day)
    assert.equal(app.list("intown_options").length, optionsAfter)
  })

  it("rebuild swallows a lookup failure and a day with no author", () => {
    const app = makeApp({
      scopes: [{ id: "trip1", owners: [], editors: [], members: ["alice"] }],
      days: [],
      intown_windows: [],
      intown_options: [],
    })
    const throwing = {
      get(key) {
        if (key === "scope") return "trip1"
        throw new Error("created_by unreadable")
      },
    }
    assert.doesNotThrow(() => intownLib.rebuildInTownWindows(app, throwing))
    const owned = makeApp({
      scopes: [{ id: "trip1", owners: ["alice"], editors: [], members: ["alice"] }],
      days: [
        {
          id: "day1",
          scope: "trip1",
          date: "2026-09-28",
          place_name: "Sydney NS",
          country: "Canada",
          kind: "port",
        },
      ],
      intown_windows: [],
      intown_options: [],
    })
    assert.doesNotThrow(() => intownLib.rebuildInTownWindows(owned, throwing))
    assert.equal(owned.list("intown_windows")[0].get("created_by"), "alice")
    const broken = {
      findCollectionByNameOrId() {
        throw new Error("days missing")
      },
    }
    assert.doesNotThrow(() =>
      intownLib.rebuildInTownWindows(broken, makeRecord("days", { scope: "trip1", created_by: "alice" }))
    )
    const noScope = makeApp({ scopes: [], days: [], intown_windows: [], intown_options: [] })
    assert.doesNotThrow(() =>
      intownLib.rebuildInTownWindows(
        noScope,
        makeRecord("days", { scope: "missing", created_by: "" })
      )
    )
  })
})

describe("commit edges the happy path does not touch", () => {
  it("refuses a caller with no id and a proposal whose days are not a list", () => {
    const app = seedApp()
    assert.throws(() => intownLib.postCommit(null), globalThis.UnauthorizedError)
    assert.throws(
      () => intownLib.postCommit(makeEvent(app, { auth: { id: "" }, body: { window: "win_halifax", days: [] } })),
      globalThis.UnauthorizedError
    )
    assert.throws(
      () =>
        intownLib.postCommit(
          makeEvent(app, { auth: authUser("bob"), body: { window: "win_halifax", days: "monday" } })
        ),
      globalThis.BadRequestError
    )
  })

  it("reads a body when requestInfo is absent and refuses a missing scope", () => {
    const app = seedApp()
    const bare = {
      app,
      auth: { id: "bob" },
      body: { window: "win_halifax", days: [] },
      json(status, payload) {
        return { status, payload }
      },
    }
    const res = intownLib.postCommit(bare)
    assert.equal(res.status, 200)

    const orphan = makeApp({
      scopes: [],
      intown_windows: [{ id: "win_orphan", scope: "missing", place_name: "Halifax", country: "Canada" }],
      intown_itineraries: [],
      occasions: [],
      activities: [],
      intown_options: [],
    })
    assert.throws(
      () =>
        intownLib.postCommit(
          makeEvent(orphan, {
            auth: authUser("bob"),
            body: { window: "win_orphan", days: [{ date: "", stops: [{ optionId: "missing-opt" }] }] },
          })
        ),
      globalThis.NotFoundError
    )
  })

  it("keeps a stop whose option row is gone and rejects missing or unseeded day dates atomically", () => {
    const app = seedApp()
    app.list("intown_options").push(
      makeRecord("intown_options", { id: "blank-title", scope: "trip1", title: "", kind: "dining", tags: ["dinner"] })
    )
    assert.throws(
      () =>
        intownLib.postCommit(
          makeEvent(app, {
            auth: authUser("alice"),
            body: {
              window: "win_halifax",
              days: [{ stops: [{ optionId: "not-a-row" }] }],
            },
          })
        ),
      globalThis.BadRequestError
    )
    assert.equal(app.list("intown_itineraries").length, 0)
    assert.throws(
      () =>
        intownLib.postCommit(
          makeEvent(app, {
            auth: authUser("alice"),
            body: {
              window: "win_halifax",
              days: [{ date: "2026-12-31", stops: [{ optionId: "not-a-row" }] }],
            },
          })
        ),
      globalThis.NotFoundError
    )
    assert.equal(app.list("intown_itineraries").length, 0)

    const res = intownLib.postCommit(
      makeEvent(app, {
        auth: { id: "alice", collection: () => null },
        body: {
          window: "win_halifax",
          days: [
            { date: "2026-09-28" },
            { date: "2026-09-28", stops: [{ optionId: "not-a-row" }, { optionId: "blank-title" }] },
          ],
        },
      })
    )
    assert.equal(res.payload.stops_committed, 2)
    assert.equal(app.list("occasions")[0].get("day"), "day_2026_09_28")
    assert.equal(app.list("occasions")[0].get("label"), "In Town Activity")
    assert.equal(app.list("occasions")[1].get("kind"), "dinner")
    assert.equal(app.list("activities")[0].get("name"), "In Town Activity")
    assert.equal(app.list("intown_itineraries")[0].get("total_score"), 0)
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
