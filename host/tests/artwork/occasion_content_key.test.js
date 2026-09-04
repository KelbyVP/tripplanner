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
 *   2. The client and the server had never agreed. The client's live path asks
 *      for `occasions:<dayId>/<start>/<label>` (`ArtworkEnsure.cpp`), the server
 *      stored `occasions:<occasion id>`, so an occasion artwork request could
 *      not match its own row. The shipped artwork manifest carries exactly one
 *      entry, `day4-halifax`, and no occasion at all.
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
const promptLib = require(join(root, "host/pb_hooks/artwork_prompt_lib.js"))

const spec = catalog.ARTWORK_OF.occasions

/** A merged occasion row: its own fields plus the parent day's merge. */
function merged(over) {
  return {
    id: "occ1",
    day: "day4",
    date: "2026-09-28",
    port_name: "Halifax",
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
    // An occasion whose day row is gone loses `date`. The key must still be a
    // string rather than a raise, because `onMissing: "open"` on the parent
    // says a missing day is not fatal - but it must not silently collide with
    // another dateless occasion at the same clock and label, which is why the
    // empty segment stays in the key rather than being dropped.
    const row = merged()
    delete row.date
    assert.equal(keyOf(row), "occasions:/10-00/old-town-walk")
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
      days: { hasScope: true, fields: ["port_name", "country", "date", "trip"] },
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
      schema({ days: { hasScope: true, fields: ["port_name", "country"] } }),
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
