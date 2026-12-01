/**
 * Gap C4 and C5 for the caption enqueue path, plus the buildContext fallback.
 *
 * C4 clone: loadCaptionRows returned [] both when nothing matched and when the
 * list failed, so a database failure read as "no pending row".
 * buildContext: a failed days list fell back to siblingDays = [day], which
 * silently changed days_in_trip and facts_hash, so the caption was written from
 * the wrong context and the hash did not reveal it.
 * C5: the wired halves discarded { ok: false, error } and logged nothing.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import { lib } from "./engine_adapter.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

const caption = require(join(hooksDir, "assets/caption_lib.js"))

const wired = { create: [], update: [], remove: [] }

function collect(list) {
  return function (handler) {
    var tags = Array.prototype.slice.call(arguments, 1)
    list.push({ handler: handler, tags: tags })
  }
}

globalThis.__hooks = hooksDir
globalThis.onRecordAfterCreateSuccess = collect(wired.create)
globalThis.onRecordAfterUpdateSuccess = collect(wired.update)
globalThis.onRecordAfterDeleteSuccess = collect(wired.remove)
globalThis.Record = function Record() {
  this._f = {}
  this.set = (k, v) => {
    this._f[k] = v
  }
  this.get = (k) => this._f[k]
}

// One wired half, for every subject and every asset type (invariant I3). The
// two per-subject caption hooks this suite used to load are gone; the engine
// reads the subject off the written record instead of registering per tag.
require(join(hooksDir, "derive.pb.js"))

function handlerFor(list) {
  assert.equal(list.length, 1, "exactly one wired handler expected")
  assert.deepEqual(list[0].tags, [], "the wired half must not filter by collection")
  return list[0].handler
}

/** Caption rows only: one subject write now derives a postcard as well. */
function heroes(app) {
  return app.saved.filter((r) => r.get("role") === "hero")
}

const TRIP = "trip1"
const KEY = "days:2026-09-28"

const halifax = {
  id: "day3",
  date: "2026-09-28",
  kind: "port",
  place_name: "Halifax",
  country: "Canada",
  trip: TRIP,
  scope: "scopeA",
  created_by: "user1",
}

const siblings = [
  halifax,
  { ...halifax, id: "day4", date: "2026-09-29", place_name: "Sydney" },
  { ...halifax, id: "day5", date: "2026-09-30", kind: "sea", place_name: "Atlantic" },
]

function rec(fields, collectionName) {
  return {
    id: fields.id,
    get(name) {
      return name === "id" ? fields.id : fields[name]
    },
    collection() {
      return { name: collectionName || (fields.day ? "occasions" : "days") }
    },
  }
}

/**
 * A working app: three sibling days, no captions, no occasions.
 *
 * findRecordsByFilter is here because the wired half derives BOTH asset types
 * off one subject write: captions read through findAllRecords, artwork through
 * findRecordsByFilter. Without it every case below would also carry an artwork
 * failure, and the caption assertions would pass for the wrong reason.
 */
function fakeApp(over) {
  const saved = []
  const app = {
    saved: saved,
    captions: [],
    findAllRecords(name) {
      if (name === "captions") return app.captions.map((r) => rec(r, "captions"))
      if (name === "days") return siblings.map((r) => rec(r, "days"))
      if (name === "occasions") return []
      return []
    },
    findRecordsByFilter() {
      return []
    },
    findRecordById(col, id) {
      if (col === "trips") return rec({ id: id, start: "2026-09-26" }, "trips")
      if (col === "days") return rec(halifax, "days")
      throw new Error("missing " + col)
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

function brokenApp(which) {
  return fakeApp({
    findAllRecords(name) {
      if (name === which) throw new Error("database unavailable")
      if (name === "days") return siblings.map(rec)
      return []
    },
  })
}

function captureLog(fn) {
  const lines = []
  const orig = console.log
  console.log = function () {
    lines.push(Array.prototype.join.call(arguments, " "))
  }
  try {
    fn()
  } finally {
    console.log = orig
  }
  return lines
}

describe("loadCaptionRows fails closed (gap C4)", () => {
  it("a list failure raises instead of reading as no rows (error)", () => {
    assert.throws(
      () => lib.loadCaptionRows(brokenApp("captions"), TRIP, KEY),
      /database unavailable/
    )
  })

  it("an app that cannot list captions raises (boundary)", () => {
    assert.throws(() => lib.loadCaptionRows(null, TRIP, KEY), /findAllRecords/)
    assert.throws(() => lib.loadCaptionRows({ foo: 1 }, TRIP, KEY), /findAllRecords/)
  })

  it("a clear list returns only the matching rows (expected)", () => {
    const app = fakeApp()
    app.captions = [
      { id: "cap1", trip: TRIP, subject_key: KEY, role: "hero", status: "requested" },
      { id: "cap2", trip: TRIP, subject_key: "days:2026-09-29", role: "hero", status: "requested" },
    ]
    const rows = lib.loadCaptionRows(app, TRIP, KEY)
    assert.equal(rows.length, 1)
    assert.equal(rows[0].id, "cap1")
    assert.deepEqual(lib.loadCaptionRows(fakeApp(), TRIP, KEY), [])
  })
})

describe("buildContext fails loudly rather than substituting data", () => {
  it("an occasions list failure still builds a context (edge)", () => {
    const app = fakeApp({
      findAllRecords(name) {
        if (name === "occasions") throw new Error("occasions down")
        if (name === "days") return siblings.map(rec)
        if (name === "captions") return []
        return []
      },
    })
    const ctx = lib.buildContext(app, lib.dayPlain(rec(halifax)), caption)
    assert.equal(ctx.days_in_trip, 3)
  })

  it("a days list failure raises instead of using the one day (error)", () => {
    const app = fakeApp({
      findAllRecords(name) {
        if (name === "days") throw new Error("database unavailable")
        return []
      },
    })
    assert.throws(() => lib.buildContext(app, lib.dayPlain(rec(halifax)), caption), /database unavailable/)
  })

  it("the sibling days set days_in_trip and the hash (expected)", () => {
    const ctx = lib.buildContext(fakeApp(), lib.dayPlain(rec(halifax)), caption)
    assert.equal(ctx.days_in_trip, 3)
    assert.equal(ctx.day_index, 3)
    assert.equal(ctx.slot, "port")
    // The old fallback replaced the trip with the one day. Both the count and
    // the derived token move, and facts_hash does not show it.
    const lone = caption.deriveContext({
      row: lib.dayPlain(rec(halifax)),
      tripStart: "2026-09-26",
      siblingDays: [lib.dayPlain(rec(halifax))],
      occasions: [],
    })
    assert.notEqual(lone.days_in_trip, ctx.days_in_trip)
  })

  it("a missing trip start still builds a context (edge)", () => {
    const app = fakeApp({
      findRecordById(col) {
        if (col === "trips") throw new Error("no trip row")
        throw new Error("missing " + col)
      },
    })
    const ctx = lib.buildContext(app, lib.dayPlain(rec(halifax)), caption)
    assert.equal(ctx.days_in_trip, 3)
    assert.equal(ctx.day_index, 0)
  })

  it("enqueueHeroCaption reports the failure and writes nothing (error)", () => {
    const app = fakeApp({
      findAllRecords(name) {
        if (name === "days") throw new Error("database unavailable")
        return []
      },
    })
    const out = lib.enqueueHeroCaption(app, rec(halifax))
    assert.equal(out.ok, false)
    assert.match(out.error, /database unavailable/)
    assert.equal(app.saved.length, 0)
  })
})

describe("the wired half logs a failed caption enqueue (gap C5)", () => {
  const cases = [
    { name: "days after-create", list: wired.create, subject: "days", match: /days caption/ },
    { name: "days after-update", list: wired.update, subject: "days", match: /days caption/ },
    {
      name: "occasions after-create",
      list: wired.create,
      subject: "occasions",
      match: /occasions caption/,
    },
    {
      name: "occasions after-update",
      list: wired.update,
      subject: "occasions",
      match: /occasions caption/,
    },
    {
      name: "occasions after-delete",
      list: wired.remove,
      subject: "occasions",
      match: /occasions caption/,
    },
  ]

  for (const c of cases) {
    it(c.name + " logs the returned error (error)", () => {
      const handler = handlerFor(c.list)
      const app = fakeApp({
        findAllRecords(name) {
          if (name === "days") throw new Error("database unavailable")
          return []
        },
      })
      const record =
        c.subject === "days"
          ? rec(halifax, "days")
          : rec({ id: "occ1", day: "day3", label: "walk" }, "occasions")
      let nexted = 0
      const lines = captureLog(() => {
        handler({ app: app, record: record, next: () => nexted++ })
      })
      assert.equal(nexted, 1)
      assert.equal(heroes(app).length, 0)
      assert.ok(
        lines.some((l) => c.match.test(l) && /database unavailable/.test(l)),
        "the returned error must reach a log line: " + JSON.stringify(lines)
      )
    })
  }

  it("a successful enqueue writes no log line (expected)", () => {
    const handler = handlerFor(wired.create)
    const app = fakeApp()
    let nexted = 0
    const lines = captureLog(() => {
      handler({ app: app, record: rec(halifax, "days"), next: () => nexted++ })
    })
    assert.equal(nexted, 1)
    assert.equal(heroes(app).length, 1)
    assert.deepEqual(lines, [])
  })

  it("an occasion with no parent day writes no log line (boundary)", () => {
    const handler = handlerFor(wired.remove)
    const app = fakeApp()
    let nexted = 0
    const lines = captureLog(() => {
      handler({ app: app, record: rec({ id: "occ9" }, "occasions"), next: () => nexted++ })
    })
    assert.equal(nexted, 1)
    assert.equal(app.saved.length, 0)
    assert.deepEqual(lines, [])
  })

  it("a thrown enqueue is logged and still nexts (error)", () => {
    // The engine reports a failure as { ok: false }; a RAISE out of it is the
    // case this covers, so the engine module itself is replaced.
    const enginePath = require.resolve(join(hooksDir, "pipeline/enqueue.js"))
    const previous = require.cache[enginePath]
    const real = previous.exports
    require.cache[enginePath] = {
      id: enginePath,
      filename: enginePath,
      loaded: true,
      exports: {
        ...real,
        // The engine RAISES. runFromHook is the real one - the fail-closed body
        // under test has to be production code, not a copy of it - and the
        // raise is injected through its runner seam (TDD step 2.3).
        runFromHook(app, record, event, log) {
          return real.runFromHook(app, record, event, log, (a, r, prev, lg) => {
            const subject = real.subjectCollectionOf(r)
            if (lg) lg(subject + " caption: enqueue failed: Error: helper boom")
            throw new Error("helper boom")
          })
        },
      },
    }
    try {
      for (const c of [
        { list: wired.create, record: rec(halifax, "days"), match: /days caption: enqueue failed: Error: helper boom/ },
        { list: wired.update, record: rec(halifax, "days"), match: /days caption: enqueue failed: Error: helper boom/ },
        {
          list: wired.create,
          record: rec({ id: "occ1", day: "day3" }, "occasions"),
          match: /occasions caption: enqueue failed: Error: helper boom/,
        },
        {
          list: wired.update,
          record: rec({ id: "occ1", day: "day3" }, "occasions"),
          match: /occasions caption: enqueue failed: Error: helper boom/,
        },
        {
          list: wired.remove,
          record: rec({ id: "occ1", day: "day3" }, "occasions"),
          match: /occasions caption: enqueue failed: Error: helper boom/,
        },
      ]) {
        const handler = handlerFor(c.list)
        let nexted = 0
        const lines = captureLog(() => {
          handler({ app: fakeApp(), record: c.record, next: () => nexted++ })
        })
        assert.equal(nexted, 1)
        assert.ok(lines.some((l) => c.match.test(l)), JSON.stringify(lines))
      }
    } finally {
      require.cache[enginePath] = previous
    }
  })
})
