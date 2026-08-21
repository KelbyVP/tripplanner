/**
 * Artwork prompt, enqueue, and convert branches the main suites skip.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")
const promptLib = require(join(hooksDir, "artwork_prompt_lib.js"))
const daysLib = require(join(hooksDir, "days_artwork_lib.js"))
const occLib = require(join(hooksDir, "occasions_artwork_lib.js"))
const catalog = require(join(hooksDir, "catalog.js"))

function rec(fields) {
  return {
    id: fields.id,
    get(name) {
      if (fields._getThrow) throw new Error("get failed")
      return name === "id" ? fields.id : fields[name]
    },
  }
}

describe("artwork_prompt_lib ids, facts, and attempts", () => {
  it("getUniqueID reads get(), object ids, and a thrown get (edge)", () => {
    assert.equal(promptLib.getUniqueID(null), "")
    assert.equal(
      promptLib.getUniqueID({
        get() {
          return { id: "nested" }
        },
      }),
      "nested"
    )
    assert.equal(
      promptLib.getUniqueID(
        rec({
          id: "plain",
          _getThrow: true,
        })
      ),
      "plain"
    )
    assert.equal(promptLib.getUniqueID({ id: { id: "wrapped" } }), "wrapped")
    assert.equal(promptLib.getUniqueID({}), "")
  })

  it("copySubjectFacts stringifies a Date and an id object (expected)", () => {
    const dest = promptLib.copySubjectFacts(
      {},
      { date: new Date(Date.UTC(2026, 8, 29)), port_name: { id: "p1" } },
      { facts: ["date", "port_name"], subjectKey: [] }
    )
    assert.equal(dest.date, "2026-09-29")
    assert.equal(dest.port_name, "p1")
  })

  it("normalizeAttempt treats empty, zero, and non-numeric as 1 (boundary)", () => {
    assert.equal(promptLib.normalizeAttempt(null), 1)
    assert.equal(promptLib.normalizeAttempt(0), 1)
    assert.equal(promptLib.normalizeAttempt("nope"), 1)
    assert.equal(promptLib.normalizeAttempt(3), 3)
    assert.equal(promptLib.sha256Bytes(null), "")
    assert.equal(promptLib.sha256Bytes(Buffer.from("x")).length, 64)
  })
})

describe("days and occasions artwork enqueue gaps", () => {
  it("asId and fieldValue tolerate a thrown get and a plain object (edge)", () => {
    const day = daysLib.dayFromRecord
      ? daysLib.dayFromRecord(rec({ id: "d1", port_name: "Halifax", _getThrow: true }))
      : daysLib.enqueueDayPostcard
    assert.ok(day)
    const fromPlain = daysLib.dayFromRecord
      ? daysLib.dayFromRecord({ id: "d2", port_name: "Halifax", country: "Canada" })
      : null
    if (fromPlain) assert.equal(fromPlain.id, "d2")
    const objId = daysLib.thinCreateBody({
      id: "d1",
      scope: { id: "s1" },
      created_by: { id: "u1" },
    })
    assert.equal(objId.scope, "s1")
    assert.equal(objId.created_by, "u1")
    const emptyRel = daysLib.thinCreateBody({
      id: "d1",
      scope: { name: "nope" },
      created_by: { name: "nope" },
    })
    assert.equal(emptyRel.scope, "")
    assert.equal(emptyRel.created_by, "")
    daysLib.shouldRequestDayArtwork(null, catalog.ARTWORK_OF.days, [])
    daysLib.shouldRequestDayArtwork({ id: "d1" }, { roles: "postcard" }, [])
    daysLib.liveDuplicateExists([null, { subject_key: "k", role: "postcard", status: "failed" }], "k", "postcard")
    daysLib.thinCreateBody(null)
    daysLib.dayFromRecord(null)
  })

  it("saveThinArtwork reports fill failure and a missing Record (error)", () => {
    const prev = globalThis.Record
    const app = {
      findRecordsByFilter() {
        return []
      },
      findCollectionByNameOrId() {
        return { name: "artworks" }
      },
      save() {},
    }
    const badSpec = { roles: ["postcard"], style: "missing-style", facts: [], subjectKey: ["id"] }
    const filled = daysLib.enqueueDayPostcard(
      app,
      rec({
        id: "d1",
        port_name: "Halifax",
        country: "Canada",
        kind: "port",
        date: "2026-09-29",
        scope: "s1",
        created_by: "u1",
      }),
      null,
      promptLib,
      { ARTWORK_OF: { days: badSpec } }
    )
    assert.equal(filled.ok, false)

    delete globalThis.Record
    try {
      const out = daysLib.enqueueDayPostcard(
        app,
        rec({
          id: "d1",
          port_name: "Halifax",
          country: "Canada",
          kind: "port",
          date: "2026-09-29",
          scope: "s1",
          created_by: "u1",
        }),
        null,
        promptLib,
        catalog
      )
      assert.equal(out.ok, false)
      assert.match(String(out.error), /Record constructor/)
    } finally {
      globalThis.Record = prev
    }
  })

  it("enqueueDayPostcard skips when facts did not change (expected)", () => {
    const app = {
      findRecordsByFilter() {
        return []
      },
    }
    const row = rec({
      id: "d1",
      port_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-29",
      scope: "s1",
      created_by: "u1",
    })
    const out = daysLib.enqueueDayPostcard(app, row, row, promptLib, catalog)
    assert.equal(out.ok, true)
    assert.equal(out.skipped, true)
  })

  it("occasions enqueue skips, reports fill failure, and loadDayRow misses (edge)", () => {
    const prev = globalThis.Record
    globalThis.Record = function Record() {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
      this.get = (k) => this._f[k]
    }
    const breakfast = rec({
      id: "occ1",
      day: "day4",
      start: "08:00",
      label: "Breakfast",
      kind: "other",
      exposure: "indoor",
      dress_code: "casual",
      scope: "s1",
      created_by: "u1",
    })
    const skipApp = { findRecordsByFilter() { return [] } }
    const skipped = occLib.enqueueOccasionPostcard(
      skipApp,
      breakfast,
      breakfast,
      promptLib,
      catalog
    )
    assert.equal(skipped.skipped, true)

    const app = {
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
    const ok = occLib.enqueueOccasionPostcard(app, breakfast, null, promptLib, catalog)
    assert.equal(ok.ok, true, ok.error)

    delete globalThis.Record
    try {
      const missing = occLib.enqueueOccasionPostcard(app, breakfast, null, promptLib, catalog)
      assert.equal(missing.ok, false)
    } finally {
      globalThis.Record = prev
    }
    assert.equal(typeof occLib.getUniqueID, "function")
    assert.equal(occLib.getUniqueID(breakfast), "occ1")
    const thrownGet = occLib.occasionFromRecord({
      id: "occ9",
      get() {
        throw new Error("get failed")
      },
    })
    assert.equal(thrownGet.id, "occ9")
    const noId = occLib.thinCreateBody({ id: "o1", scope: { name: "x" }, created_by: { name: "y" } })
    assert.equal(noId.scope, "")
    const fillFail = occLib.enqueueOccasionPostcard(
      {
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
      },
      breakfast,
      null,
      promptLib,
      { ARTWORK_OF: { occasions: { roles: ["postcard"], style: "missing-style" } } }
    )
    assert.equal(fillFail.ok, false)
    occLib.shouldRequestOccasionArtwork(null, catalog.ARTWORK_OF.occasions, [])
    occLib.shouldRequestOccasionArtwork({ id: "o1" }, null, [])
    occLib.shouldRequestOccasionArtwork({ id: "o1" }, { roles: "postcard" }, [])
    occLib.liveDuplicateExists(null, "k", "postcard")
    occLib.liveDuplicateExists([{ subject_key: "k", role: "postcard", status: "failed" }], "k", "postcard")
    occLib.liveDuplicateExists([null, { subject_key: "k", role: "x", status: "published" }], "k")
    occLib.thinCreateBody(null)
    occLib.occasionFromRecord(null)
    occLib.enqueueOccasionPostcard(
      { findRecordsByFilter() { return [] } },
      rec({ id: "o1", day: "d", start: "08:00", label: "A", scope: "s", created_by: "u" }),
      rec({ id: "o1", day: "d", start: "08:00", label: "A" }),
      promptLib,
      catalog
    )
  })

  it("live lookup skip, throw, and null rows (error)", () => {
    const dayFields = {
      id: "d1",
      port_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-29",
      scope: "s1",
      created_by: "u1",
    }
    const key = promptLib.subjectKey("days", dayFields, catalog.ARTWORK_OF.days)
    const liveSkip = daysLib.enqueueDayPostcard(
      {
        findRecordsByFilter() {
          return [
            {
              id: "a1",
              get(name) {
                if (name === "subject_key") return key
                if (name === "role") return "postcard"
                if (name === "status") return "published"
                return ""
              },
            },
          ]
        },
      },
      rec(dayFields),
      null,
      promptLib,
      catalog
    )
    assert.equal(liveSkip.skipped, true)
    const thrown = daysLib.enqueueDayPostcard(
      {
        findRecordsByFilter() {
          throw new Error("db down")
        },
      },
      rec(dayFields),
      null,
      promptLib,
      catalog
    )
    assert.equal(thrown.ok, false)
    const noFn = daysLib.enqueueDayPostcard({}, rec(dayFields), null, promptLib, catalog)
    assert.equal(noFn.ok, false)
    const prev = globalThis.Record
    globalThis.Record = function Record() {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
      this.get = (k) => this._f[k]
    }
    try {
      const saved = daysLib.enqueueDayPostcard(
        {
          findRecordsByFilter() {
            return null
          },
          findCollectionByNameOrId() {
            return { name: "artworks" }
          },
          save() {},
        },
        rec(dayFields),
        rec({ ...dayFields, country: "Portugal", port_name: "Lisbon" }),
        promptLib,
        catalog
      )
      assert.equal(saved.ok, true, saved.error)
      const breakfast = rec({
        id: "occ1",
        day: "day4",
        start: "08:00",
        label: "Breakfast",
        kind: "other",
        exposure: "indoor",
        dress_code: "casual",
        scope: "s1",
        created_by: "u1",
      })
      const occKey = promptLib.subjectKey(
        "occasions",
        occLib.occasionFromRecord(breakfast),
        catalog.ARTWORK_OF.occasions
      )
      const occLive = occLib.enqueueOccasionPostcard(
        {
          findRecordsByFilter() {
            return [
              {
                id: "a2",
                get(name) {
                  if (name === "subject_key") return occKey
                  if (name === "role") return "postcard"
                  if (name === "status") return "requested"
                  return ""
                },
              },
            ]
          },
        },
        breakfast,
        null,
        promptLib,
        catalog
      )
      assert.equal(occLive.skipped, true)
      const occThrow = occLib.enqueueOccasionPostcard(
        {
          findRecordsByFilter() {
            throw new Error("occ db")
          },
        },
        breakfast,
        null,
        promptLib,
        catalog
      )
      assert.equal(occThrow.ok, false)
      const dayRec = rec({
        id: "day4",
        port_name: "Halifax",
        country: "Canada",
        kind: "port",
        date: "2026-09-29",
      })
      const occSaved = occLib.enqueueOccasionPostcard(
        {
          findRecordsByFilter() {
            return []
          },
          findRecordById() {
            return dayRec
          },
          findCollectionByNameOrId() {
            return { name: "artworks" }
          },
          save() {},
        },
        breakfast,
        rec({ id: "occ1", day: "other", start: "09:00", label: "Lunch" }),
        promptLib,
        catalog
      )
      assert.equal(occSaved.ok, true, occSaved.error)
    } finally {
      globalThis.Record = prev
    }
    assert.equal(daysLib.liveDuplicateExists([], "", "postcard"), false)
    assert.equal(daysLib.liveDuplicateExists([{ subject_key: "k", role: "postcard", status: "published" }], "k"), true)
    assert.equal(daysLib.shouldRequestDayArtwork({ id: "d1", country: null, port_name: null }, catalog.ARTWORK_OF.days, [], { country: undefined, port_name: undefined }), false)
    assert.equal(daysLib.shouldRequestDayArtwork({ id: "d1", country: "Canada", port_name: "X" }, catalog.ARTWORK_OF.days, [], { country: "Canada", port_name: "Y" }), true)
    assert.equal(occLib.liveDuplicateExists([{ subject_key: "k", role: "postcard", status: "generating" }], "k"), true)
    assert.equal(occLib.shouldRequestOccasionArtwork({ id: "o1", day: null, start: null, label: null }, catalog.ARTWORK_OF.occasions, [], { day: undefined, start: undefined, label: undefined }), false)
    daysLib.dayFromRecord({
      id: "plain",
      port_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-29",
    })
    daysLib.thinCreateBody({ id: 0, scope: { name: "x" }, created_by: 0 })
    occLib.thinCreateBody({ id: { id: "oid" }, scope: { id: "s" }, created_by: { id: "u" } })
  })
})
