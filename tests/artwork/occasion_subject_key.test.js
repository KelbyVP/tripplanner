/**
 * Phase 2 step 2.7 / C40 — occasion artwork key from content fields.
 *
 * Client formula (ArtworkEnsure::occasionSubjectKey(dayId, start, label)):
 *   occasions: + slug(day) + / + slug(start) + / + slug(label)
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))
const lib = require(join(root, "pb/pb_hooks/artwork_prompt_lib.js"))

const spec = catalog.ARTWORK_OF.occasions

const SAMPLE = {
  id: "occ1",
  day: "day4",
  start: "08:00",
  label: "Breakfast",
  kind: "other",
}

function clientOccasionKey(dayId, start, label) {
  return (
    "occasions:" +
    lib.slugPart(dayId) +
    "/" +
    lib.slugPart(start) +
    "/" +
    lib.slugPart(label)
  )
}

describe("ARTWORK_OF.occasions.subjectKey", () => {
  it("is a content tuple the offline client already holds (expected)", () => {
    assert.deepEqual(spec.subjectKey, ["day", "start", "label"])
    assert.notDeepEqual(spec.subjectKey, ["id"])
    assert.deepEqual(catalog.ARTWORK_OF.days.subjectKey, ["country", "port_name"])
  })
})

describe("occasion subject key", () => {
  it("matches the client formula and is not the record id (expected)", () => {
    const hookKey = lib.subjectKey("occasions", SAMPLE, spec)
    const clientKey = clientOccasionKey(SAMPLE.day, SAMPLE.start, SAMPLE.label)
    assert.equal(clientKey, "occasions:day4/08-00/breakfast")
    assert.equal(hookKey, clientKey)
    assert.notEqual(hookKey, "occasions:" + SAMPLE.id)
    assert.notEqual(hookKey, "occasions:" + lib.getUniqueID(SAMPLE))
  })

  it("two breakfasts on different days stay distinct (expected)", () => {
    const a = { ...SAMPLE, id: "occ1", day: "day4" }
    const b = { ...SAMPLE, id: "occ2", day: "day5" }
    assert.equal(
      lib.subjectKey("occasions", a, spec),
      "occasions:day4/08-00/breakfast"
    )
    assert.equal(
      lib.subjectKey("occasions", b, spec),
      "occasions:day5/08-00/breakfast"
    )
    assert.notEqual(
      lib.subjectKey("occasions", a, spec),
      lib.subjectKey("occasions", b, spec)
    )
  })

  it("same day start and label share one key (edge)", () => {
    const a = { ...SAMPLE, id: "occ-pool-1" }
    const b = { ...SAMPLE, id: "occ-pool-2" }
    assert.notEqual(lib.getUniqueID(a), lib.getUniqueID(b))
    assert.equal(
      lib.subjectKey("occasions", a, spec),
      lib.subjectKey("occasions", b, spec)
    )
  })

  it("unwraps a relation-shaped day id (edge)", () => {
    const row = { ...SAMPLE, day: { id: "day4xyz" } }
    assert.equal(
      lib.subjectKey("occasions", row, spec),
      "occasions:day4xyz/08-00/breakfast"
    )
  })

  it("empty start or label still prefixes the collection (boundary)", () => {
    assert.equal(
      lib.subjectKey("occasions", { day: "day4", start: "", label: "" }, spec),
      "occasions:day4//"
    )
    assert.equal(lib.subjectKey("occasions", null, spec), "occasions://")
    assert.equal(
      lib.subjectKey("occasions", SAMPLE, { subjectKey: ["id"] }),
      "occasions:occ1"
    )
  })
})

describe("rekeyOccasionArtworkRow", () => {
  it("rewrites an id-shaped occasion key from the occasion row (expected)", () => {
    const art = {
      subject_collection: "occasions",
      subject_id: "occ1",
      subject_key: "occasions:occ1",
      role: "postcard",
    }
    const next = lib.rekeyOccasionArtworkRow(art, SAMPLE, spec)
    assert.equal(next.subject_key, "occasions:day4/08-00/breakfast")
    assert.equal(art.subject_key, "occasions:occ1")
  })

  it("leaves a day row and a content key alone (edge)", () => {
    const dayRow = {
      subject_collection: "days",
      subject_id: "day4",
      subject_key: "days:canada/halifax",
    }
    assert.equal(
      lib.rekeyOccasionArtworkRow(dayRow, SAMPLE, spec).subject_key,
      "days:canada/halifax"
    )
    const already = {
      subject_collection: "occasions",
      subject_id: "occ1",
      subject_key: "occasions:day4/08-00/breakfast",
    }
    assert.equal(
      lib.rekeyOccasionArtworkRow(already, SAMPLE, spec).subject_key,
      "occasions:day4/08-00/breakfast"
    )
  })

  it("skips a missing occasion and a taken content key (error)", () => {
    const art = {
      subject_collection: "occasions",
      subject_id: "occ1",
      subject_key: "occasions:occ1",
    }
    assert.equal(
      lib.rekeyOccasionArtworkRow(art, null, spec).subject_key,
      "occasions:occ1"
    )
    const taken = { "occasions:day4/08-00/breakfast": true }
    assert.equal(
      lib.rekeyOccasionArtworkRow(art, SAMPLE, spec, taken).subject_key,
      "occasions:occ1"
    )
  })

  it("null row does not throw (boundary)", () => {
    assert.equal(lib.rekeyOccasionArtworkRow(null, SAMPLE, spec), null)
    assert.equal(lib.isRecordIdOccasionKey("", "occ1"), false)
    assert.equal(lib.isRecordIdOccasionKey("occasions:occ1", "occ1"), true)
    assert.equal(lib.isRecordIdOccasionKey("occasions:occ1", ""), true)
    assert.equal(lib.isRecordIdOccasionKey("occasions:", "occ1"), false)
    assert.equal(lib.isRecordIdOccasionKey("occasions:day4/08-00/breakfast", "occ1"), false)
    assert.equal(lib.isRecordIdOccasionKey("days:canada/halifax", "occ1"), false)
    const sameId = lib.rekeyOccasionArtworkRow(
      { subject_collection: "occasions", subject_id: "occ1", subject_key: "occasions:occ1" },
      SAMPLE,
      { subjectKey: ["id"] }
    )
    assert.equal(sameId.subject_key, "occasions:occ1")
  })
})

describe("rekeyOccasionArtworksOnApp", () => {
  function rec(fields) {
    const data = { ...fields }
    return {
      get(name) {
        return data[name]
      },
      set(name, value) {
        data[name] = value
      },
      id: fields.id,
    }
  }

  it("updates id-shaped occasion rows and saves them (expected)", () => {
    const art = rec({
      id: "art1",
      subject_collection: "occasions",
      subject_id: "occ1",
      subject_key: "occasions:occ1",
    })
    const occ = rec({
      id: "occ1",
      day: "day4",
      start: "08:00",
      label: "Breakfast",
    })
    const saved = []
    const app = {
      findRecordsByFilter() {
        return [art]
      },
      findRecordById(_col, id) {
        if (id === "occ1") return occ
        throw new Error("missing")
      },
      save(row) {
        saved.push(row.get("subject_key"))
      },
    }
    const out = lib.rekeyOccasionArtworksOnApp(app, spec)
    assert.equal(out.ok, true)
    assert.equal(out.updated, 1)
    assert.deepEqual(saved, ["occasions:day4/08-00/breakfast"])
    assert.equal(art.get("subject_key"), "occasions:day4/08-00/breakfast")
  })

  it("falls back to findAllRecords and skips a missing occasion (edge)", () => {
    const art = rec({
      id: "art2",
      subject_collection: "occasions",
      subject_id: "gone",
      subject_key: "occasions:gone",
    })
    const dayArt = rec({
      id: "art-day",
      subject_collection: "days",
      subject_id: "day4",
      subject_key: "days:canada/halifax",
    })
    const app = {
      findAllRecords() {
        return [art, dayArt]
      },
      findRecordById() {
        throw new Error("missing")
      },
      save() {
        throw new Error("must not save")
      },
    }
    const out = lib.rekeyOccasionArtworksOnApp(app, spec)
    assert.equal(out.ok, true)
    assert.equal(out.updated, 0)
    assert.equal(art.get("subject_key"), "occasions:gone")
  })

  it("fails closed when the app cannot list artworks (error)", () => {
    assert.equal(lib.rekeyOccasionArtworksOnApp(null, spec).ok, false)
    const out = lib.rekeyOccasionArtworksOnApp({}, spec)
    assert.equal(out.ok, false)
    assert.match(String(out.error), /list/)
    const filterBoom = {
      findRecordsByFilter() {
        throw new Error("filter down")
      },
    }
    const filterOut = lib.rekeyOccasionArtworksOnApp(filterBoom, spec)
    assert.equal(filterOut.ok, false)
    assert.match(String(filterOut.error), /filter down/)
    const allBoom = {
      findAllRecords() {
        throw new Error("all down")
      },
    }
    const allOut = lib.rekeyOccasionArtworksOnApp(allBoom, spec)
    assert.equal(allOut.ok, false)
    assert.match(String(allOut.error), /all down/)
  })

  it("uses the catalog spec and skips a null list row (edge)", () => {
    const art = rec({
      id: "art3",
      subject_collection: "occasions",
      subject_id: "occ1",
      subject_key: "occasions:occ1",
    })
    const occ = {
      id: "occ1",
      day: { id: "day4" },
      start: "08:00",
      label: "Breakfast",
    }
    const saved = []
    const app = {
      findRecordsByFilter() {
        return [null, art]
      },
      findRecordById() {
        return occ
      },
      save(row) {
        saved.push(row.get("subject_key"))
      },
    }
    const out = lib.rekeyOccasionArtworksOnApp(app)
    assert.equal(out.ok, true)
    assert.equal(out.updated, 1)
    assert.deepEqual(saved, ["occasions:day4/08-00/breakfast"])
    const emptyFilter = {
      findRecordsByFilter() {
        return null
      },
    }
    assert.equal(lib.rekeyOccasionArtworksOnApp(emptyFilter, spec).updated, 0)
    const noLookup = {
      findAllRecords() {
        return [
          rec({
            subject_collection: "occasions",
            subject_id: "occ1",
            subject_key: "occasions:occ1",
          }),
        ]
      },
    }
    assert.equal(lib.rekeyOccasionArtworksOnApp(noLookup, spec).updated, 0)
  })

  it("falls back when the filter throws and get throws (error)", () => {
    const art = {
      get(name) {
        if (name === "subject_key") throw new Error("no")
        if (name === "subject_collection") return "occasions"
        if (name === "subject_id") return "occ1"
        return undefined
      },
      set(name, value) {
        this[name] = value
      },
      subject_key: "occasions:occ1",
    }
    const app = {
      findRecordsByFilter() {
        throw new Error("filter down")
      },
      findAllRecords() {
        return [art]
      },
      findRecordById() {
        return {
          get(name) {
            if (name === "day") return "day4"
            if (name === "start") return "08:00"
            if (name === "label") return "Breakfast"
            if (name === "id") return "occ1"
            return undefined
          },
          id: "occ1",
        }
      },
      save() {},
    }
    const out = lib.rekeyOccasionArtworksOnApp(app, spec)
    assert.equal(out.ok, true)
    assert.equal(out.updated, 1)
    assert.equal(art.subject_key, "occasions:day4/08-00/breakfast")
  })
})
