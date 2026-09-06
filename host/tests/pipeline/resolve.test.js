/**
 * Pure projection, key, and dirty helpers.
 *
 * These carry the behaviour of dayFromRecord / occasionFromRecord / asId /
 * fieldValue / factsChanged, which existed twice, byte for byte. What differs
 * between the two subjects is catalog data, and this file pins that.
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

const resolve = require(join(hooksDir, "pipeline/resolve.js"))
const catalog = require(join(hooksDir, "catalog.js"))

const DAYS = catalog.ARTWORK_OF.days
const OCCASIONS = catalog.ARTWORK_OF.occasions

function rec(fields, opts) {
  return {
    id: fields.id,
    get(name) {
      if (opts && opts.throws) throw new Error("get failed")
      return name === "id" ? fields.id : fields[name]
    },
  }
}

describe("asId and fieldValue", () => {
  it("unwrap a string, a relation object, and nothing (expected)", () => {
    assert.equal(resolve.asId("s1"), "s1")
    assert.equal(resolve.asId({ id: "s1" }), "s1")
    assert.equal(resolve.asId({ name: "nope" }), "")
    assert.equal(resolve.asId(null), "")
    assert.equal(resolve.asId(0), "")
  })

  it("read through get, fall back on a throw, and read a plain object (edge)", () => {
    assert.equal(resolve.fieldValue(null, "x"), undefined)
    assert.equal(resolve.fieldValue({ place_name: "Halifax" }, "place_name"), "Halifax")
    assert.equal(resolve.fieldValue(rec({ id: "d1", place_name: "Halifax" }), "place_name"), "Halifax")
    assert.equal(resolve.fieldValue(rec({ id: "d1" }), "id"), "d1")
    const throwing = { id: "d9", place_name: "Sydney", get() { throw new Error("boom") } }
    assert.equal(resolve.fieldValue(throwing, "place_name"), "Sydney")
    assert.equal(resolve.fieldValue({ get: () => "via get" }, "kind"), "via get")
  })
})

describe("valueOf replaces getUniqueID, for every subject", () => {
  it("unwraps a getter id, a nested id, and a plain id (expected)", () => {
    assert.equal(resolve.valueOf(null, "id"), "")
    assert.equal(resolve.valueOf({}, "id"), "")
    assert.equal(resolve.valueOf({ id: "occ1" }, "id"), "occ1")
    assert.equal(resolve.valueOf({ id: { id: "wrapped" } }, "id"), "wrapped")
    assert.equal(resolve.valueOf({ get: () => ({ id: "nested" }) }, "id"), "nested")
    assert.equal(resolve.valueOf(rec({ id: "plain" }, { throws: true }), "id"), "plain")
  })

  it("is a no-op on any other field name (edge)", () => {
    assert.equal(resolve.valueOf({ country: "Canada" }, "country"), "Canada")
    assert.equal(resolve.valueOf(null, "country"), null)
  })
})

describe("coerceDate", () => {
  it("turns a Date into an ISO day and a relation into an id (expected)", () => {
    assert.equal(resolve.coerceDate(new Date(Date.UTC(2026, 8, 29))), "2026-09-29")
    assert.equal(resolve.coerceDate({ id: "trip9" }), "trip9")
    assert.equal(resolve.coerceDate("2026-09-29"), "2026-09-29")
    assert.equal(resolve.coerceDate(""), "")
    assert.equal(resolve.coerceDate(null), null)
  })

  it("narrows a JSVM DateTime (no toISOString) to a calendar day (error)", () => {
    // PocketBase DateTime Stringer: String(v) is "2026-09-28 00:00:00.000Z",
    // there is no toISOString, and it is not {id}. The old body returned the
    // object; slugPart then wrote the clock into the occasion artwork key.
    const dateTime = {
      toString() {
        return "2026-09-28 00:00:00.000Z"
      },
    }
    assert.equal(typeof dateTime.toISOString, "undefined")
    assert.equal(resolve.coerceDate(dateTime), "2026-09-28")
    assert.equal(resolve.dateIso(dateTime), "2026-09-28")
  })
})

describe("project is spec.project, not a per-subject function", () => {
  it("days projects the day fields the old dayFromRecord did (expected)", () => {
    const row = resolve.project(
      rec({
        id: "day4",
        place_name: "Halifax",
        country: "Canada",
        kind: "port",
        date: "2026-09-29",
        scope: "scope1",
        created_by: "user1",
      }),
      DAYS
    )
    assert.deepEqual(Object.keys(row).sort(), [
      "country",
      "created_by",
      "date",
      "id",
      "kind",
      "place_name",
      "scope",
    ])
    assert.equal(row.id, "day4")
    assert.equal(row.scope, "scope1")
    assert.equal(row.created_by, "user1")
  })

  it("occasions projects the occasion fields the old occasionFromRecord did (expected)", () => {
    const row = resolve.project(
      rec({
        id: "occ1",
        day: { id: "day4xyz" },
        start: "08:00",
        label: "Breakfast",
        kind: "other",
        exposure: "indoor",
        dress_code: "casual",
        scope: { id: "scope1" },
        created_by: { id: "user1" },
      }),
      OCCASIONS
    )
    assert.deepEqual(Object.keys(row).sort(), [
      "created_by",
      "day",
      "dress_code",
      "exposure",
      "id",
      "kind",
      "label",
      "scope",
      "start",
    ])
    assert.equal(row.day, "day4xyz", "a relation-shaped parent flattens to its id")
    assert.equal(row.scope, "scope1")
  })

  it("isoFields narrow a JSVM DateTime so a caption key is yyyy-mm-dd (error)", () => {
    const dateTime = {
      toString() {
        return "2026-09-28 00:00:00.000Z"
      },
    }
    const row = resolve.project(
      rec({
        id: "day4",
        date: dateTime,
        kind: "port",
        place_name: "Halifax",
        country: "Canada",
        trip: "trip1",
      }),
      catalog.CAPTION_OF.days
    )
    assert.equal(row.date, "2026-09-28")
  })

  it("a null record projects null and a spec-less call keeps the base (boundary)", () => {
    assert.equal(resolve.project(null, DAYS), null)
    assert.deepEqual(Object.keys(resolve.project({ id: "d1" }, undefined)).sort(), [
      "created_by",
      "id",
      "kind",
      "scope",
    ])
    assert.deepEqual(Object.keys(resolve.project({ id: "d1" }, { project: ["id", "kind"] })).sort(), [
      "created_by",
      "id",
      "kind",
      "scope",
    ])
  })
})

describe("dirty is a third list, never facts", () => {
  it("days move on country or place_name only (expected)", () => {
    const day = { country: "Canada", place_name: "Halifax", kind: "port", date: "2026-09-29" }
    assert.equal(resolve.dirty(day, null, DAYS.dirtyOn), true, "no previous is dirty")
    assert.equal(resolve.dirty(day, { ...day }, DAYS.dirtyOn), false)
    assert.equal(resolve.dirty(day, { ...day, kind: "sea" }, DAYS.dirtyOn), false)
    assert.equal(resolve.dirty(day, { ...day, date: "2026-10-01" }, DAYS.dirtyOn), false)
    assert.equal(resolve.dirty(day, { ...day, country: "Portugal" }, DAYS.dirtyOn), true)
    assert.equal(resolve.dirty(day, { ...day, place_name: "Lisbon" }, DAYS.dirtyOn), true)
    assert.notDeepEqual(DAYS.dirtyOn, DAYS.facts)
  })

  it("occasions move on day, start, or label only (expected)", () => {
    const occ = { day: "day4", start: "08:00", label: "Breakfast", exposure: "indoor", dress_code: "casual" }
    assert.equal(resolve.dirty(occ, { ...occ }, OCCASIONS.dirtyOn), false)
    assert.equal(resolve.dirty(occ, { ...occ, exposure: "outdoor" }, OCCASIONS.dirtyOn), false)
    assert.equal(resolve.dirty(occ, { ...occ, dress_code: "smart" }, OCCASIONS.dirtyOn), false)
    assert.equal(resolve.dirty(occ, { ...occ, label: "Late breakfast" }, OCCASIONS.dirtyOn), true)
    assert.equal(resolve.dirty(occ, { ...occ, start: "09:00" }, OCCASIONS.dirtyOn), true)
    assert.equal(resolve.dirty(occ, { ...occ, day: "day5" }, OCCASIONS.dirtyOn), true)
    assert.notDeepEqual(OCCASIONS.dirtyOn, OCCASIONS.facts)
  })

  it("null and undefined compare equal, a missing list reads dirty (boundary)", () => {
    assert.equal(
      resolve.dirty({ country: null, place_name: null }, { country: undefined, place_name: undefined }, DAYS.dirtyOn),
      false
    )
    assert.equal(resolve.dirty(null, { country: "" }, DAYS.dirtyOn), false)
    assert.equal(resolve.dirty({ country: "Canada" }, { country: "Canada" }, []), true)
    assert.equal(resolve.dirty({ country: "Canada" }, { country: "Canada" }, undefined), true)
  })
})
