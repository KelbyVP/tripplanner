/**
 * The occasion artwork key is derived from CONTENT, not from a record id.
 * TDD step 2.7, gap C40.
 *
 * WHAT WAS WRONG
 * --------------
 * `ARTWORK_OF.occasions.subjectKey` was `["id"]`, so a rendered occasion plate
 * was filed under `occasions:<pocketbase id>`. Three consequences, all real:
 *
 *   1. Nothing outside the database can name the key. The exporter cannot map a
 *      fixture occasion to its bundle entry, which is why step 2.8 is blocked
 *      behind this one and why `loadFixtureKeys` reads an `occ.artworkKey` the
 *      exporter has never been able to write.
 *   2. The client and the server had never agreed. The client's live path asked
 *      for `occasions:<dayId>/<start>/<label>` (`ArtworkEnsure.cpp`), the server
 *      stored `occasions:<occasion id>`, so an occasion artwork request could
 *      not match its own row. The shipped artwork manifest carries exactly one
 *      entry, `day4-halifax`, and no occasion at all. Moving the server to
 *      `date/start/label` left the client half one token apart rather than
 *      agreed; that half is closed too now, and `ArtworkEnsure::occasionSubjectKey`
 *      takes a `QDate` so a day id cannot be handed to it again.
 *   3. A re-seed changes every record id, so every rendered occasion plate is
 *      orphaned by a re-seed of data that did not change.
 *
 * The key is `date/start/label` now: the parent day's calendar date, the ship
 * clock, and the event's own label. Every one of those is on the fixture as
 * well as on the row, which is what "content-derived" has to mean here.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const catalog = require(join(root, "host/pb_hooks/catalog.js"))
const promptLib = require(join(root, "host/pb_hooks/assets/artwork_prompt_lib.js"))
const load = require(join(root, "host/pb_hooks/pipeline/load.js"))
const enqueue = require(join(root, "host/pb_hooks/pipeline/enqueue.js"))

const spec = catalog.ARTWORK_OF.occasions

/** A merged occasion row: its own fields plus the parent day's merge. */
function merged(over) {
  return {
    id: "occ1",
    day: "day4",
    date: "2026-09-28",
    place_name: "Halifax",
    country: "Canada",
    start: "10:00",
    label: "Old Town walk",
    exposure: "outdoor",
    dress_code: "walking shoes",
    ...(over || {}),
  }
}

function keyOf(row) {
  return promptLib.subjectKey("occasions", row, spec)
}

describe("ARTWORK_OF.occasions.subjectKey", () => {
  it("names date, start and label, and never id (expected)", () => {
    assert.deepEqual(spec.subjectKey, ["date", "start", "label"])
    assert.equal(spec.subjectKey.includes("id"), false)
  })

  it("builds the key from the three content fields (expected)", () => {
    assert.equal(keyOf(merged()), "occasions:2026-09-28/10-00/old-town-walk")
  })

  it("keeps a JSVM DateTime parent date as yyyy-mm-dd so the client key matches (error)", () => {
    // Live days.date is a DateTime object: String(v) is
    // "2026-09-28 00:00:00.000Z", no toISOString, not {id}. mergeParent used
    // to store the object; slugPart then wrote
    // occasions:2026-09-28-00-00-00-000z/... which Today never asks for.
    const dateTime = {
      toString() {
        return "2026-09-28 00:00:00.000Z"
      },
    }
    assert.equal(typeof dateTime.toISOString, "undefined")
    const row = load.mergeParent(
      { id: "occ1", start: "10:00", label: "Old Town walk" },
      { date: dateTime },
      spec.parent.merge
    )
    assert.equal(row.date, "2026-09-28")
    assert.equal(keyOf(row), "occasions:2026-09-28/10-00/old-town-walk")

    const keyed = enqueue.keyedRow(
      {
        findRecordById() {
          return {
            get(name) {
              if (name === "date") return dateTime
              return ""
            },
          }
        },
      },
      {
        id: "occ1",
        get(name) {
          if (name === "id") return "occ1"
          if (name === "day") return "day4"
          if (name === "start") return "10:00"
          if (name === "label") return "Old Town walk"
          return undefined
        },
      },
      spec
    )
    assert.equal(keyed.date, "2026-09-28")
    assert.equal(keyOf(keyed), "occasions:2026-09-28/10-00/old-town-walk")
  })

  it("answers the same key after a re-seed moved every id (expected)", () => {
    // The whole point: a re-seed rewrites record ids and changes no content, so
    // it must not orphan a rendered plate.
    assert.equal(keyOf(merged({ id: "occ99", day: "day99" })), keyOf(merged()))
  })

  it("separates two events at the same time on one day (edge)", () => {
    assert.notEqual(
      keyOf(merged({ label: "Breakfast" })),
      keyOf(merged({ label: "Ashore" }))
    )
  })

  it("separates the same event on two days (edge)", () => {
    assert.notEqual(keyOf(merged()), keyOf(merged({ date: "2026-09-29" })))
  })

  it("separates two sittings of one event on one day (edge)", () => {
    assert.notEqual(keyOf(merged()), keyOf(merged({ start: "18:30" })))
  })

  it("survives a row whose parent day never merged (boundary)", () => {
    // An occasion whose day row is gone loses `date`. The key is still a
    // string rather than a raise, because `onMissing: "open"` on the parent
    // says a missing day is not fatal here, and the empty segment stays in the
    // key rather than being dropped.
    const row = merged()
    delete row.date
    assert.equal(keyOf(row), "occasions:/10-00/old-town-walk")
  })

  it("gives two dateless occasions on two days ONE key (error)", () => {
    // Keeping the empty segment does NOT separate them: it separates a dateless
    // occasion from a dated one, and nothing else. Two occasions on different
    // days, same clock, same label, both with a gone parent, ARE one key. That
    // is why the engine must refuse to enqueue on a key like this rather than
    // rely on the key shape to keep them apart - the case below.
    const a = merged({ id: "occ1", day: "day4" })
    const b = merged({ id: "occ2", day: "day9" })
    delete a.date
    delete b.date
    assert.equal(keyOf(a), keyOf(b))
  })
})

describe("the engine refuses a key whose parent-merged part is missing", () => {
  const enqueue = require(join(root, "host/pb_hooks/pipeline/enqueue.js"))
  const descriptors = require(join(root, "host/pb_hooks/pipeline/descriptors.js"))
  const ARTWORK = descriptors.ARTWORK_DESCRIPTOR

  function ask(row) {
    return enqueue.shouldRequest(ARTWORK, "occasions", row, spec, [], null, promptLib)
  }

  it("requests when every key field is present (expected)", () => {
    assert.equal(ask(merged()), true)
  })

  it("skips an occasion whose parent day never merged (error)", () => {
    // Step 2.7 moved the occasion key off the record id and onto content, and
    // one third of that content - `date` - rides in on a parent the catalog
    // lets fail OPEN. So a dangling `occasions.day` (the state
    // host/tools/orphan-audit.mjs exists to count, and `rel()` in
    // collection_rules.js makes possible by leaving cascadeDelete false) built
    // a key with an empty date segment and filed two different days' events
    // under one plate. A key that cannot name its subject is not a key.
    const row = merged()
    delete row.date
    assert.equal(ask(row), false)
  })

  it("skips on an empty string as well as an absent field (boundary)", () => {
    assert.equal(ask(merged({ date: "" })), false)
  })

  it("still requests for a subject whose spec has no parent (expected)", () => {
    // The gate reads spec.parent.merge, so a subject with `parent: null` -
    // days, for artwork, captions and walks alike - is untouched by it. A sea
    // day with no place_name keeps enqueueing exactly as before.
    const daysSpec = catalog.ARTWORK_OF.days
    assert.equal(daysSpec.parent, null)
    assert.equal(
      enqueue.shouldRequest(
        ARTWORK,
        "days",
        { id: "d1", date: "2026-09-30", place_name: "", country: "" },
        daysSpec,
        [],
        null,
        promptLib
      ),
      true
    )
  })
})

describe("validateArtworkOf accepts a parent-merged key field", () => {
  const pack = require(join(root, "host/pb_hooks/artwork_style_pack.js"))

  function schema(over) {
    return {
      occasions: {
        hasScope: true,
        fields: ["day", "start", "label", "exposure", "dress_code", "kind"],
      },
      days: { hasScope: true, fields: ["place_name", "country", "date", "trip"] },
      ...(over || {}),
    }
  }

  function table(over) {
    return {
      occasions: Object.assign({}, catalog.ARTWORK_OF.occasions, over || {}),
    }
  }

  it("accepts `date`, which the catalog row merges off the parent day (expected)", () => {
    const got = promptLib.validateArtworkOf(table(), schema(), pack)
    assert.deepEqual(got.issues, [])
    assert.equal(got.ok, true)
  })

  it("rejects a key field neither the collection nor the parent holds (error)", () => {
    const got = promptLib.validateArtworkOf(
      table({ subjectKey: ["date", "weather"] }),
      schema(),
      pack
    )
    assert.deepEqual(got.issues, ["unknown subjectKey field weather on occasions"])
  })

  it("rejects a merged field the PARENT collection does not hold (error)", () => {
    // `parent.merge` is a promise about the parent's schema. A key field that
    // rides in on a merge the parent cannot satisfy is the autodate class of
    // defect: it reads empty forever and nothing says so.
    const got = promptLib.validateArtworkOf(
      table({
        subjectKey: ["date"],
        parent: {
          field: "day",
          collection: "days",
          onMissing: "open",
          merge: ["date"],
        },
      }),
      schema({ days: { hasScope: true, fields: ["place_name", "country"] } }),
      pack
    )
    assert.deepEqual(got.issues, ["unknown subjectKey field date on occasions"])
  })

  it("rejects a merged field whose parent collection is not in the schema (boundary)", () => {
    const got = promptLib.validateArtworkOf(table({ subjectKey: ["date"] }), {
      occasions: {
        hasScope: true,
        fields: ["day", "start", "label", "exposure", "dress_code", "kind"],
      },
    }, pack)
    assert.deepEqual(got.issues, ["unknown subjectKey field date on occasions"])
  })

  it("still accepts the literal id for a subject that has no parent (boundary)", () => {
    const got = promptLib.validateArtworkOf(
      table({ subjectKey: ["id"], parent: null }),
      schema(),
      pack
    )
    assert.deepEqual(got.issues, [])
  })
})
