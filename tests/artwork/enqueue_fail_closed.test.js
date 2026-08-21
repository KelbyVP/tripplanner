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

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

const catalog = require(join(hooksDir, "catalog.js"))
const promptLib = require(join(hooksDir, "artwork_prompt_lib.js"))
const daysLib = require(join(hooksDir, "days_artwork_lib.js"))
const occLib = require(join(hooksDir, "occasions_artwork_lib.js"))

const wired = { create: [], update: [] }

function collect(list) {
  return function (handler) {
    var tags = Array.prototype.slice.call(arguments, 1)
    list.push({ handler: handler, tags: tags })
  }
}

globalThis.__hooks = hooksDir
globalThis.onRecordAfterCreateSuccess = collect(wired.create)
globalThis.onRecordAfterUpdateSuccess = collect(wired.update)
globalThis.Record = function Record() {
  this._f = {}
  this.set = (k, v) => {
    this._f[k] = v
  }
  this.get = (k) => this._f[k]
}

require(join(hooksDir, "days_artwork.pb.js"))
require(join(hooksDir, "occasions_artwork.pb.js"))

function handlerFor(list, tag) {
  const hit = list.filter((r) => r.tags.indexOf(tag) >= 0)
  assert.equal(hit.length, 1, "one " + tag + " handler expected")
  return hit[0].handler
}

const halifax = {
  id: "day4",
  port_name: "Halifax",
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

function rec(fields) {
  return {
    id: fields.id,
    get(name) {
      return name === "id" ? fields.id : fields[name]
    },
    original() {
      return null
    },
  }
}

/**
 * Both finders answer, so the test does not pin which one the library calls.
 * `hit` is null for a clear key, or a live artwork record for a busy key.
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
    findRecordById() {
      return rec(halifax)
    },
    findCollectionByNameOrId() {
      return { name: "artworks" }
    },
    save(r) {
      saved.push(r)
    },
  }
  return Object.assign(app, over || {})
}

function brokenApp() {
  return fakeApp({
    findFirstRecordByFilter() {
      throw new Error("database unavailable")
    },
    findRecordsByFilter() {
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
    const out = daysLib.enqueueDayPostcard(app, rec(halifax), null, promptLib, catalog)
    assert.equal(out.ok, false)
    assert.match(out.error, /database unavailable/)
    assert.equal(app.saved.length, 0, "a failed lookup must not enqueue")
  })

  it("an app without the finder does not enqueue (boundary)", () => {
    const app = fakeApp()
    delete app.findFirstRecordByFilter
    delete app.findRecordsByFilter
    const out = daysLib.enqueueDayPostcard(app, rec(halifax), null, promptLib, catalog)
    assert.equal(out.ok, false)
    assert.equal(app.saved.length, 0)
  })

  it("a clear lookup enqueues and a live row skips (expected)", () => {
    const clear = fakeApp()
    const first = daysLib.enqueueDayPostcard(clear, rec(halifax), null, promptLib, catalog)
    assert.equal(first.ok, true, first.error)
    assert.equal(first.skipped, false)
    assert.equal(clear.saved.length, 1)

    const key = promptLib.subjectKey("days", halifax, catalog.ARTWORK_OF.days)
    const busy = busyApp(key)
    const second = daysLib.enqueueDayPostcard(busy, rec(halifax), null, promptLib, catalog)
    assert.equal(second.ok, true)
    assert.equal(second.skipped, true)
    assert.equal(busy.saved.length, 0)
  })
})

describe("occasions artwork duplicate lookup fails closed (gap C4)", () => {
  it("a lookup failure does not enqueue a second artwork (error)", () => {
    const app = brokenApp()
    const out = occLib.enqueueOccasionPostcard(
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
    const out = occLib.enqueueOccasionPostcard(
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
    const first = occLib.enqueueOccasionPostcard(
      clear,
      rec(breakfast),
      null,
      promptLib,
      catalog
    )
    assert.equal(first.ok, true, first.error)
    assert.equal(clear.saved.length, 1)

    const key = promptLib.subjectKey(
      "occasions",
      breakfast,
      catalog.ARTWORK_OF.occasions
    )
    const busy = busyApp(key)
    const second = occLib.enqueueOccasionPostcard(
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

describe("the wired halves log a failed enqueue (gap C5)", () => {
  const cases = [
    { name: "days after-create", list: wired.create, tag: "days", row: halifax, match: /days artwork/ },
    { name: "days after-update", list: wired.update, tag: "days", row: halifax, match: /days artwork/ },
    {
      name: "occasions after-create",
      list: wired.create,
      tag: "occasions",
      row: breakfast,
      match: /occasions artwork/,
    },
    {
      name: "occasions after-update",
      list: wired.update,
      tag: "occasions",
      row: breakfast,
      match: /occasions artwork/,
    },
  ]

  for (const c of cases) {
    it(c.name + " logs the returned error (error)", () => {
      const handler = handlerFor(c.list, c.tag)
      const app = brokenApp()
      let nexted = 0
      const lines = captureLog(() => {
        handler({ app: app, record: rec(c.row), next: () => nexted++ })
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
    const handler = handlerFor(wired.create, "days")
    const app = fakeApp()
    let nexted = 0
    const lines = captureLog(() => {
      handler({ app: app, record: rec(halifax), next: () => nexted++ })
    })
    assert.equal(nexted, 1)
    assert.equal(app.saved.length, 1)
    assert.deepEqual(lines, [])
  })

  it("a skipped enqueue writes no log line (edge)", () => {
    const handler = handlerFor(wired.update, "days")
    const key = promptLib.subjectKey("days", halifax, catalog.ARTWORK_OF.days)
    const app = busyApp(key)
    let nexted = 0
    const lines = captureLog(() => {
      handler({ app: app, record: rec(halifax), next: () => nexted++ })
    })
    assert.equal(nexted, 1)
    assert.equal(app.saved.length, 0)
    assert.deepEqual(lines, [])
  })

  it("an original() that raises still logs the enqueue failure (boundary)", () => {
    const handler = handlerFor(wired.update, "days")
    const app = brokenApp()
    let nexted = 0
    const record = {
      id: halifax.id,
      get(name) {
        return name === "id" ? halifax.id : halifax[name]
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
    const handler = handlerFor(wired.update, "occasions")
    const record = {
      id: breakfast.id,
      get(name) {
        return name === "id" ? breakfast.id : breakfast[name]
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
    const daysPath = require.resolve(join(hooksDir, "days_artwork_lib.js"))
    const occPath = require.resolve(join(hooksDir, "occasions_artwork_lib.js"))
    const prevDays = require.cache[daysPath]
    const prevOcc = require.cache[occPath]
    require.cache[daysPath] = {
      id: daysPath,
      filename: daysPath,
      loaded: true,
      exports: {
        enqueueDayPostcard() {
          throw new Error("helper boom")
        },
      },
    }
    require.cache[occPath] = {
      id: occPath,
      filename: occPath,
      loaded: true,
      exports: {
        enqueueOccasionPostcard() {
          throw new Error("helper boom")
        },
      },
    }
    try {
      for (const c of [
        { list: wired.create, tag: "days", row: halifax, match: /days artwork: enqueue failed: Error: helper boom/ },
        { list: wired.update, tag: "days", row: halifax, match: /days artwork: enqueue failed: Error: helper boom/ },
        { list: wired.create, tag: "occasions", row: breakfast, match: /occasions artwork: enqueue failed: Error: helper boom/ },
        { list: wired.update, tag: "occasions", row: breakfast, match: /occasions artwork: enqueue failed: Error: helper boom/ },
      ]) {
        const handler = handlerFor(c.list, c.tag)
        let nexted = 0
        const lines = captureLog(() => {
          handler({ app: fakeApp(), record: rec(c.row), next: () => nexted++ })
        })
        assert.equal(nexted, 1)
        assert.ok(
          lines.some((l) => c.match.test(l)),
          JSON.stringify(lines)
        )
      }
    } finally {
      require.cache[daysPath] = prevDays
      require.cache[occPath] = prevOcc
    }
  })
})
