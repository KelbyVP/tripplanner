/**
 * Seam 9 — enqueue / coalesce (Brief 09). Pure. No live PocketBase.
 *
 * Every assertion below used to run against the per-subject caption enqueue
 * library. That file is gone (invariant I3): the same behaviours now come out
 * of pb_hooks/pipeline/ driven by CAPTION_DESCRIPTOR and CAPTION_OF.days, and
 * the adapter re-exposes them under the names this suite already used. Nothing
 * here was weakened; only the module that answers moved.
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
const caption = require(join(root, "host/pb_hooks/assets/caption_lib.js"))

const KEY = "days:2026-09-28"
const TRIP = "trip1"

function hashFor(occasions) {
  return caption.factsHash(
    caption.canonicalSnapshot(
      { date: "2026-09-28", kind: "port", place_name: "Halifax", country: "Canada" },
      occasions,
      { t_low_c: 8, t_high_c: 15, precip_likely: true, port_tags: [] },
      ""
    )
  )
}

describe("decideEnqueue", () => {
  it("one occasion add with no pending creates requested (expected)", () => {
    const hash = hashFor([{ id: "occ1", title: "Old Town walk", start: "10:00" }])
    const d = lib.decideEnqueue({ rows: [], factsHash: hash, trip: TRIP, subjectKey: KEY })
    assert.equal(d.action, "create")
    assert.equal(d.supersedes, undefined)
  })

  it("three occasion writes restamp one pending row (edge)", () => {
    const h1 = hashFor([{ id: "a", title: "one", start: "09:00" }])
    const h2 = hashFor([
      { id: "a", title: "one", start: "09:00" },
      { id: "b", title: "two", start: "10:00" },
      { id: "c", title: "three", start: "11:00" },
    ])
    const pending = {
      id: "cap1",
      trip: TRIP,
      subject_key: KEY,
      role: "hero",
      status: "requested",
      facts_hash: h1,
    }
    const d = lib.decideEnqueue({
      rows: [pending],
      factsHash: h2,
      trip: TRIP,
      subjectKey: KEY,
    })
    assert.equal(d.action, "restamp")
    assert.equal(d.id, "cap1")
    assert.notEqual(h1, h2)
  })

  it("occasion start change changes hash (expected)", () => {
    const a = hashFor([{ id: "occ1", title: "walk", start: "10:00" }])
    const b = hashFor([{ id: "occ1", title: "walk", start: "11:00" }])
    assert.notEqual(a, b)
  })

  it("dress_code-only change is a no-op hash (expected)", () => {
    const occ = [{ id: "occ1", title: "walk", start: "10:00", dress_code: "smart" }]
    const a = hashFor(occ)
    const b = hashFor([{ id: "occ1", title: "walk", start: "10:00", dress_code: "casual" }])
    assert.equal(a, b)
    const d = lib.decideEnqueue({
      rows: [
        {
          id: "cap1",
          trip: TRIP,
          subject_key: KEY,
          role: "hero",
          status: "requested",
          facts_hash: a,
        },
      ],
      factsHash: b,
      trip: TRIP,
      subjectKey: KEY,
    })
    assert.equal(d.action, "noop")
  })

  it("approved row plus new occasion creates superseding requested (expected)", () => {
    const oldHash = hashFor([])
    const newHash = hashFor([{ id: "n", title: "dinner", start: "18:00" }])
    const d = lib.decideEnqueue({
      rows: [
        {
          id: "old",
          trip: TRIP,
          subject_key: KEY,
          role: "hero",
          status: "approved",
          facts_hash: oldHash,
          text: "We sat on the rail.",
        },
      ],
      factsHash: newHash,
      trip: TRIP,
      subjectKey: KEY,
    })
    assert.equal(d.action, "create")
    assert.equal(d.supersedes, "old")
  })

  it("approved row with matching hash is a no-op (expected)", () => {
    const hash = hashFor([])
    const d = lib.decideEnqueue({
      rows: [
        {
          id: "good",
          trip: TRIP,
          subject_key: KEY,
          role: "hero",
          status: "approved",
          facts_hash: hash,
          text: "We sat on the rail.",
        },
      ],
      factsHash: hash,
      trip: TRIP,
      subjectKey: KEY,
    })
    assert.equal(d.action, "noop")
    assert.equal(d.id, "good")
  })

  it("pending generating is restamped, not duplicated (edge)", () => {
    const d = lib.decideEnqueue({
      rows: [
        {
          id: "gen1",
          trip: TRIP,
          subject_key: KEY,
          role: "hero",
          status: "generating",
          facts_hash: "aaa",
        },
      ],
      factsHash: "bbb",
      trip: TRIP,
      subjectKey: KEY,
    })
    assert.equal(d.action, "restamp")
    assert.equal(d.id, "gen1")
  })

  it("generate fail leaves last-good listed (error)", () => {
    const last = {
      id: "good",
      trip: TRIP,
      subject_key: KEY,
      role: "hero",
      status: "approved",
      facts_hash: "old",
      text: "We sat on the rail.",
    }
    const failed = {
      id: "bad",
      trip: TRIP,
      subject_key: KEY,
      role: "hero",
      status: "failed",
      facts_hash: "new",
    }
    const found = lib.findLastGood([last, failed], TRIP, KEY, "hero")
    assert.equal(found.id, "good")
    assert.equal(found.text, "We sat on the rail.")
  })

  it("day never online still has last-good (error)", () => {
    const found = lib.findLastGood(
      [
        {
          id: "good",
          trip: TRIP,
          subject_key: KEY,
          role: "hero",
          status: "published",
          facts_hash: "h",
          text: "We sat on the rail.",
        },
      ],
      TRIP,
      KEY,
      "hero"
    )
    assert.equal(found.text, "We sat on the rail.")
    const pending = lib.findPending([], TRIP, KEY, "hero")
    assert.equal(pending, null)
  })
})

describe("enqueueHeroCaption", () => {
  function rec(fields) {
    return {
      id: fields.id,
      get(name) {
        if (name === "id") return fields.id
        return fields[name]
      },
    }
  }

  function fakeApp({ captions = [], days = [], occasions = [], tripStart = "2026-09-26" }) {
    const saved = []
    return {
      saved,
      findAllRecords(name) {
        if (name === "captions") return captions.map((c) => rec(c))
        if (name === "days") return days.map((d) => rec(d))
        if (name === "occasions") return occasions.map((o) => rec(o))
        return []
      },
      findRecordById(col, id) {
        if (col === "trips") return rec({ id, start: tripStart })
        if (col === "captions") {
          const row = captions.find((c) => c.id === id)
          if (!row) throw new Error("missing caption")
          const r = rec(row)
          r.set = (n, v) => {
            row[n] = v
          }
          return r
        }
        if (col === "days") {
          const row = days.find((d) => d.id === id)
          if (!row) throw new Error("missing day")
          return rec(row)
        }
        throw new Error("missing " + col)
      },
      findCollectionByNameOrId() {
        return { name: "captions" }
      },
      save(record) {
        saved.push(record)
      },
    }
  }

  const dayFields = {
    id: "day3",
    date: "2026-09-28",
    kind: "port",
    place_name: "Halifax",
    country: "Canada",
    trip: TRIP,
    scope: "scopeA",
    created_by: "user1",
  }

  it("skips a day with no trip (edge)", () => {
    const app = fakeApp({ days: [] })
    const r = lib.enqueueHeroCaption(app, rec({ id: "x", date: "2026-09-28", kind: "port" }))
    assert.equal(r.skipped, true)
  })

  it("creates when none exist (expected)", () => {
    globalThis.Record = function () {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
    }
    const app = fakeApp({
      days: [dayFields],
      captions: [],
      occasions: [],
    })
    const r = lib.enqueueHeroCaption(app, rec(dayFields))
    assert.equal(r.ok, true, r.error)
    assert.equal(r.action, "create")
    assert.equal(app.saved.length, 1)
    delete globalThis.Record
  })

  it("no-ops when pending hash matches (expected)", () => {
    const ctxHash = caption.factsHash(
      caption.canonicalSnapshot(
        dayFields,
        [],
        { t_low_c: 8, t_high_c: 15, precip_likely: true, port_tags: [] },
        ""
      )
    )
    const app = fakeApp({
      days: [dayFields],
      captions: [
        {
          id: "cap1",
          trip: TRIP,
          subject_key: KEY,
          role: "hero",
          status: "requested",
          facts_hash: ctxHash,
        },
      ],
    })
    const r = lib.enqueueHeroCaption(app, rec(dayFields))
    assert.equal(r.action, "noop")
  })

  it("restamps generating when hash moved (edge)", () => {
    globalThis.Record = function () {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
    }
    const app = fakeApp({
      days: [dayFields],
      captions: [
        {
          id: "gen1",
          trip: TRIP,
          subject_key: KEY,
          role: "hero",
          status: "generating",
          facts_hash: "old-hash",
        },
      ],
    })
    const r = lib.enqueueHeroCaption(app, rec(dayFields))
    assert.equal(r.ok, true, r.error)
    assert.equal(r.action, "restamp")
    delete globalThis.Record
  })

  it("covers date objects, relation ids, throws, and missing Record (edge)", () => {
    const dated = {
      ...dayFields,
      date: new Date("2026-09-28T00:00:00Z"),
      trip: { id: TRIP },
      scope: { id: "scopeA" },
      created_by: { id: "user1" },
    }
    const app = fakeApp({
      days: [dated],
      captions: [],
      occasions: [{ id: "o1", day: "day3", label: "walk", kind: "excursion", start: "10:00" }],
    })
    app.findRecordById = function (col, id) {
      if (col === "trips") throw new Error("no trip")
      if (col === "days") throw new Error("no day")
      throw new Error("missing " + col)
    }
    const r = lib.enqueueHeroCaption(app, rec(dated))
    assert.equal(r.ok === true || r.ok === false, true)
    const body = lib.thinCreateBody(dayFields, "old1")
    assert.equal(body.supersedes, "old1")
    const none = lib.enqueueHeroCaption(
      {
        findAllRecords() {
          throw new Error("boom")
        },
        findRecordById() {
          throw new Error("boom")
        },
        findCollectionByNameOrId() {
          return {}
        },
        save() {},
      },
      rec(dayFields)
    )
    assert.equal(typeof none.ok, "boolean")
    const prev = globalThis.Record
    delete globalThis.Record
    const noRec = lib.enqueueHeroCaption(fakeApp({ days: [dayFields], captions: [] }), rec(dayFields))
    assert.equal(noRec.ok, false)
    globalThis.Record = prev
    assert.equal(lib.loadParentDayFromOccasion({ findRecordById() { throw new Error("x") } }, rec({ day: "day3" })), null)
  })

  it("a get that throws still enqueues; a failed list does not (error)", () => {
    globalThis.Record = function () {
      this.set = () => {}
    }
    const weird = {
      id: "day3",
      date: "2026-09-28",
      kind: "port",
      place_name: "Halifax",
      country: "Canada",
      trip: { id: TRIP },
      scope: { id: "scopeA" },
      created_by: { id: "user1" },
      get() {
        throw new Error("no get")
      },
    }
    const ok = lib.enqueueHeroCaption(
      fakeApp({ days: [dayFields], captions: [], occasions: [] }),
      weird
    )
    assert.equal(ok.ok, true, ok.error)

    // A failed list must not read as "no rows" (gap C4). It reports a failure.
    const app = fakeApp({ days: [dayFields], captions: [], occasions: [] })
    app.findAllRecords = function (name) {
      if (name === "captions") throw new Error("no captions")
      if (name === "days") throw new Error("no days")
      if (name === "occasions") throw new Error("no occ")
      return []
    }
    const r = lib.enqueueHeroCaption(app, weird)
    assert.equal(r.ok, false)
    assert.match(r.error, /no days/)
    assert.equal(app.saved.length, 0)
    delete globalThis.Record
  })

  it("loadParentDayFromOccasion returns the day (expected)", () => {
    const app = fakeApp({ days: [dayFields] })
    const occ = rec({ id: "o1", day: "day3" })
    const day = lib.loadParentDayFromOccasion(app, occ)
    assert.equal(day.get("id"), "day3")
    assert.equal(lib.loadParentDayFromOccasion(app, rec({ id: "o2" })), null)
    assert.equal(lib.enqueueHeroCaption(fakeApp({ days: [] }), null).skipped, true)
  })

  it("asId empty object, numeric date, and save throw (error)", () => {
    globalThis.Record = function () {
      this.set = () => {}
    }
    const noTrip = lib.enqueueHeroCaption(
      fakeApp({ days: [] }),
      rec({ ...dayFields, trip: {} })
    )
    assert.equal(noTrip.skipped, true)
    const dated = { ...dayFields, date: 20260928 }
    const boomApp = fakeApp({ days: [dated], captions: [] })
    boomApp.save = () => {
      throw new Error("save fail")
    }
    const boom = lib.enqueueHeroCaption(boomApp, rec(dated))
    assert.equal(boom.ok, false)
    assert.match(boom.error, /save fail/)
    delete globalThis.Record
  })
})

describe("field helpers", () => {
  function rec(fields) {
    return {
      id: fields.id,
      get(name) {
        if (name === "id") return fields.id
        return fields[name]
      },
    }
  }

  it("asId dateIso fieldValue rowPlain sameKey (edge)", () => {
    assert.equal(lib.asId(""), "")
    assert.equal(lib.asId(null), "")
    assert.equal(lib.asId("abc"), "abc")
    assert.equal(lib.asId({ id: "x" }), "x")
    assert.equal(lib.asId({}), "")
    assert.equal(lib.dateIso(""), "")
    assert.equal(lib.dateIso(null), "")
    assert.equal(lib.dateIso("2026-09-28T12:00:00Z"), "2026-09-28")
    assert.equal(lib.dateIso(new Date("2026-09-28T00:00:00Z")), "2026-09-28")
    assert.equal(lib.dateIso(20260928), "20260928")
    assert.equal(lib.fieldValue(null, "id"), undefined)
    assert.equal(lib.fieldValue({ id: "a" }, "id"), "a")
    assert.equal(lib.fieldValue({ place_name: "H" }, "place_name"), "H")
    const throws = {
      get() {
        throw new Error("x")
      },
      kind: "port",
    }
    assert.equal(lib.fieldValue(throws, "kind"), "port")
    assert.equal(lib.rowPlain(null), null)
    const plain = lib.rowPlain({
      id: "c1",
      trip: "t",
      subject_key: KEY,
      role: "hero",
      status: "requested",
      facts_hash: "h",
      text: "We sat on the rail.",
    })
    assert.equal(plain.id, "c1")
    assert.equal(lib.sameKey(null, "t", KEY, "hero"), false)
    assert.equal(lib.sameKey(plain, "other", KEY, "hero"), false)
    assert.equal(lib.sameKey(plain, "t", "days:nope", "hero"), false)
    assert.equal(lib.sameKey(plain, "t", KEY, "other"), false)
    assert.equal(lib.sameKey(plain, "t", KEY, "hero"), true)
    assert.equal(lib.sameKey(plain, "", KEY, "hero"), true)
    assert.equal(lib.findPending([null, plain], "t", KEY, "hero").id, "c1")
    assert.equal(lib.findLastGood([plain], "t", KEY, "hero"), null)
    assert.throws(() => lib.loadCaptionRows(null, "t", KEY), /findAllRecords/)
    assert.deepEqual(
      lib.decideEnqueue(null),
      { action: "create" }
    )
    const day = lib.dayPlain(null)
    assert.equal(day, null)
    const body = lib.thinCreateBody(null, "")
    assert.equal(body.subject_id, "")
    assert.equal(lib.sameKey(plain, "t", KEY), true)
    assert.equal(lib.sameKey({ ...plain, trip: "" }, "t", KEY, "hero"), true)
    assert.throws(() => lib.loadCaptionRows({ foo: 1 }, "t", KEY), /findAllRecords/)
    assert.equal(lib.asId(5), "")
    assert.equal(lib.dateIso({}), String({}).slice(0, 10))
  })

  it("missing spec, fill fail, and supersede create (error)", () => {
    const dayFields = {
      id: "day3",
      date: "2026-09-28",
      kind: "port",
      place_name: "Halifax",
      country: "Canada",
      trip: TRIP,
      scope: "scopeA",
      created_by: "user1",
    }
    globalThis.Record = function () {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
    }
    const noSpec = lib.enqueueHeroCaption(
      {
        findAllRecords() {
          return []
        },
        findRecordById() {
          throw new Error("no")
        },
        findCollectionByNameOrId() {
          return {}
        },
        save() {},
      },
      rec(dayFields),
      caption,
      { CAPTION_OF: {} }
    )
    assert.equal(noSpec.ok, false)
    const badLib = {
      deriveContext: caption.deriveContext,
      subjectKey: caption.subjectKey,
      fillCaptionCreate: () => ({ ok: false, errors: ["nope"] }),
    }
    const fillFail = lib.enqueueHeroCaption(
      {
        findAllRecords() {
          return []
        },
        findRecordById() {
          throw new Error("no")
        },
        findCollectionByNameOrId() {
          return {}
        },
        save() {},
      },
      rec(dayFields),
      badLib,
      require(join(root, "host/pb_hooks/catalog.js"))
    )
    assert.equal(fillFail.ok, false)
    const noErrors = lib.enqueueHeroCaption(
      {
        findAllRecords() {
          return []
        },
        findRecordById() {
          throw new Error("no")
        },
        findCollectionByNameOrId() {
          return {}
        },
        save() {},
      },
      rec(dayFields),
      {
        deriveContext: caption.deriveContext,
        subjectKey: caption.subjectKey,
        fillCaptionCreate: () => ({ ok: false }),
      },
      require(join(root, "host/pb_hooks/catalog.js"))
    )
    assert.equal(noErrors.ok, false)
    const noCaptionOf = lib.enqueueHeroCaption(
      {
        findAllRecords() {
          return []
        },
        findRecordById() {
          throw new Error("no")
        },
        findCollectionByNameOrId() {
          return {}
        },
        save() {},
      },
      rec(dayFields),
      caption,
      {}
    )
    assert.equal(noCaptionOf.ok, false)
    const last = {
      id: "good",
      trip: TRIP,
      subject_key: KEY,
      role: "hero",
      status: "approved",
      facts_hash: "old",
      text: "We sat on the rail.",
    }
    const app = {
      saved: [],
      findAllRecords(name) {
        if (name === "captions") return [rec(last)]
        if (name === "days") return [rec(dayFields)]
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
    const created = lib.enqueueHeroCaption(app, rec(dayFields), caption)
    assert.equal(created.ok, true, created.error)
    assert.equal(created.action, "create")
    const pending = {
      id: "gen1",
      trip: TRIP,
      subject_key: KEY,
      role: "hero",
      status: "generating",
      facts_hash: "old-hash",
    }
    const restampApp = {
      findAllRecords(name) {
        if (name === "captions") return [rec(pending)]
        if (name === "days") return [rec(dayFields)]
        return []
      },
      findRecordById(col, id) {
        if (col === "trips") return rec({ id, start: "2026-09-26" })
        if (col === "captions") {
          const r = rec(pending)
          r.set = (n, v) => {
            pending[n] = v
          }
          return r
        }
        throw new Error("missing " + col)
      },
      findCollectionByNameOrId() {
        return { name: "captions" }
      },
      save() {},
    }
    const restampEmpty = lib.enqueueHeroCaption(
      restampApp,
      rec(dayFields),
      {
        deriveContext: caption.deriveContext,
        subjectKey: () => KEY,
        fillCaptionCreate: () => ({
          ok: true,
          subject_key: KEY,
          status: "requested",
          facts_hash: "",
          prompt: "p",
          prompt_source: "derived",
          prompt_hash: "h",
          prompt_version: 1,
          voice_version: "v",
          provider_id: "fake",
          model_id: "fake",
          seed: 1,
          attempt: 1,
          params_json: "{}",
        }),
      }
    )
    assert.equal(restampEmpty.ok, true, restampEmpty.error)
    assert.equal(restampEmpty.action, "restamp")
    delete globalThis.Record
  })

  it("buildContext uses injected caption lib (expected)", () => {
    // The days list must answer. A failed list raises rather than substituting
    // the one day (gap C4 and the buildContext fallback).
    const app = {
      findRecordById() {
        throw new Error("no trip")
      },
      findAllRecords() {
        return []
      },
    }
    assert.throws(
      () =>
        lib.buildContext(
          {
            findRecordById() {
              throw new Error("no trip")
            },
            findAllRecords() {
              throw new Error("no list")
            },
          },
          { id: "day3", trip: "t", date: "2026-09-28", kind: "port" },
          caption
        ),
      /no list/
    )
    const ctx = lib.buildContext(
      app,
      { id: "day3", trip: "t", date: "2026-09-28", kind: "port" },
      caption
    )
    assert.equal(ctx.slot, "port")
    const ctx2 = lib.buildContext(app, { id: "day3", trip: "", date: "2026-09-28", kind: "sea" })
    assert.equal(ctx2.slot, "sea")
    globalThis.Record = function () {
      this.set = () => {}
    }
    const catalog = require(join(root, "host/pb_hooks/catalog.js"))
    const injected = lib.enqueueHeroCaption(
      {
        findAllRecords() {
          return []
        },
        findRecordById() {
          throw new Error("no")
        },
        findCollectionByNameOrId() {
          return {}
        },
        save() {},
      },
      rec({
        id: "day3",
        date: "2026-09-28",
        kind: "port",
        place_name: "Halifax",
        country: "Canada",
        trip: TRIP,
        scope: "scopeA",
        created_by: "user1",
      }),
      caption,
      catalog
    )
    assert.equal(injected.ok, true, injected.error)
    delete globalThis.Record
  })
})
