/**
 * The only database reader in the pipeline, and its two opposite failure
 * policies: the parent lookup fails OPEN when the catalog says so, the live
 * lookup always fails CLOSED (gap C4).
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

const load = require(join(hooksDir, "pipeline/load.js"))
const catalog = require(join(hooksDir, "catalog.js"))
const { ARTWORK_DESCRIPTOR } = require(join(hooksDir, "pipeline/descriptors.js"))

const PARENT = catalog.ARTWORK_OF.occasions.parent
const LIVE = ARTWORK_DESCRIPTOR.liveStatuses

function artworkRow(over) {
  const fields = {
    subject_key: "days:canada/halifax",
    role: "postcard",
    status: "published",
    ...(over || {}),
  }
  return {
    id: fields.id || "art1",
    get(name) {
      return fields[name]
    },
  }
}

describe("loadParent honours the per-step failure policy", () => {
  it("returns the parent row for a relation id or a string id (expected)", () => {
    const day = { id: "day4" }
    const app = {
      findRecordById(collection, id) {
        assert.equal(collection, "days")
        assert.equal(id, "day4")
        return day
      },
    }
    assert.equal(load.loadParent(app, { day: "day4" }, PARENT), day)
    assert.equal(load.loadParent(app, { day: { id: "day4" } }, PARENT), day)
    assert.equal(
      load.loadParent(app, { get: (n) => (n === "day" ? "day4" : undefined) }, PARENT),
      day
    )
  })

  it("onMissing open returns null for a gone parent, a gone app, and no rel (error)", () => {
    const broken = {
      findRecordById() {
        throw new Error("no day")
      },
    }
    assert.equal(load.loadParent(broken, { day: "day4" }, PARENT), null)
    assert.equal(load.loadParent(null, { day: "day4" }, PARENT), null)
    assert.equal(load.loadParent({}, { day: "day4" }, PARENT), null)
    assert.equal(load.loadParent({ findRecordById: () => ({}) }, { day: "" }, PARENT), null)
    assert.equal(load.loadParent({}, {}, null), null)
  })

  it("onMissing closed rethrows instead (error)", () => {
    const closed = { ...PARENT, onMissing: "closed" }
    assert.throws(
      () =>
        load.loadParent(
          {
            findRecordById() {
              throw new Error("no day")
            },
          },
          { day: "day4" },
          closed
        ),
      /no day/
    )
    assert.throws(() => load.loadParent(null, { day: "day4" }, closed), /unreachable/)
  })
})

describe("mergeParent folds the named fields only", () => {
  it("copies non-empty values and coerces a Date and a relation (expected)", () => {
    const merged = load.mergeParent(
      { label: "Breakfast" },
      {
        place_name: "Halifax",
        country: "",
        date: new Date(Date.UTC(2026, 8, 29)),
        trip: { id: "trip9" },
      },
      PARENT.merge
    )
    assert.deepEqual(merged, {
      label: "Breakfast",
      place_name: "Halifax",
      date: "2026-09-29",
      trip: "trip9",
    })
  })

  it("narrows a JSVM DateTime parent date to yyyy-mm-dd, not the clock (error)", () => {
    const dateTime = {
      toString() {
        return "2026-09-28 00:00:00.000Z"
      },
    }
    const merged = load.mergeParent(
      { label: "Old Town walk" },
      { date: dateTime, place_name: "Halifax" },
      PARENT.merge
    )
    assert.equal(merged.date, "2026-09-28")
    assert.equal(merged.place_name, "Halifax")
  })

  it("a null parent, a null target, and a non-list leave the facts alone (boundary)", () => {
    assert.deepEqual(load.mergeParent({ a: 1 }, null, PARENT.merge), { a: 1 })
    assert.deepEqual(load.mergeParent(null, { place_name: "X" }, PARENT.merge), { place_name: "X" })
    assert.deepEqual(load.mergeParent({ a: 1 }, { place_name: "X" }, "place_name"), { a: 1 })
  })
})

describe("loadLiveRows fails closed (gap C4)", () => {
  it("filter mode builds the status filter and thins the rows (expected)", () => {
    let seen = null
    const app = {
      findRecordsByFilter(collection, filter, sort, page, perPage, params) {
        seen = { collection, filter, sort, page, perPage, params }
        return [artworkRow()]
      },
    }
    const rows = load.loadLiveRows(
      app,
      "artworks",
      "days:canada/halifax",
      "postcard",
      LIVE,
      "filter"
    )
    assert.deepEqual(rows, [
      {
        id: "art1",
        subject_key: "days:canada/halifax",
        role: "postcard",
        status: "published",
        // artworks has no facts_hash column; thinRow answers "" rather than
        // raising, so one comparable row shape serves both asset types.
        facts_hash: "",
      },
    ])
    assert.equal(seen.collection, "artworks")
    assert.deepEqual(seen.params, { k: "days:canada/halifax", r: "postcard" })
    assert.equal(
      seen.filter,
      "subject_key = {:k} && role = {:r} && (status = 'requested' || " +
        "status = 'generating' || status = 'review' || status = 'approved' || " +
        "status = 'published')"
    )
  })

  it("an empty answer and a null answer are both no live row (boundary)", () => {
    for (const answer of [[], null]) {
      const rows = load.loadLiveRows(
        { findRecordsByFilter: () => answer },
        "artworks",
        "k",
        "postcard",
        LIVE,
        "filter"
      )
      assert.deepEqual(rows, [])
    }
    assert.deepEqual(
      load.loadLiveRows(
        { findRecordsByFilter: () => [] },
        "artworks",
        "k",
        "postcard",
        undefined,
        "filter"
      ),
      []
    )
  })

  it("a lookup failure raises instead of reading as no duplicate (error)", () => {
    assert.throws(
      () =>
        load.loadLiveRows(
          {
            findRecordsByFilter() {
              throw new Error("database unavailable")
            },
          },
          "artworks",
          "k",
          "postcard",
          LIVE,
          "filter"
        ),
      /database unavailable/
    )
    assert.throws(
      () => load.loadLiveRows({}, "artworks", "k", "postcard", LIVE, "filter"),
      /findRecordsByFilter unavailable for artworks/
    )
    assert.throws(
      () => load.loadLiveRows(null, "artworks", "k", "postcard", LIVE, "filter"),
      /findRecordsByFilter unavailable/
    )
  })

  it("all mode filters in JS, on key, role, and status (expected)", () => {
    const app = {
      findAllRecords(collection) {
        assert.equal(collection, "captions")
        return [
          artworkRow({ id: "a1", subject_key: "other", status: "requested" }),
          artworkRow({ id: "a2", role: "hero", status: "approved" }),
          artworkRow({ id: "a3", role: "hero", status: "requested" }),
          artworkRow({ id: "a4", role: "postcard", status: "requested" }),
        ]
      },
    }
    const rows = load.loadLiveRows(
      app,
      "captions",
      "days:canada/halifax",
      "hero",
      ["requested", "generating", "review"],
      "all"
    )
    assert.deepEqual(rows.map((r) => r.id), ["a3"])
  })

  it("all mode fails closed too (error)", () => {
    assert.throws(
      () => load.loadLiveRows({}, "captions", "k", "hero", ["requested"], "all"),
      /findAllRecords unavailable for captions/
    )
    assert.throws(
      () =>
        load.loadLiveRows(
          {
            findAllRecords() {
              throw new Error("database unavailable")
            },
          },
          "captions",
          "k",
          "hero",
          ["requested"],
          "all"
        ),
      /database unavailable/
    )
    assert.deepEqual(
      load.loadLiveRows({ findAllRecords: () => null }, "captions", "k", "hero", ["requested"], "all"),
      []
    )
  })
})
