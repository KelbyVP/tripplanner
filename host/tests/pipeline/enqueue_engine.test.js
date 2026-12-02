/**
 * The one derivation engine, parameterised by subject collection.
 *
 * Everything here used to be asserted twice: once against days_artwork_lib.js
 * and once against occasions_artwork_lib.js, which were 179 identical lines out
 * of 221. The four occasions-only pieces (loadDayRow, getUniqueID,
 * enrichOccasionFromDay, contextFromOccasion) are catalog data now, so a
 * second subject is a table row and not a second file (invariant I3).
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
const descriptors = require(join(hooksDir, "pipeline/descriptors.js"))
const catalog = require(join(hooksDir, "catalog.js"))
const promptLib = require(join(hooksDir, "assets/artwork_prompt_lib.js"))

const D = descriptors.ARTWORK_DESCRIPTOR
const DEPS = { promptLib: promptLib, catalog: catalog }

const HALIFAX = {
  id: "day4",
  trip: "trip1",
  place_name: "Halifax",
  country: "Canada",
  kind: "port",
  date: "2026-09-29",
  // WALK_DESCRIPTOR.requiredValues reads this off the projected row; a day
  // nobody goes ashore on carries "" and derives no walk. Neither the artwork
  // nor the caption descriptor projects it.
  all_aboard: "16:30",
  scope: "scope1",
  created_by: "user1",
}

const BREAKFAST = {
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
      return { name: collectionName }
    },
  }
}

function fakeRecordType() {
  return function Record() {
    this._f = {}
    this.set = (k, v) => {
      this._f[k] = v
    }
    this.get = (k) => this._f[k]
  }
}

/**
 * One fake database for both descriptors. findRecordsByFilter is the artwork
 * live read (liveQuery "filter"); findAllRecords is the caption one
 * (liveQuery "all") plus the trip-wide context envelope. Serving both from one
 * fake is the point: runAll drives two asset types off a single subject write.
 */
function appWith(over) {
  const saved = []
  return Object.assign(
    {
      saved: saved,
      findRecordsByFilter() {
        return []
      },
      findAllRecords(name) {
        if (name === "days") return [rec(HALIFAX, "days")]
        if (name === "occasions") return [rec(BREAKFAST, "occasions")]
        return []
      },
      findRecordById(collection, id) {
        if (collection === "days" && id === "day4") return rec(HALIFAX, "days")
        if (collection === "trips") return rec({ id: id, start: "2026-09-26" }, "trips")
        throw new Error("no " + collection + "/" + id)
      },
      findCollectionByNameOrId(name) {
        return { name: name || "artworks" }
      },
      save(r) {
        saved.push(r)
      },
    },
    over || {}
  )
}

function withRecordType(fn) {
  const prev = globalThis.Record
  globalThis.Record = fakeRecordType()
  try {
    return fn()
  } finally {
    globalThis.Record = prev
  }
}

const SUBJECTS = [
  { name: "days", row: HALIFAX },
  { name: "occasions", row: BREAKFAST },
]

describe("buildFacts is catalog data, for every subject", () => {
  it("days carry their own facts and no parent (expected)", () => {
    const merged = engine.buildFacts(appWith(), D, "days", rec(HALIFAX, "days"), DEPS)
    assert.equal(merged.place_name, "Halifax")
    assert.equal(merged.country, "Canada")
    assert.equal(merged.date, "2026-09-29")
    assert.equal(merged.kind, "port")
    assert.equal(merged.id, "day4")
  })

  it("occasions inherit the port, the date, and the trip from the day (expected)", () => {
    const merged = engine.buildFacts(appWith(), D, "occasions", rec(BREAKFAST, "occasions"), DEPS)
    assert.equal(merged.label, "Breakfast")
    assert.equal(merged.exposure, "indoor")
    assert.equal(merged.dress_code, "casual")
    assert.equal(merged.id, "occ1", "the unique id, without a getUniqueID branch")
    assert.equal(merged.start, "08:00", "the context field the spec names")
    assert.equal(merged.place_name, "Halifax", "parent merge, without an enrich branch")
    assert.equal(merged.country, "Canada")
    assert.equal(merged.date, "2026-09-29")
    assert.equal(merged.trip, "trip1")
  })

  it("a Date on the subject reaches the prompt as an ISO day (edge)", () => {
    const merged = engine.buildFacts(
      appWith(),
      D,
      "days",
      rec({ ...HALIFAX, date: new Date(Date.UTC(2026, 8, 29)) }, "days"),
      DEPS
    )
    assert.equal(merged.date, "2026-09-29")
    assert.equal(promptLib.contextFromSubject(merged, catalog.ARTWORK_OF.days).season, "early autumn light")
  })

  it("a missing parent still builds facts, without the port (error)", () => {
    const merged = engine.buildFacts(
      appWith({
        findRecordById() {
          throw new Error("no day")
        },
      }),
      D,
      "occasions",
      rec(BREAKFAST, "occasions"),
      DEPS
    )
    assert.equal(merged.label, "Breakfast")
    assert.equal(merged.place_name, undefined)
  })

  it("merges into the base and no-ops without a record or a spec (boundary)", () => {
    const base = { subject_collection: "days", role: "postcard" }
    const same = engine.buildFacts(appWith(), D, "days", rec(HALIFAX, "days"), DEPS, base)
    assert.equal(same, base)
    assert.equal(same.role, "postcard")
    assert.deepEqual(engine.buildFacts(appWith(), D, "days", null, DEPS), {})
    assert.deepEqual(engine.buildFacts(appWith(), D, "places", rec(HALIFAX, "places"), DEPS), {})
    const noDeps = engine.buildFacts(appWith(), D, "days", rec(HALIFAX, "days"), null)
    assert.equal(noDeps.place_name, "Halifax")
  })
})

describe("the context builder comes from the spec, not the collection name", () => {
  it("days read the kind table, occasions read the start time (expected)", () => {
    const dayCtx = promptLib.contextFromSubject(
      engine.buildFacts(appWith(), D, "days", rec(HALIFAX, "days"), DEPS),
      catalog.ARTWORK_OF.days
    )
    assert.equal(dayCtx.timeOfDay, "morning", "kind=port")
    assert.equal(dayCtx.place, undefined, "days do not carry a place phrase")
    assert.equal(dayCtx.composition, undefined)

    const occCtx = promptLib.contextFromSubject(
      engine.buildFacts(appWith(), D, "occasions", rec({ ...BREAKFAST, start: "19:00" }, "occasions"), DEPS),
      catalog.ARTWORK_OF.occasions
    )
    assert.equal(occCtx.timeOfDay, "evening", "start=19:00, not the kind table")
    assert.equal(occCtx.place, "set in Halifax on 2026-09-29")
    assert.match(occCtx.composition, /that event filling the frame/)
  })
})

describe("enqueue, for every subject", () => {
  for (const s of SUBJECTS) {
    it(s.name + " enqueues one thin asset and stamps every descriptor field (expected)", () => {
      withRecordType(() => {
        const app = appWith()
        const out = engine.enqueue(app, D, s.name, rec(s.row, s.name), null, DEPS)
        assert.equal(out.ok, true, out.error)
        assert.equal(out.skipped, false)
        assert.equal(out.action, "create")
        assert.equal(app.saved.length, 1)
        const written = app.saved[0]
        for (const field of D.stampFields) {
          assert.notEqual(written.get(field), undefined, field + " was not stamped")
        }
        assert.equal(written.get("subject_collection"), s.name)
        assert.equal(written.get("subject_id"), s.row.id)
        assert.equal(written.get("role"), "postcard")
        assert.equal(written.get("scope"), "scope1")
        assert.equal(written.get("created_by"), "user1")
        assert.equal(written.get("status"), "requested")
        // The engine keys off the MERGED row, not the raw one: since TDD
        // step 2.7 the occasion key names `date`, which arrives on the parent
        // merge. Building the expectation from s.row alone would compare the
        // engine against a key nothing produces.
        assert.equal(
          written.get("subject_key"),
          promptLib.subjectKey(
            s.name,
            engine.buildFacts(appWith(), D, s.name, rec(s.row, s.name), DEPS),
            catalog.ARTWORK_OF[s.name]
          )
        )
      })
    })

    it(s.name + " skips when nothing on dirtyOn moved (expected)", () => {
      const record = rec(s.row, s.name)
      const out = engine.enqueue(appWith(), D, s.name, record, record, DEPS)
      assert.equal(out.ok, true)
      assert.equal(out.skipped, true)
      assert.equal(out.action, "noop")
    })

    it(s.name + " looks a live row up under the key it stamps (error)", () => {
      // These were two different strings for occasions and nothing said so.
      // Step 2.7 put `date` in the occasion key; `resolve.project` lifts only
      // spec.project off the subject's own record, and the parent merge that
      // carries `date` happened later, inside buildFacts. So the row was
      // STAMPED `occasions:2026-09-28/08-00/breakfast` and LOOKED UP under
      // `occasions:/08-00/breakfast` - a key nothing is stored under. The live
      // read found nothing, coalesce never saw the existing row, and
      // skip-if-live suppressed nothing for occasions.
      const stamped = promptLib.subjectKey(
        s.name,
        engine.buildFacts(appWith(), D, s.name, rec(s.row, s.name), DEPS),
        catalog.ARTWORK_OF[s.name]
      )
      const lookedUp = promptLib.subjectKey(
        s.name,
        engine.keyedRow(appWith(), rec(s.row, s.name), catalog.ARTWORK_OF[s.name]),
        catalog.ARTWORK_OF[s.name]
      )
      assert.equal(lookedUp, stamped)
    })

    it(s.name + " skips on a live row and never on a terminal one (edge)", () => {
      withRecordType(() => {
        // Keyed off the merged row, which is what the engine stores. Built
        // from the raw row this asserted a skip on a key the engine had
        // stopped using.
        const key = promptLib.subjectKey(
          s.name,
          engine.buildFacts(appWith(), D, s.name, rec(s.row, s.name), DEPS),
          catalog.ARTWORK_OF[s.name]
        )
        const liveApp = appWith({
          findRecordsByFilter() {
            return [
              {
                id: "art1",
                get(name) {
                  if (name === "subject_key") return key
                  if (name === "role") return "postcard"
                  if (name === "status") return "approved"
                  return ""
                },
              },
            ]
          },
        })
        const skipped = engine.enqueue(liveApp, D, s.name, rec(s.row, s.name), null, DEPS)
        assert.equal(skipped.skipped, true)
        assert.equal(liveApp.saved.length, 0)

        const deadApp = appWith({
          findRecordsByFilter() {
            return [
              {
                id: "art1",
                get(name) {
                  if (name === "subject_key") return key
                  if (name === "role") return "postcard"
                  if (name === "status") return "superseded"
                  return ""
                },
              },
            ]
          },
        })
        const created = engine.enqueue(deadApp, D, s.name, rec(s.row, s.name), null, DEPS)
        assert.equal(created.ok, true, created.error)
        assert.equal(deadApp.saved.length, 1)
      })
    })
  }

  it("an unknown subject collection is reported, not silently skipped (error)", () => {
    // runAll only ever asks for a subject the catalog names, so reaching here
    // means a caller believes in a table row that is not there. I5: name it.
    const out = engine.enqueue(appWith(), D, "places", rec(HALIFAX, "places"), null, DEPS)
    assert.equal(out.ok, false)
    assert.match(out.error, /ARTWORK_OF\.places is missing/)
  })

  it("a fill failure and a missing Record constructor are reported (error)", () => {
    const badStyle = { ARTWORK_OF: { days: { ...catalog.ARTWORK_OF.days, style: "oil-paint" } } }
    const fill = engine.enqueue(appWith(), D, "days", rec(HALIFAX, "days"), null, {
      promptLib: promptLib,
      catalog: badStyle,
    })
    assert.equal(fill.ok, false)
    assert.ok(fill.error.length > 0)

    const prev = globalThis.Record
    delete globalThis.Record
    try {
      const out = engine.enqueue(appWith(), D, "days", rec(HALIFAX, "days"), null, DEPS)
      assert.equal(out.ok, false)
      assert.match(out.error, /Record constructor/)
    } finally {
      globalThis.Record = prev
    }
  })

  it("an unknown coalesce policy is reported rather than guessed (error)", () => {
    // Both shipped policies are implemented, and they are opposites. A third
    // one must never fall through to either default: skip-if-live would drop a
    // needed refresh, restamp-and-supersede would duplicate a postcard.
    const bogus = { ...D, coalescePolicy: "whatever" }
    const app = appWith()
    const out = engine.enqueue(app, bogus, "days", rec(HALIFAX, "days"), null, DEPS)
    assert.equal(out.ok, false)
    assert.match(out.error, /unknown coalescePolicy whatever/)
    assert.equal(app.saved.length, 0)
  })

  it("falls back to the descriptor's own modules when deps are omitted (edge)", () => {
    withRecordType(() => {
      const app = appWith()
      const out = engine.enqueue(app, D, "days", rec(HALIFAX, "days"), null, undefined)
      assert.equal(out.ok, true, out.error)
      assert.equal(app.saved.length, 1)
    })
  })
})

describe("runAll dispatches by the record's own collection", () => {
  it("reads the collection from the record, however it is exposed (expected)", () => {
    assert.equal(engine.subjectCollectionOf(rec(HALIFAX, "days")), "days")
    assert.equal(engine.subjectCollectionOf({ collectionName: "occasions" }), "occasions")
    assert.equal(engine.subjectCollectionOf(null), "")
    assert.equal(engine.subjectCollectionOf({}), "")
    assert.equal(engine.subjectCollectionOf({ collection: () => null }), "")
    assert.equal(
      engine.subjectCollectionOf({
        collection() {
          throw new Error("detached")
        },
      }),
      ""
    )
  })

  for (const s of SUBJECTS) {
    it("runs every descriptor that names " + s.name + ", off one write (expected)", () => {
      withRecordType(() => {
        const app = appWith()
        const out = engine.runAll(app, rec(s.row, s.name), null, null)
        // A days write derives a postcard, a hero caption and a walk. An
        // occasion write derives its own postcard and dirties its parent day's
        // caption (Brief 09 K27) - and that second target is a catalog row
        // (CAPTION_OF.days.dirtySignals), not a third hook file. WALK_OF names
        // only `days`, and names no dirty signal, so an occasion write reaches
        // two targets where a day write reaches three.
        const expected = s.name === "days" ? ["ashore", "hero", "postcard"] : ["hero", "postcard"]
        assert.equal(out.length, expected.length)
        for (const r of out) assert.equal(r.ok, true, r.error)
        assert.equal(app.saved.length, expected.length)
        const roles = app.saved.map((r) => r.get("role")).sort()
        assert.deepEqual(roles, expected)
        // Both rows point at the subject each asset type is keyed on: the
        // postcard at the written row, the caption always at a day.
        const caption = app.saved.find((r) => r.get("role") === "hero")
        assert.equal(caption.get("subject_collection"), "days")
        assert.equal(caption.get("subject_id"), "day4")
        assert.equal(caption.get("subject_key"), "days:2026-09-29")
        const postcard = app.saved.find((r) => r.get("role") === "postcard")
        assert.equal(postcard.get("subject_collection"), s.name)
        assert.equal(postcard.get("subject_id"), s.row.id)
      })
    })
  }

  it("a delete derives nothing of its own but still dirties its signal (K27)", () => {
    withRecordType(() => {
      // A deleted day has no caption to derive.
      const gone = appWith()
      assert.deepEqual(engine.runAll(gone, rec(HALIFAX, "days"), null, null, "delete"), [])
      assert.equal(gone.saved.length, 0)
      // A deleted occasion is not a subject either - but it is a dirty signal,
      // so its parent day's caption still refreshes.
      const app = appWith()
      const out = engine.runAll(app, rec(BREAKFAST, "occasions"), null, null, "delete")
      assert.equal(out.length, 1)
      assert.equal(out[0].ok, true, out[0].error)
      assert.equal(app.saved.length, 1)
      assert.equal(app.saved[0].get("role"), "hero")
      assert.equal(app.saved[0].get("subject_id"), "day4")
    })
  })

  it("skips a collection no descriptor names, and a record with no collection (boundary)", () => {
    const app = appWith()
    assert.deepEqual(engine.runAll(app, rec({ id: "t1" }, "tasks"), null, null), [])
    assert.deepEqual(engine.runAll(app, { id: "x" }, null, null), [])
    assert.equal(app.saved.length, 0)
  })

  it("hands a failure to the log with the subject in the tag (error)", () => {
    withRecordType(() => {
      const lines = []
      // Only the artwork live read is broken. The caption descriptor reads
      // through findAllRecords, so one asset type failing must not take the
      // other down with it - the tag says which one failed.
      const app = appWith({
        findRecordsByFilter() {
          throw new Error("database unavailable")
        },
      })
      const out = engine.runAll(app, rec(BREAKFAST, "occasions"), null, (line) => lines.push(line))
      assert.deepEqual(out.map((r) => r.ok), [false, true])
      assert.deepEqual(lines, [
        "occasions artwork: enqueue failed: Error: database unavailable",
      ])
      assert.equal(app.saved.length, 1)
      assert.equal(app.saved[0].get("role"), "hero")

      const dayLines = []
      // Artwork alone reads through findRecordsByFilter; the caption and the
      // walk both read through findAllRecords, so two of the three still run.
      assert.deepEqual(
        engine
          .runAll(app, rec(HALIFAX, "days"), null, (line) => dayLines.push(line))
          .map((r) => r.ok),
        [false, true, true]
      )
      assert.deepEqual(dayLines, ["days artwork: enqueue failed: Error: database unavailable"])
    })
  })

  it("a failure with no log function is still reported to the caller (edge)", () => {
    const app = appWith({
      findRecordsByFilter() {
        throw new Error("database unavailable")
      },
    })
    const out = engine.runAll(app, rec(HALIFAX, "days"), null, null)
    assert.equal(out[0].ok, false)
  })
})

describe("thinCreateBody and specAllowsRole", () => {
  it("flatten relation ids and refuse a role the catalog does not list (edge)", () => {
    assert.deepEqual(
      engine.thinCreateBody(D, "days", { id: "d1", scope: { id: "s1" }, created_by: { id: "u1" } }),
      {
        subject_collection: "days",
        subject_id: "d1",
        role: "postcard",
        scope: "s1",
        created_by: "u1",
      }
    )
    assert.equal(engine.thinCreateBody(D, "days", null).subject_id, "")
    assert.equal(engine.thinCreateBody(D, "days", { scope: { name: "x" } }).scope, "")
    assert.equal(engine.specAllowsRole(catalog.ARTWORK_OF.days, "postcard"), true)
    assert.equal(engine.specAllowsRole(catalog.ARTWORK_OF.days, "hero"), false)
    assert.equal(engine.specAllowsRole(null, "postcard"), false)
    assert.equal(engine.specAllowsRole({ roles: "postcard" }, "postcard"), false)
    assert.equal(engine.specFor(D, "days", catalog), catalog.ARTWORK_OF.days)
    assert.equal(engine.specFor(D, "days", {}), undefined)
    assert.equal(engine.specFor(D, "days", null), undefined)
  })
})
