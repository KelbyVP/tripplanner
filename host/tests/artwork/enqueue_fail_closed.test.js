/**
 * Gap C4 and C5 for the artwork enqueue path.
 *
 * C4: the duplicate lookup must fail closed. A database failure that reads as
 * "no live row" enqueues a second artwork for a key that already has one.
 * C5: the wired half must inspect the returned result. A returned
 * { ok: false } used to reach no log at all.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import { libFor } from "./engine_adapter.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

const catalog = require(join(hooksDir, "catalog.js"))
const promptLib = require(join(hooksDir, "assets/artwork_prompt_lib.js"))
const daysLib = libFor("days")
const occLib = libFor("occasions")

const wired = { create: [], update: [], delete: [] }

function collect(list) {
  return function (handler) {
    var tags = Array.prototype.slice.call(arguments, 1)
    list.push({ handler: handler, tags: tags })
  }
}

globalThis.__hooks = hooksDir
globalThis.onRecordAfterCreateSuccess = collect(wired.create)
globalThis.onRecordAfterUpdateSuccess = collect(wired.update)
globalThis.onRecordAfterDeleteSuccess = collect(wired.delete)
globalThis.Record = function Record() {
  this._f = {}
  this.set = (k, v) => {
    this._f[k] = v
  }
  this.get = (k) => this._f[k]
}

// One wired half, for every subject and every asset type (invariant I3). The
// two per-subject .pb.js files this suite used to load are gone, and with them
// the collection tag they registered under: the engine reads the subject off
// the written record instead.
require(join(hooksDir, "derive.pb.js"))

function handlerFor(list) {
  assert.equal(list.length, 1, "exactly one wired handler expected")
  assert.deepEqual(list[0].tags, [], "the wired half must not filter by collection")
  return list[0].handler
}

/** Artwork rows only, so a caption written off the same subject is not counted. */
function postcards(app) {
  return app.saved.filter((r) => r.get("role") === "postcard")
}

const halifax = {
  id: "day4",
  place_name: "Halifax",
  country: "Canada",
  kind: "port",
  date: "2026-09-29",
  scope: "scope1",
  created_by: "user1",
}

const breakfast = {
  id: "occ1",
  day: "day4",
  start: "08:00",
  label: "Breakfast",
  kind: "other",
  exposure: "indoor",
  dress_code: "casual",
  scope: "scope1",
  created_by: "user1",
}

function rec(fields, collectionName) {
  return {
    id: fields.id,
    get(name) {
      return name === "id" ? fields.id : fields[name]
    },
    collection() {
      return { name: collectionName || (fields.day ? "occasions" : "days") }
    },
    original() {
      return null
    },
  }
}

/**
 * Both finders answer, so the test does not pin which one the engine calls.
 * `hit` is null for a clear key, or a live artwork record for a busy key.
 *
 * findAllRecords is here because one subject write now derives BOTH asset
 * types: the artwork live read goes through findRecordsByFilter and the caption
 * envelope through findAllRecords. A fake that served only one of them would
 * make every case look like a caption failure.
 */
function fakeApp(over) {
  const saved = []
  const app = {
    saved: saved,
    hit: null,
    findFirstRecordByFilter() {
      return app.hit
    },
    findRecordsByFilter() {
      return app.hit ? [app.hit] : []
    },
    findAllRecords(name) {
      if (name === "days") return [rec(halifax, "days")]
      if (name === "occasions") return [rec(breakfast, "occasions")]
      return []
    },
    findRecordById(collection, id) {
      if (collection === "trips") return rec({ id: id, start: "2026-09-26" }, "trips")
      return rec(halifax, "days")
    },
    findCollectionByNameOrId(name) {
      return { name: name || "artworks" }
    },
    save(r) {
      saved.push(r)
    },
  }
  return Object.assign(app, over || {})
}

/** Every read fails, so neither asset type can enqueue behind the other. */
function brokenApp() {
  return fakeApp({
    findFirstRecordByFilter() {
      throw new Error("database unavailable")
    },
    findRecordsByFilter() {
      throw new Error("database unavailable")
    },
    findAllRecords() {
      throw new Error("database unavailable")
    },
  })
}

function busyApp(key) {
  const app = fakeApp()
  app.hit = liveArtwork(key)
  return app
}

function liveArtwork(key) {
  return {
    id: "art1",
    get(name) {
      if (name === "subject_key") return key
      if (name === "role") return "postcard"
      if (name === "status") return "published"
      return undefined
    },
  }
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

describe("days artwork duplicate lookup fails closed (gap C4)", () => {
  it("a lookup failure does not enqueue a second artwork (error)", () => {
    const app = brokenApp()
    const out = daysLib.enqueue(app, rec(halifax), null, promptLib, catalog)
    assert.equal(out.ok, false)
    assert.match(out.error, /database unavailable/)
    assert.equal(app.saved.length, 0, "a failed lookup must not enqueue")
  })

  it("an app without the finder does not enqueue (boundary)", () => {
    const app = fakeApp()
    delete app.findFirstRecordByFilter
    delete app.findRecordsByFilter
    const out = daysLib.enqueue(app, rec(halifax), null, promptLib, catalog)
    assert.equal(out.ok, false)
    assert.equal(app.saved.length, 0)
  })

  it("a clear lookup enqueues and a live row skips (expected)", () => {
    const clear = fakeApp()
    const first = daysLib.enqueue(clear, rec(halifax), null, promptLib, catalog)
    assert.equal(first.ok, true, first.error)
    assert.equal(first.skipped, false)
    assert.equal(clear.saved.length, 1)

    const key = promptLib.subjectKey("days", halifax, catalog.ARTWORK_OF.days)
    const busy = busyApp(key)
    const second = daysLib.enqueue(busy, rec(halifax), null, promptLib, catalog)
    assert.equal(second.ok, true)
    assert.equal(second.skipped, true)
    assert.equal(busy.saved.length, 0)
  })
})

describe("occasions artwork duplicate lookup fails closed (gap C4)", () => {
  it("a lookup failure does not enqueue a second artwork (error)", () => {
    const app = brokenApp()
    const out = occLib.enqueue(
      app,
      rec(breakfast),
      null,
      promptLib,
      catalog
    )
    assert.equal(out.ok, false)
    assert.match(out.error, /database unavailable/)
    assert.equal(app.saved.length, 0, "a failed lookup must not enqueue")
  })

  it("an app without the finder does not enqueue (boundary)", () => {
    const app = fakeApp()
    delete app.findFirstRecordByFilter
    delete app.findRecordsByFilter
    const out = occLib.enqueue(
      app,
      rec(breakfast),
      null,
      promptLib,
      catalog
    )
    assert.equal(out.ok, false)
    assert.equal(app.saved.length, 0)
  })

  it("a clear lookup enqueues and a live row skips (expected)", () => {
    const clear = fakeApp()
    const first = occLib.enqueue(
      clear,
      rec(breakfast),
      null,
      promptLib,
      catalog
    )
    assert.equal(first.ok, true, first.error)
    assert.equal(clear.saved.length, 1)

    // Keyed off the row the engine keys on: the projection plus the parent's
    // `date`, which the occasion key has named since TDD step 2.7. Built from
    // the raw `breakfast` this planted a live row under a key the engine never
    // looks up, so the skip it asserts would have been vacuous.
    const key = promptLib.subjectKey(
      "occasions",
      occLib.keyedRow(fakeApp(), rec(breakfast)),
      catalog.ARTWORK_OF.occasions
    )
    const busy = busyApp(key)
    const second = occLib.enqueue(
      busy,
      rec(breakfast),
      null,
      promptLib,
      catalog
    )
    assert.equal(second.ok, true)
    assert.equal(second.skipped, true)
    assert.equal(busy.saved.length, 0)
  })
})

describe("the wired half logs a failed enqueue (gap C5)", () => {
  const cases = [
    { name: "days after-create", list: wired.create, subject: "days", row: halifax, match: /days artwork/ },
    { name: "days after-update", list: wired.update, subject: "days", row: halifax, match: /days artwork/ },
    {
      name: "occasions after-create",
      list: wired.create,
      subject: "occasions",
      row: breakfast,
      match: /occasions artwork/,
    },
    {
      name: "occasions after-update",
      list: wired.update,
      subject: "occasions",
      row: breakfast,
      match: /occasions artwork/,
    },
  ]

  for (const c of cases) {
    it(c.name + " logs the returned error (error)", () => {
      const handler = handlerFor(c.list)
      const app = brokenApp()
      let nexted = 0
      const lines = captureLog(() => {
        handler({ app: app, record: rec(c.row, c.subject), next: () => nexted++ })
      })
      assert.equal(nexted, 1)
      assert.equal(app.saved.length, 0)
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
    assert.equal(postcards(app).length, 1)
    assert.deepEqual(lines, [])
  })

  it("a skipped enqueue writes no log line (edge)", () => {
    const handler = handlerFor(wired.update)
    const key = promptLib.subjectKey("days", halifax, catalog.ARTWORK_OF.days)
    const app = busyApp(key)
    let nexted = 0
    const lines = captureLog(() => {
      handler({ app: app, record: rec(halifax, "days"), next: () => nexted++ })
    })
    assert.equal(nexted, 1)
    assert.equal(postcards(app).length, 0)
    assert.deepEqual(lines, [])
  })

  it("an original() that raises still logs the enqueue failure (boundary)", () => {
    const handler = handlerFor(wired.update)
    const app = brokenApp()
    let nexted = 0
    const record = {
      id: halifax.id,
      get(name) {
        return name === "id" ? halifax.id : halifax[name]
      },
      collection() {
        return { name: "days" }
      },
      original() {
        throw new Error("no previous revision")
      },
    }
    const lines = captureLog(() => {
      handler({ app: app, record: record, next: () => nexted++ })
    })
    assert.equal(nexted, 1)
    assert.equal(app.saved.length, 0)
    assert.ok(
      lines.some((l) => /days artwork: enqueue failed/.test(l)),
      "the returned error must reach a log line: " + JSON.stringify(lines)
    )
  })

  it("occasions update original() throw still nexts (boundary)", () => {
    const handler = handlerFor(wired.update)
    const record = {
      id: breakfast.id,
      get(name) {
        return name === "id" ? breakfast.id : breakfast[name]
      },
      collection() {
        return { name: "occasions" }
      },
      original() {
        throw new Error("no previous")
      },
    }
    let nexted = 0
    handler({ app: fakeApp(), record, next: () => nexted++ })
    assert.equal(nexted, 1)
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
            if (lg) lg(subject + " artwork: enqueue failed: Error: helper boom")
            throw new Error("helper boom")
          })
        },
      },
    }
    try {
      for (const c of [
        { list: wired.create, subject: "days", row: halifax, match: /days artwork: enqueue failed: Error: helper boom/ },
        { list: wired.update, subject: "days", row: halifax, match: /days artwork: enqueue failed: Error: helper boom/ },
        { list: wired.create, subject: "occasions", row: breakfast, match: /occasions artwork: enqueue failed: Error: helper boom/ },
        { list: wired.update, subject: "occasions", row: breakfast, match: /occasions artwork: enqueue failed: Error: helper boom/ },
      ]) {
        const handler = handlerFor(c.list)
        let nexted = 0
        const lines = captureLog(() => {
          handler({ app: fakeApp(), record: rec(c.row, c.subject), next: () => nexted++ })
        })
        assert.equal(nexted, 1)
        assert.ok(
          lines.some((l) => c.match.test(l)),
          JSON.stringify(lines)
        )
      }
    } finally {
      require.cache[enginePath] = previous
    }
  })
})
