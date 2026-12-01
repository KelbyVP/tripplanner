/**
 * The caption pipeline is the SAME engine, driven by a second descriptor.
 *
 * days_caption_lib.js was the caption twin of the two artwork enqueue libraries:
 * its own asId, fieldValue, projection, key match, fail-closed list, thin create
 * body and stamp block, written a third time. The behaviours Brief 09 needs that
 * artwork does not - day keying (K6), a trip partition on the live key, a
 * pending-only live set with last-good beside it (K25), restamp-and-supersede,
 * a trip-wide context (K23), and an occasion write as a dirty signal for its day
 * (K27) - are descriptor and catalog DATA here, not a parallel implementation.
 *
 * Every assertion below is about the shared engine functions. If any of it
 * needed a `descriptor.name === "caption"` branch, that branch would be the
 * defect this file exists to prevent.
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

const engine = require(join(hooksDir, "pipeline/enqueue.js"))
const context = require(join(hooksDir, "pipeline/context.js"))
const descriptors = require(join(hooksDir, "pipeline/descriptors.js"))
const catalog = require(join(hooksDir, "catalog.js"))
const captionLib = require(join(hooksDir, "assets/caption_lib.js"))

const D = descriptors.CAPTION_DESCRIPTOR
const SPEC = catalog.CAPTION_OF.days
const DEPS = { promptLib: captionLib, catalog: catalog }

const TRIP = "trip1"
const KEY = "days:2026-09-28"

const HALIFAX = {
  id: "day3",
  date: "2026-09-28",
  kind: "port",
  place_name: "Halifax",
  country: "Canada",
  // WALK_DESCRIPTOR.requiredValues reads this: a day nobody goes ashore on
  // carries all_aboard "" and derives no walk. Neither the artwork nor the
  // caption descriptor projects it, so it moves no hash on either side.
  all_aboard: "16:30",
  trip: TRIP,
  scope: "scopeA",
  created_by: "user1",
}

const SIBLINGS = [
  HALIFAX,
  { ...HALIFAX, id: "day4", date: "2026-09-29", place_name: "Sydney" },
  {
    ...HALIFAX,
    id: "day5",
    date: "2026-09-30",
    kind: "sea",
    place_name: "Atlantic",
    all_aboard: "",
  },
]

function rec(fields, collectionName) {
  return {
    id: fields.id,
    get(name) {
      return name === "id" ? fields.id : fields[name]
    },
    collection() {
      return { name: collectionName }
    },
  }
}

function fakeApp(over) {
  const saved = []
  const app = {
    saved: saved,
    captions: [],
    occasions: [],
    findAllRecords(name) {
      if (name === "captions") return app.captions.map((r) => rec(r, "captions"))
      if (name === "days") return SIBLINGS.map((r) => rec(r, "days"))
      if (name === "occasions") return app.occasions.map((r) => rec(r, "occasions"))
      return []
    },
    findRecordById(collection, id) {
      if (collection === "trips") return rec({ id: id, start: "2026-09-26" }, "trips")
      if (collection === "days") {
        const hit = SIBLINGS.find((d) => d.id === id)
        if (!hit) throw new Error("no day " + id)
        return rec(hit, "days")
      }
      if (collection === "captions") {
        const hit = app.captions.find((c) => c.id === id)
        if (!hit) throw new Error("no caption " + id)
        const r = rec(hit, "captions")
        r.set = (k, v) => {
          hit[k] = v
        }
        return r
      }
      throw new Error("no " + collection)
    },
    findRecordsByFilter() {
      return []
    },
    findCollectionByNameOrId(name) {
      return { name: name || "captions" }
    },
    save(r) {
      saved.push(r)
    },
  }
  return Object.assign(app, over || {})
}

function withRecordType(fn) {
  const previous = globalThis.Record
  globalThis.Record = function Record() {
    this._f = {}
    this.set = (k, v) => {
      this._f[k] = v
    }
    this.get = (k) => this._f[k]
  }
  try {
    return fn()
  } finally {
    globalThis.Record = previous
  }
}

/** The facts_hash the engine will compute for Halifax with these occasions. */
function hashFor(app, occasions) {
  const use = fakeApp()
  use.occasions = occasions || []
  const built = context.build(use, D, SPEC, "days", rec(HALIFAX, "days"), captionLib)
  return built.facts_hash
}

function enqueue(app, record, previous) {
  return engine.enqueue(app, D, "days", record, previous || null, DEPS)
}

describe("the caption descriptor rides the shared engine", () => {
  it("creates a requested row when nothing is live (expected)", () => {
    const app = fakeApp()
    const out = withRecordType(() => enqueue(app, rec(HALIFAX, "days")))
    assert.equal(out.ok, true, out.error)
    assert.equal(out.action, "create")
    assert.equal(app.saved.length, 1)
    const written = app.saved[0]
    assert.equal(written.get("subject_collection"), "days")
    assert.equal(written.get("subject_id"), "day3")
    assert.equal(written.get("role"), "hero")
    assert.equal(written.get("scope"), "scopeA")
    assert.equal(written.get("created_by"), "user1")
    // trip is a caption identity field the artwork descriptor does not have.
    assert.equal(written.get("trip"), TRIP)
    assert.equal(written.get("status"), "requested")
    assert.equal(written.get("subject_key"), KEY)
  })

  it("keys the caption on the day date, not on country+place_name (expected)", () => {
    const app = fakeApp()
    const out = withRecordType(() => enqueue(app, rec(HALIFAX, "days")))
    assert.equal(out.ok, true, out.error)
    assert.equal(app.saved[0].get("subject_key"), "days:2026-09-28")
    // Brief 09 K6: four Atlantic days share the artwork key and must not share
    // a caption key. The difference lives in the catalog table, not in code.
    assert.deepEqual(catalog.CAPTION_OF.days.subjectKey, ["date"])
    assert.deepEqual(catalog.ARTWORK_OF.days.subjectKey, ["country", "place_name"])
  })

  it("stamps the context snapshot and its hash (expected)", () => {
    const app = fakeApp()
    withRecordType(() => enqueue(app, rec(HALIFAX, "days")))
    const written = app.saved[0]
    const snapshot = JSON.parse(written.get("facts_json"))
    assert.equal(snapshot.days_in_trip, 3)
    assert.equal(snapshot.slot, "port")
    assert.equal(written.get("facts_hash"), snapshot.facts_hash)
    assert.equal(written.get("facts_hash"), hashFor(app, []))
  })

  it("no-ops when a pending row already carries the hash (expected)", () => {
    const app = fakeApp()
    app.captions = [
      {
        id: "cap1",
        trip: TRIP,
        subject_key: KEY,
        role: "hero",
        status: "requested",
        facts_hash: hashFor(app, []),
      },
    ]
    const out = withRecordType(() => enqueue(app, rec(HALIFAX, "days")))
    assert.equal(out.action, "noop")
    assert.equal(out.skipped, true)
    assert.equal(app.saved.length, 0)
  })

  it("restamps the one pending row when the hash moved (edge, K25)", () => {
    const app = fakeApp()
    app.captions = [
      {
        id: "gen1",
        trip: TRIP,
        subject_key: KEY,
        role: "hero",
        status: "generating",
        facts_hash: "stale",
      },
    ]
    const out = withRecordType(() => enqueue(app, rec(HALIFAX, "days")))
    assert.equal(out.ok, true, out.error)
    assert.equal(out.action, "restamp")
    assert.equal(out.id, "gen1")
    // Restamped in place: no second pending row.
    assert.equal(app.saved.length, 1)
    assert.equal(app.captions.length, 1)
    assert.equal(app.captions[0].facts_hash, hashFor(app, []))
    assert.equal(app.captions[0].trip, TRIP)
    // A restamp re-stamps provenance, never identity, and never supersedes.
    assert.equal(app.captions[0].subject_collection, undefined)
    assert.equal(app.captions[0].supersedes, undefined)
  })

  it("supersedes last-good rather than skipping it (expected, K25)", () => {
    const app = fakeApp()
    app.captions = [
      {
        id: "good",
        trip: TRIP,
        subject_key: KEY,
        role: "hero",
        status: "approved",
        facts_hash: "stale",
        text: "We sat on the rail.",
      },
    ]
    const out = withRecordType(() => enqueue(app, rec(HALIFAX, "days")))
    assert.equal(out.ok, true, out.error)
    assert.equal(out.action, "create")
    assert.equal(app.saved[0].get("supersedes"), "good")
    // Artwork treats approved as a cache hit. Captions cannot; the difference
    // is the descriptor's policy and live-status list, not a branch.
    assert.equal(descriptors.ARTWORK_DESCRIPTOR.coalescePolicy, "skip-if-live")
    assert.equal(D.coalescePolicy, "restamp-and-supersede")
    assert.equal(D.liveStatuses.indexOf("approved"), -1)
    assert.ok(descriptors.ARTWORK_DESCRIPTOR.liveStatuses.indexOf("approved") >= 0)
  })

  it("no-ops when last-good already carries the hash (expected)", () => {
    const app = fakeApp()
    app.captions = [
      {
        id: "good",
        trip: TRIP,
        subject_key: KEY,
        role: "hero",
        status: "published",
        facts_hash: hashFor(app, []),
        text: "We sat on the rail.",
      },
    ]
    const out = withRecordType(() => enqueue(app, rec(HALIFAX, "days")))
    assert.equal(out.action, "noop")
    assert.equal(out.id, "good")
  })

  it("a row on another trip does not hold the key (boundary, K6)", () => {
    const app = fakeApp()
    app.captions = [
      {
        id: "other",
        trip: "trip2",
        subject_key: KEY,
        role: "hero",
        status: "requested",
        facts_hash: hashFor(app, []),
      },
    ]
    const out = withRecordType(() => enqueue(app, rec(HALIFAX, "days")))
    assert.equal(out.action, "create")
    assert.equal(D.partitionField, "trip")
    assert.equal(descriptors.ARTWORK_DESCRIPTOR.partitionField, null)
  })

  it("skips a day that carries no trip (edge)", () => {
    const app = fakeApp()
    const out = withRecordType(() =>
      enqueue(app, rec({ ...HALIFAX, trip: "" }, "days"))
    )
    assert.equal(out.skipped, true)
    assert.equal(app.saved.length, 0)
    assert.deepEqual(D.requiredValues, ["trip"])
  })

  it("re-derives on every write; the hash is the dirty test (expected, K24)", () => {
    const app = fakeApp()
    // Same row twice. Artwork would skip on an unchanged dirtyOn field; the
    // caption spec declares no dirtyOn, so coalescing decides.
    assert.deepEqual(catalog.CAPTION_OF.days.dirtyOn, [])
    const out = withRecordType(() =>
      enqueue(app, rec(HALIFAX, "days"), rec(HALIFAX, "days"))
    )
    assert.equal(out.action, "create")
  })
})

describe("the trip-wide caption context is catalog data", () => {
  it("names the trip start, the sibling days, and this day's occasions (expected)", () => {
    const app = fakeApp()
    app.occasions = [
      { id: "o1", day: "day3", label: "Old Town walk", kind: "excursion", start: "10:00" },
      { id: "o2", day: "day4", label: "Elsewhere", kind: "excursion", start: "10:00" },
    ]
    const built = context.build(app, D, SPEC, "days", rec(HALIFAX, "days"), captionLib)
    assert.equal(built.days_in_trip, 3)
    assert.equal(built.day_index, 3)
    assert.equal(built.slot, "port")
    assert.equal(built.occasions.length, 1)
    assert.equal(built.occasions[0].title, "Old Town walk")
  })

  it("a failed sibling list raises; a failed occasion list does not (error, C4)", () => {
    const noDays = fakeApp({
      findAllRecords(name) {
        if (name === "days") throw new Error("database unavailable")
        return []
      },
    })
    assert.throws(
      () => context.build(noDays, D, SPEC, "days", rec(HALIFAX, "days"), captionLib),
      /database unavailable/
    )
    const noOcc = fakeApp({
      findAllRecords(name) {
        if (name === "occasions") throw new Error("occasions down")
        if (name === "days") return SIBLINGS.map((r) => rec(r, "days"))
        return []
      },
    })
    const built = context.build(noOcc, D, SPEC, "days", rec(HALIFAX, "days"), captionLib)
    assert.equal(built.days_in_trip, 3)
    assert.deepEqual(built.occasions, [])
  })

  it("a missing trip row still builds a context (edge)", () => {
    const app = fakeApp({
      findRecordById(collection) {
        if (collection === "trips") throw new Error("no trip row")
        throw new Error("no " + collection)
      },
    })
    const built = context.build(app, D, SPEC, "days", rec(HALIFAX, "days"), captionLib)
    assert.equal(built.day_index, 0)
    assert.equal(built.days_in_trip, 3)
  })

  it("the sibling list is not silently replaced by the one day (error)", () => {
    const app = fakeApp()
    const built = context.build(app, D, SPEC, "days", rec(HALIFAX, "days"), captionLib)
    const lone = captionLib.deriveContext({
      row: { id: "day3", date: "2026-09-28", kind: "port", place_name: "Halifax" },
      tripStart: "2026-09-26",
      siblingDays: [{ date: "2026-09-28" }],
      occasions: [],
    })
    assert.notEqual(lone.days_in_trip, built.days_in_trip)
  })
})

describe("an occasion write is a dirty signal for its day (K27)", () => {
  function runAll(app, record, event) {
    const lines = []
    const results = engine.runAll(app, record, null, (l) => lines.push(l), event)
    return { lines, results }
  }

  it("create, update, and delete all dirty the parent day (expected)", () => {
    for (const event of ["create", "update", "delete"]) {
      const app = fakeApp()
      const occ = rec({ id: "occ1", day: "day3", label: "walk", start: "10:00" }, "occasions")
      const out = withRecordType(() => runAll(app, occ, event))
      const captions = app.saved.filter((r) => r.get("role") === "hero")
      assert.equal(captions.length, 1, event + " should dirty one caption")
      assert.equal(captions[0].get("subject_id"), "day3", event)
      assert.equal(captions[0].get("subject_collection"), "days", event)
      assert.deepEqual(out.lines, [], event)
    }
  })

  it("a day write itself is not re-dirtied on delete (boundary)", () => {
    const app = fakeApp()
    const out = withRecordType(() => runAll(app, rec(HALIFAX, "days"), "delete"))
    assert.equal(app.saved.length, 0)
    assert.deepEqual(out.lines, [])
  })

  it("an occasion with no reachable day writes nothing and logs nothing (boundary)", () => {
    const app = fakeApp()
    const orphan = rec({ id: "occ9", day: "gone" }, "occasions")
    const out = withRecordType(() => runAll(app, orphan, "delete"))
    assert.equal(app.saved.length, 0)
    assert.deepEqual(out.lines, [])
  })

  it("the failure line still names the written subject and the asset (error, C5)", () => {
    const app = fakeApp({
      findAllRecords(name) {
        if (name === "days") throw new Error("database unavailable")
        return []
      },
    })
    const occ = rec({ id: "occ1", day: "day3" }, "occasions")
    const out = withRecordType(() => runAll(app, occ, "update"))
    assert.ok(
      out.lines.some((l) => /occasions caption: enqueue failed/.test(l) && /database unavailable/.test(l)),
      JSON.stringify(out.lines)
    )
    const dayApp = fakeApp({
      findAllRecords(name) {
        if (name === "days") throw new Error("database unavailable")
        return []
      },
    })
    const dayOut = withRecordType(() => runAll(dayApp, rec(HALIFAX, "days"), "create"))
    assert.ok(
      dayOut.lines.some((l) => /days caption: enqueue failed/.test(l)),
      JSON.stringify(dayOut.lines)
    )
  })

  it("the signal is a catalog row, not a hook file (expected, I3)", () => {
    assert.deepEqual(catalog.CAPTION_OF.days.dirtySignals, [
      { collection: "occasions", field: "day" },
    ])
    assert.equal(Object.keys(catalog.CAPTION_OF).length, 1)
  })
})

describe("every descriptor is driven by one enqueue function", () => {
  it("the caption descriptor is wired, not merely authored (expected)", () => {
    const names = descriptors.ENQUEUE.map((d) => d.name).sort()
    assert.deepEqual(names, ["artwork", "caption", "walk"])
  })

  it("a days write derives an artwork, a caption and a walk (expected)", () => {
    const app = fakeApp({
      findRecordsByFilter() {
        return []
      },
      findCollectionByNameOrId(name) {
        return { name: name }
      },
    })
    const lines = []
    withRecordType(() => engine.runAll(app, rec(HALIFAX, "days"), null, (l) => lines.push(l)))
    const roles = app.saved.map((r) => r.get("role")).sort()
    assert.deepEqual(roles, ["ashore", "hero", "postcard"])
    assert.deepEqual(lines, [])
  })
})
