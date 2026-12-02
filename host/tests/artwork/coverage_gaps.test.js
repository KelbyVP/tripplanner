/**
 * Artwork prompt, enqueue, and convert branches the main suites skip.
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
const promptLib = require(join(hooksDir, "assets/artwork_prompt_lib.js"))
const catalog = require(join(hooksDir, "catalog.js"))

// The two per-subject enqueue libraries are gone (invariant I3). These are the
// same engine, asked for one subject each; the assertions below are unchanged.
const daysLib = libFor("days")
const occLib = libFor("occasions")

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
      { date: new Date(Date.UTC(2026, 8, 29)), place_name: { id: "p1" } },
      { facts: ["date", "place_name"], subjectKey: [] }
    )
    assert.equal(dest.date, "2026-09-29")
    assert.equal(dest.place_name, "p1")
    const fromDateTime = promptLib.copySubjectFacts(
      {},
      {
        date: {
          toString() {
            return "2026-09-28 00:00:00.000Z"
          },
        },
      },
      { facts: ["date"], subjectKey: [] }
    )
    assert.equal(fromDateTime.date, "2026-09-28")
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
    const day = daysLib.project
      ? daysLib.project(rec({ id: "d1", place_name: "Halifax", _getThrow: true }))
      : daysLib.enqueue
    assert.ok(day)
    const fromPlain = daysLib.project
      ? daysLib.project({ id: "d2", place_name: "Halifax", country: "Canada" })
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
    daysLib.shouldRequest(null, catalog.ARTWORK_OF.days, [])
    daysLib.shouldRequest({ id: "d1" }, { roles: "postcard" }, [])
    daysLib.liveDuplicateExists([null, { subject_key: "k", role: "postcard", status: "failed" }], "k", "postcard")
    daysLib.thinCreateBody(null)
    daysLib.project(null)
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
    const filled = daysLib.enqueue(
      app,
      rec({
        id: "d1",
        place_name: "Halifax",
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
      const out = daysLib.enqueue(
        app,
        rec({
          id: "d1",
          place_name: "Halifax",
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
      place_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-29",
      scope: "s1",
      created_by: "u1",
    })
    const out = daysLib.enqueue(app, row, row, promptLib, catalog)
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
    const skipped = occLib.enqueue(
      skipApp,
      breakfast,
      breakfast,
      promptLib,
      catalog
    )
    assert.equal(skipped.skipped, true)

    // A reachable day. The occasion artwork key is date/start/label (TDD step
    // 2.7) and `date` rides in on this parent, so the engine will not enqueue
    // without it - see the gone-parent case below.
    const day4 = rec({ id: "day4", date: "2026-09-28", place_name: "Halifax", country: "Canada" })
    const app = {
      findRecordsByFilter() {
        return []
      },
      findRecordById() {
        return day4
      },
      findCollectionByNameOrId() {
        return { name: "artworks" }
      },
      save() {},
    }
    const ok = occLib.enqueue(app, breakfast, null, promptLib, catalog)
    assert.equal(ok.ok, true, ok.error)

    // A gone day is a SKIP now, not an enqueue. `onMissing: "open"` keeps a
    // missing day from being fatal to the prompt facts, but the key cannot be
    // built without it: two events at the same clock with the same label on two
    // different days would come out as one key and share one plate.
    const goneDay = {
      findRecordsByFilter() {
        return []
      },
      findRecordById() {
        throw new Error("no day")
      },
      findCollectionByNameOrId() {
        return { name: "artworks" }
      },
      save() {
        throw new Error("a dateless occasion must never reach save()")
      },
    }
    const dateless = occLib.enqueue(goneDay, breakfast, null, promptLib, catalog)
    assert.equal(dateless.ok, true)
    assert.equal(dateless.skipped, true)

    delete globalThis.Record
    try {
      const missing = occLib.enqueue(app, breakfast, null, promptLib, catalog)
      assert.equal(missing.ok, false)
    } finally {
      globalThis.Record = prev
    }
    assert.equal(typeof promptLib.getUniqueID, "function")
    assert.equal(promptLib.getUniqueID(breakfast), "occ1")
    const thrownGet = occLib.project({
      id: "occ9",
      get() {
        throw new Error("get failed")
      },
    })
    assert.equal(thrownGet.id, "occ9")
    const noId = occLib.thinCreateBody({ id: "o1", scope: { name: "x" }, created_by: { name: "y" } })
    assert.equal(noId.scope, "")
    const fillFail = occLib.enqueue(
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
    occLib.shouldRequest(null, catalog.ARTWORK_OF.occasions, [])
    occLib.shouldRequest({ id: "o1" }, null, [])
    occLib.shouldRequest({ id: "o1" }, { roles: "postcard" }, [])
    occLib.liveDuplicateExists(null, "k", "postcard")
    occLib.liveDuplicateExists([{ subject_key: "k", role: "postcard", status: "failed" }], "k", "postcard")
    occLib.liveDuplicateExists([null, { subject_key: "k", role: "x", status: "published" }], "k")
    occLib.thinCreateBody(null)
    occLib.project(null)
    occLib.enqueue(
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
      place_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-29",
      scope: "s1",
      created_by: "u1",
    }
    const key = promptLib.subjectKey("days", dayFields, catalog.ARTWORK_OF.days)
    const liveSkip = daysLib.enqueue(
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
    const thrown = daysLib.enqueue(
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
    const noFn = daysLib.enqueue({}, rec(dayFields), null, promptLib, catalog)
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
      const saved = daysLib.enqueue(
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
        rec({ ...dayFields, country: "Portugal", place_name: "Lisbon" }),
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
      // The day the occasion hangs off. The occasion artwork key names `date`
      // (TDD step 2.7), which is the day's, so an app that cannot answer
      // findRecordById skips before any live read and would make both cases
      // below pass for the wrong reason.
      const day4 = rec({
        id: "day4",
        place_name: "Halifax",
        country: "Canada",
        date: "2026-09-28",
      })
      const withDay = { findRecordById: () => day4 }
      const occKey = promptLib.subjectKey(
        "occasions",
        occLib.keyedRow({ findRecordById: () => day4 }, breakfast),
        catalog.ARTWORK_OF.occasions
      )
      const occLive = occLib.enqueue(
        {
          ...withDay,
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
      const occThrow = occLib.enqueue(
        {
          ...withDay,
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
        place_name: "Halifax",
        country: "Canada",
        kind: "port",
        date: "2026-09-29",
      })
      const occSaved = occLib.enqueue(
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
    assert.equal(daysLib.shouldRequest({ id: "d1", country: null, place_name: null }, catalog.ARTWORK_OF.days, [], { country: undefined, place_name: undefined }), false)
    assert.equal(daysLib.shouldRequest({ id: "d1", country: "Canada", place_name: "X" }, catalog.ARTWORK_OF.days, [], { country: "Canada", place_name: "Y" }), true)
    assert.equal(occLib.liveDuplicateExists([{ subject_key: "k", role: "postcard", status: "generating" }], "k"), true)
    assert.equal(occLib.shouldRequest({ id: "o1", day: null, start: null, label: null }, catalog.ARTWORK_OF.occasions, [], { day: undefined, start: undefined, label: undefined }), false)
    daysLib.project({
      id: "plain",
      place_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-29",
    })
    daysLib.thinCreateBody({ id: 0, scope: { name: "x" }, created_by: 0 })
    occLib.thinCreateBody({ id: { id: "oid" }, scope: { id: "s" }, created_by: { id: "u" } })
  })
})
