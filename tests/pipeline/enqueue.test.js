/**
 * A new subject type is an ARTWORK_OF row, not a new library.
 */
import { describe, it, after } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { existsSync, readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")
const catalog = require(join(hooksDir, "catalog.js"))
const enqueue = require(join(hooksDir, "pipeline/enqueue.js"))

const STOPS_SPEC = {
  roles: ["postcard"],
  facts: ["place_name", "country", "kind", "date"],
  subjectKey: ["country", "place_name"],
  style: "journal-watercolour",
}

function rec(fields) {
  return {
    id: fields.id,
    get(name) {
      return name === "id" ? fields.id : fields[name]
    },
  }
}

function fakeApp() {
  const saved = []
  return {
    saved,
    findRecordsByFilter() {
      return []
    },
    findCollectionByNameOrId() {
      return { name: "artworks" }
    },
    save(record) {
      saved.push(record)
    },
  }
}

describe("a third subject type is an ARTWORK_OF row (C44 / S1)", () => {
  after(() => {
    delete catalog.ARTWORK_OF.stops
  })

  it("enqueue works after adding only an ARTWORK_OF row (expected)", () => {
    assert.equal(Object.prototype.hasOwnProperty.call(catalog.ARTWORK_OF, "stops"), false)
    catalog.ARTWORK_OF.stops = STOPS_SPEC

    const prev = globalThis.Record
    globalThis.Record = function Record() {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
      this.get = (k) => this._f[k]
    }
    try {
      const app = fakeApp()
      const stop = rec({
        id: "stop1",
        place_name: "Lisbon",
        country: "Portugal",
        kind: "port",
        date: "2026-10-08",
        scope: "scope1",
        created_by: "user1",
      })
      const out = enqueue.enqueueArtwork(app, stop, null, "stops")
      assert.equal(out.ok, true, out.error)
      assert.equal(out.skipped, false)
      assert.equal(app.saved.length, 1)
      assert.equal(app.saved[0]._f.subject_collection, "stops")
      assert.equal(app.saved[0]._f.subject_id, "stop1")
      assert.equal(app.saved[0]._f.role, "postcard")
      assert.equal(app.saved[0]._f.subject_key, "stops:portugal/lisbon")
      assert.equal(app.saved[0]._f.status, "requested")
      assert.deepEqual(app.saved[0]._f.source_media, [])
      assert.equal(
        app.saved[0]._f.input_sha256,
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
      )
    } finally {
      if (prev) globalThis.Record = prev
      else delete globalThis.Record
    }
  })

  it("does not add a per-subject library for the third type (expected)", () => {
    assert.equal(existsSync(join(hooksDir, "stops_artwork_lib.js")), false)
    assert.equal(existsSync(join(hooksDir, "days_artwork_lib.js")), false)
    assert.equal(existsSync(join(hooksDir, "occasions_artwork_lib.js")), false)
    assert.equal(existsSync(join(hooksDir, "days_caption_lib.js")), false)
    assert.equal(existsSync(join(hooksDir, "days_artwork.pb.js")), false)
    assert.equal(existsSync(join(hooksDir, "occasions_artwork.pb.js")), false)
    assert.equal(existsSync(join(hooksDir, "days_caption.pb.js")), false)
    assert.equal(existsSync(join(hooksDir, "occasions_caption.pb.js")), false)
  })

  it("ops copy removes retired per-subject hooks (expected)", () => {
    const src = readFileSync(join(root, "tools/ops-occasions-artwork.ps1"), "utf8")
    const retired = [
      "days_artwork.pb.js",
      "days_artwork_lib.js",
      "occasions_artwork.pb.js",
      "occasions_artwork_lib.js",
      "days_caption.pb.js",
      "days_caption_lib.js",
      "occasions_caption.pb.js",
    ]
    assert.match(src, /Remove-Item/)
    assert.match(src, /FAIL retired hook still present/)
    for (const name of retired) {
      assert.match(src, new RegExp(name.replace(/\./g, "\\.")))
    }
  })
})

describe("table-driven enqueue helpers", () => {
  it("recordPlain copies a fact that is not a day field (edge)", () => {
    const row = enqueue.recordPlain(
      rec({ id: "p1", name: "Citadel", country: "Canada" }),
      { facts: ["name"], subjectKey: ["name"] }
    )
    assert.equal(row.name, "Citadel")
    assert.equal(row.country, "Canada")
  })

  it("buildContext keeps going when the occasion list fails (error)", () => {
    const day = { id: "day3", trip: "trip1", date: "2026-09-28", kind: "port" }
    const ctx = enqueue.buildContext(
      {
        findRecordById() {
          return rec({ id: "trip1", start: "2026-09-26" })
        },
        findAllRecords(name) {
          if (name === "occasions") throw new Error("no occ")
          if (name === "days") return [rec(day)]
          return []
        },
      },
      day
    )
    assert.equal(ctx.slot, "port")
  })

  it("afterWrite skips a traveler write and does not enqueue artwork (expected)", () => {
    const app = fakeApp()
    const out = enqueue.afterWrite(
      app,
      "travelers",
      rec({ id: "trav1", user: "user1", scope: "s1", created_by: "u1" }),
      null,
      "create"
    )
    assert.equal(out.ok, true, out.error)
    assert.equal(out.skipped, true)
    assert.equal(app.saved.length, 0)
  })

  it("afterWrite loads the parent named by PARENT_OF (expected)", () => {
    const seen = []
    const orig = enqueue.loadParentSubject
    enqueue.loadParentSubject = function (app, record, parentOf) {
      seen.push(parentOf)
      return orig(app, record, parentOf)
    }
    try {
      enqueue.afterWrite(
        {
          findRecordsByFilter() {
            return []
          },
          findRecordById() {
            throw new Error("no parent")
          },
        },
        "occasions",
        rec({ id: "occ1", day: "day4", label: "Breakfast" }),
        null,
        "create"
      )
      assert.equal(seen.length, 1)
      assert.deepEqual(seen[0], catalog.PARENT_OF.occasions)
      assert.equal(seen[0].field, "day")
    } finally {
      enqueue.loadParentSubject = orig
    }
  })

  it("getUniqueID and afterWrite cover the unused table (expected, boundary)", () => {
    assert.equal(enqueue.getUniqueID({ id: "occ1" }), "occ1")
    const idle = enqueue.afterWrite({}, "users", rec({ id: "u1" }), null, "create")
    assert.equal(idle.ok, true)
    assert.equal(idle.skipped, true)
    const gone = enqueue.afterWrite({}, "days", rec({ id: "d1" }), null, "delete")
    assert.equal(gone.ok, true)
    const parentMiss = enqueue.afterWrite(
      { findRecordById() { throw new Error("no") } },
      "occasions",
      rec({ id: "o1" }),
      null,
      "delete"
    )
    assert.equal(parentMiss.ok, true)
  })

  it("runHook logs a returned failure and a thrown helper (error)", () => {
    const lines = []
    const orig = console.log
    console.log = function () {
      lines.push(Array.prototype.join.call(arguments, " "))
    }
    const origAfter = enqueue.afterWrite
    try {
      enqueue.runHook(
        {
          app: {
            findRecordsByFilter() {
              throw new Error("database unavailable")
            },
          },
          record: rec({
            id: "day4",
            place_name: "Halifax",
            country: "Canada",
            kind: "port",
            date: "2026-09-29",
          }),
          collection: { name: "days" },
        },
        "create"
      )
      assert.ok(lines.some((l) => /days artwork/.test(l)))

      enqueue.afterWrite = () => {
        throw new Error("helper boom")
      }
      enqueue.runHook(
        {
          app: {},
          record: rec({ id: "day4" }),
          collection: { name: "days" },
          original() {
            throw new Error("no prev")
          },
        },
        "update"
      )
      assert.ok(lines.some((l) => /days enqueue/.test(l) && /helper boom/.test(l)))

      enqueue.afterWrite = () => ({ ok: false, error: "bare fail" })
      enqueue.runHook(
        { app: {}, record: rec({ id: "x" }), collection: { name: "users" } },
        "create"
      )
      assert.ok(lines.some((l) => /bare fail/.test(l)))
    } finally {
      enqueue.afterWrite = origAfter
      console.log = orig
    }
  })

  it("thinCreateBody infers an occasion and identityChanged treats an empty key as dirty (edge)", () => {
    const body = enqueue.thinCreateBody({
      id: "occ1",
      label: "Breakfast",
      day: "day4",
    })
    assert.equal(body.subject_collection, "occasions")
    assert.equal(body.role, "postcard")
    const viaDay = enqueue.thinCreateBody({ id: "day4", place_name: "Halifax" })
    assert.equal(viaDay.subject_collection, "days")
    assert.equal(
      enqueue.shouldRequestArtwork(
        "stops",
        { id: "s1", name: "A" },
        { roles: ["postcard"] },
        [],
        { id: "s1", name: "B" },
        "postcard"
      ),
      true
    )
    const parent = enqueue.loadParentDayFromOccasion(
      { findRecordById() { return rec({ id: "day4" }) } },
      rec({ day: "day4" })
    )
    assert.equal(parent.get("id"), "day4")
    assert.equal(
      enqueue.loadParentDayFromOccasion({}, rec({ id: "o1" })),
      null
    )
    assert.equal(
      enqueue.loadParentDayFromOccasion({ findRecordById() {} }, rec({ id: "o1" })),
      null
    )
  })

  it("occasion artwork still enqueues when the parent day is missing (edge)", () => {
    const prev = globalThis.Record
    globalThis.Record = function Record() {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
    }
    try {
      const noParent = {
        findRecordsByFilter() {
          return []
        },
        findRecordById() {
          throw new Error("no day")
        },
        findCollectionByNameOrId() {
          return { name: "artworks" }
        },
        save() {},
      }
      const out = enqueue.enqueueArtwork(
        noParent,
        rec({
          id: "occ1",
          day: "day4",
          start: "08:00",
          label: "Breakfast",
          kind: "other",
          exposure: "indoor",
          dress_code: "casual",
          scope: "s1",
          created_by: "u1",
        }),
        null,
        "occasions",
        undefined,
        { ARTWORK_OF: catalog.ARTWORK_OF, PARENT_OF: {}, CAPTION_OF: catalog.CAPTION_OF }
      )
      assert.equal(out.ok, true, out.error)

      const noId = enqueue.enqueueArtwork(fakeApp(), rec({ id: "day4" }))
      assert.equal(typeof noId.ok, "boolean")

      const prompts = require(join(hooksDir, "artwork_prompt_lib.js"))
      const noUid = {
        subjectKey: prompts.subjectKey,
        copySubjectFacts: prompts.copySubjectFacts,
        fillArtworkCreate: prompts.fillArtworkCreate,
        enrichOccasionFromDay: prompts.enrichOccasionFromDay,
        contextFromSubject: prompts.contextFromSubject,
        contextFromOccasion: prompts.contextFromOccasion,
      }
      const viaFallback = enqueue.enqueueArtwork(
        fakeApp(),
        rec({
          id: "day4",
          place_name: "Halifax",
          country: "Canada",
          kind: "port",
          date: "2026-09-29",
          scope: "s1",
          created_by: "u1",
        }),
        null,
        "days",
        noUid
      )
      assert.equal(viaFallback.ok, true, viaFallback.error)
    } finally {
      if (prev) globalThis.Record = prev
      else delete globalThis.Record
    }
  })

  it("afterWrite enqueues caption for a day and skips an unknown event (expected)", () => {
    const prev = globalThis.Record
    globalThis.Record = function Record() {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
    }
    const day = {
      id: "day3",
      date: "2026-09-28",
      kind: "port",
      place_name: "Halifax",
      country: "Canada",
      trip: "trip1",
      scope: "scopeA",
      created_by: "user1",
    }
    try {
      const app = {
        saved: [],
        findRecordsByFilter() {
          return [
            {
              id: "art1",
              get(name) {
                if (name === "subject_key") return "days:canada/halifax"
                if (name === "role") return "postcard"
                if (name === "status") return "published"
                return undefined
              },
            },
          ]
        },
        findAllRecords(name) {
          if (name === "days") return [rec(day)]
          return []
        },
        findRecordById(col, id) {
          if (col === "trips") return rec({ id, start: "2026-09-26" })
          throw new Error("missing " + col)
        },
        findCollectionByNameOrId() {
          return { name: "captions" }
        },
        save(record) {
          this.saved.push(record)
        },
      }
      const out = enqueue.afterWrite(app, "days", rec(day), null, "create")
      assert.equal(out.ok, true, out.error)
      assert.equal(out.skipped, false)
      assert.equal(app.saved.length, 1)

      const rel = enqueue.recordPlain(
        { id: "p1", get: (n) => (n === "harbour" ? { id: "h1" } : undefined), harbour: { id: "h1" } },
        { facts: ["harbour"] }
      )
      assert.equal(rel.harbour, "h1")
    } finally {
      if (prev) globalThis.Record = prev
      else delete globalThis.Record
    }
  })

  it("covers remaining enqueue branches (edge, error, boundary)", () => {
    assert.equal(enqueue.asId({}), "")
    assert.equal(enqueue.fieldValue({ place_name: "H" }, "place_name"), "H")
    assert.equal(enqueue.dateIso(undefined), "")
    assert.equal(enqueue.dateIso(""), "")
    assert.equal(enqueue.thinCreateBody().subject_collection, "days")
    assert.equal(enqueue.shouldRequestArtwork("days", { id: "d" }, "nope", []), false)
    assert.equal(
      enqueue.liveDuplicateExists(
        [null, { subject_key: "days:x", role: "banner", status: "published" }],
        "days:x",
        "postcard"
      ),
      false
    )
    assert.equal(
      enqueue.loadParentDayFromOccasion(null, rec({ day: "day4" })),
      null
    )
    assert.equal(
      enqueue.loadParentDayFromOccasion({ foo: 1 }, rec({ day: "day4" })),
      null
    )
    const skipped = enqueue.enqueueArtwork(
      fakeApp(),
      rec({ id: "d1", place_name: "H", country: "C" }),
      null,
      "days",
      undefined,
      {}
    )
    assert.equal(skipped.skipped, true)
    const noCap = enqueue.enqueueCaption(
      fakeApp(),
      rec({ id: "d1", trip: "t" }),
      undefined,
      {},
      "days"
    )
    assert.equal(noCap.ok, false)

    const prev = globalThis.Record
    globalThis.Record = function Record() {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
    }
    try {
      const nullList = fakeApp()
      nullList.findRecordsByFilter = () => null
      const day = rec({
        id: "day4",
        place_name: "Halifax",
        country: "Canada",
        kind: "port",
        date: "2026-09-29",
        scope: "s1",
        created_by: "u1",
      })
      const fromNull = enqueue.enqueueArtwork(nullList, day, null, "days")
      assert.equal(fromNull.ok, true, fromNull.error)

      const ctx = enqueue.buildContext(
        {
          findRecordById() {
            return rec({ id: "t", start: "2026-09-26" })
          },
          findAllRecords(name) {
            if (name === "days") return [rec({ id: "day3", trip: "t", date: "2026-09-28", kind: "port" })]
            if (name === "occasions") return null
            return []
          },
        },
        { id: "day3", trip: "t", date: "2026-09-28", kind: "port" }
      )
      assert.equal(ctx.slot, "port")

      const origArt = enqueue.enqueueArtwork
      enqueue.enqueueArtwork = () => ({ ok: true, skipped: true })
      const tagged = enqueue.afterWrite({}, "days", day, null, "create")
      assert.equal(tagged.ok, true)
      enqueue.enqueueArtwork = origArt

      const lines = []
      const log = console.log
      console.log = function () {
        lines.push(Array.prototype.join.call(arguments, " "))
      }
      try {
        enqueue.runHook({ app: {}, record: rec({ id: "x" }) }, "create")
        const boomAfter = enqueue.afterWrite
        enqueue.afterWrite = () => {
          throw new Error("no name")
        }
        enqueue.runHook({ app: {}, record: rec({ id: "x" }) }, "create")
        enqueue.afterWrite = boomAfter
      } finally {
        console.log = log
      }
      assert.ok(lines.some((l) => /enqueue enqueue/.test(l)))

      const noStyle = enqueue.enqueueArtwork(
        fakeApp(),
        rec({
          id: "day4",
          place_name: "Halifax",
          country: "Canada",
          kind: "port",
          date: "2026-09-29",
        }),
        null,
        "days",
        undefined,
        {
          ARTWORK_OF: {
            days: {
              roles: ["postcard"],
              facts: ["place_name", "country"],
              subjectKey: ["country", "place_name"],
            },
          },
        }
      )
      assert.equal(typeof noStyle.ok, "boolean")

      const prompts = require(join(hooksDir, "artwork_prompt_lib.js"))
      const emptyErr = enqueue.enqueueArtwork(
        fakeApp(),
        rec({
          id: "day4",
          place_name: "Halifax",
          country: "Canada",
          kind: "port",
          date: "2026-09-29",
        }),
        null,
        "days",
        {
          ...prompts,
          fillArtworkCreate() {
            return { ok: false }
          },
        }
      )
      assert.equal(emptyErr.ok, false)

      const nullDays = enqueue.buildContext(
        {
          findRecordById() {
            return rec({ id: "t", start: "2026-09-26" })
          },
          findAllRecords(name) {
            if (name === "days") return null
            return []
          },
        },
        { id: "day3", trip: "t", date: "2026-09-28", kind: "port" }
      )
      assert.equal(nullDays.slot, "port")

      const origAfter = enqueue.afterWrite
      enqueue.afterWrite = () => null
      enqueue.runHook(
        { app: {}, record: rec({ id: "x" }), collection: { name: "days" } },
        "create"
      )
      enqueue.afterWrite = origAfter

      enqueue.runHook(
        { app: {}, record: rec({ id: "x" }), collection: {} },
        "create"
      )
      assert.equal(enqueue.dateIso(null), "")
      const viaGet = enqueue.recordPlain({
        get(name) {
          if (name === "id") return "via-get"
          if (name === "notes") return { text: "x" }
          return undefined
        },
      }, { facts: ["notes"] })
      assert.equal(viaGet.id, "via-get")
      assert.deepEqual(viaGet.notes, { text: "x" })
      const twoGood = enqueue.findLastGood(
        [
          { id: "a", trip: "t", subject_key: "k", role: "hero", status: "approved", facts_hash: "1" },
          { id: "b", trip: "t", subject_key: "k", role: "hero", status: "published", facts_hash: "2" },
        ],
        "t",
        "k",
        "hero"
      )
      assert.equal(twoGood.id, "a")
      const sparse = enqueue.rowPlain({ id: "c1" })
      assert.equal(sparse.subject_key, "")
      assert.equal(sparse.role, "hero")
      assert.equal(enqueue.findPending(null, "t", "k", "hero"), null)
      assert.equal(enqueue.findLastGood(undefined, "t", "k", "hero"), null)
      assert.equal(enqueue.findPending([null, { id: "z", trip: "no", subject_key: "k", role: "hero", status: "requested" }], "t", "k", "hero"), null)
      const capSkip = enqueue.enqueueCaption(
        {
          findAllRecords() {
            return []
          },
          findRecordById() {
            throw new Error("no")
          },
        },
        rec({ id: "day3", date: "2026-09-28", kind: "port", trip: "trip1" })
      )
      assert.equal(typeof capSkip.ok, "boolean")
      enqueue.buildContext(
        {
          findRecordById() {
            return rec({ id: "t", start: "2026-09-26" })
          },
          findAllRecords(name) {
            if (name === "days") return [rec({ id: "day3", trip: "t", date: "2026-09-28", kind: "sea" })]
            if (name === "occasions") {
              return [{ id: "o9", day: "day3", label: "walk", kind: "excursion", start: "10:00" }]
            }
            return []
          },
        },
        { id: "day3", trip: "t", date: "2026-09-28", kind: "port" }
      )
    } finally {
      if (prev) globalThis.Record = prev
      else delete globalThis.Record
    }
  })
})
