/**
 * No column may be named after a cruise. TDD Phase G steps G.3, G.4 and G.5.
 *
 * `021_trip_generalization.js` renamed four columns and moved a fifth, because a
 * column NAME is a promise about what the column may hold and the model holds no
 * closed list of trip kinds (product-spec.md 3.1, D14). The census behind that
 * migration was taken by hand and it missed one: `memories.ship_time`, declared
 * in `002_collections.js` beside the `published_media.ship_time` that 021 did
 * rename. The client had already moved - `host/MemoriesDescriptor.cpp` lists
 * `/api/collections/memories/records` and reads `segment_time` - so the ship
 * time of every memory read off a live server was the empty string, on a server
 * with 021 applied and on one without. Silent, like every other member of this
 * class: an empty field looks exactly like a memory nobody stamped.
 *
 * A hand census is what missed it, so the replacement is not a longer hand
 * census. This sweeps the field set derived by REPLAYING every migration, so a
 * column added next week is swept the moment its migration lands.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { deriveCollectionFields } from "./derive_fields.js"
import { createDay, createTrip } from "../support/index.js"

const { collections, specs } = deriveCollectionFields()

/**
 * PocketBase 0.39 field types the migration replay can hand to `new Collection`.
 * An unknown type is dropped on save, the collection lands with no fields, and
 * the next error is the rule resolver: `failed to resolve field "scope"`.
 * That is what `022_intown.js` did with `type: "country"`.
 */
const POCKETBASE_FIELD_TYPES = new Set([
  "text",
  "number",
  "bool",
  "date",
  "autodate",
  "select",
  "json",
  "relation",
  "file",
  "email",
  "url",
  "editor",
  "geoPoint",
  "password",
])

/**
 * Exact field names Phase G removed from the schema, each with the step that
 * removed it. Exact names, never substrings: `walks.port_agent` is the shore
 * agent's phone number and `passport_*` is a document, and neither decides
 * anything by its name.
 */
const RETIRED = {
  ship_time: "G.3 - the conveyance's clock is not a ship's clock",
  ship_time_offset_min: "G.3 - same, on days",
  port_name: "G.4 - a place is not a port",
  ship: "G.5 - the vehicle belongs to the segment, as vehicle_name",
}

/**
 * Collections allowed to keep a retired name, each with its reason. A deck plan
 * and a cabin belong to one physical vessel and the column names that vessel;
 * they are not the trip's conveyance, they decide no behavior, and Phase G's
 * list of five columns does not include them. An entry naming a collection that
 * no longer carries the field fails, so the list cannot rot.
 */
const KEEP = {
  "decks.ship": "the deck plan of one vessel, not the trip's conveyance",
  "cabins.ship": "the cabin's vessel, not the trip's conveyance",
}

function offenders() {
  const out = []
  for (const [collection, fields] of collections) {
    for (const name of fields) {
      if (Object.prototype.hasOwnProperty.call(RETIRED, name)) {
        out.push(collection + "." + name)
      }
    }
  }
  return out.sort()
}

describe("no collection carries a retired cruise column name (G.3-G.5)", () => {
  it("finds only the cited keepers (expected)", () => {
    const unlisted = offenders().filter(
      (key) => !Object.prototype.hasOwnProperty.call(KEEP, key)
    )
    assert.deepEqual(
      unlisted,
      [],
      "these columns are named after a cruise; 021_trip_generalization.js " +
        "renamed the rest and a name is a promise about what the column may hold"
    )
  })

  it("keeps no dead keeper (edge)", () => {
    const live = new Set(offenders())
    for (const key of Object.keys(KEEP)) {
      assert.ok(live.has(key), key + " is cited as a keeper but no longer exists")
    }
  })

  it("names a real retirement for every entry (edge)", () => {
    for (const [name, reason] of Object.entries(RETIRED)) {
      assert.ok(reason.length > 10, name + " is retired with no reason given")
    }
  })
})

describe("the columns Phase G moved to are actually there (G.3-G.5)", () => {
  const expected = [
    ["days", "place_name"],
    ["days", "segment_time_offset_min"],
    ["walks", "place_name"],
    ["published_media", "segment_time"],
    ["memories", "segment_time"],
    ["segments", "vehicle_name"],
  ]

  for (const [collection, field] of expected) {
    it(collection + " declares " + field + " (expected)", () => {
      const fields = collections.get(collection)
      assert.ok(fields, "no migration creates a collection named " + collection)
      assert.ok(
        fields.includes(field),
        collection + " has [" + fields.join(", ") + "]"
      )
    })
  }

  it("leaves the trip with no vehicle column of its own (boundary)", () => {
    assert.ok(!collections.get("trips").includes("ship"))
  })
})

/**
 * The sweep above reads the SCHEMA, and a retired column leaves the schema the
 * moment its migration lands. It says nothing about the bodies that write rows,
 * and PocketBase drops an unknown field on a create without a word - so a test
 * that kept writing `ship: "Norwegian Escape"` on a trip went on passing after
 * 021 removed the column, while asserting against data it never stored. That is
 * the same silence this file's header describes, one layer out: `row_shape.js`
 * exists to make it loud, and a suite that builds its body inline never called
 * it.
 *
 * So the check moves to the seam every live suite already goes through. A hand
 * census of write sites is what let `ship` survive; `createTrip` and `createDay`
 * assert the shape themselves, and the next retired column fails by name on the
 * first suite that writes it.
 */
describe("every column type is one PocketBase 0.39 can create", () => {
  it("rejects a type the server drops before rules can see scope (error)", () => {
    const bad = []
    for (const spec of specs.values()) {
      for (const field of spec.fields) {
        if (field.type && !POCKETBASE_FIELD_TYPES.has(field.type)) {
          bad.push(spec.name + "." + field.name + " type " + field.type)
        }
      }
    }
    assert.deepEqual(bad, [])
  })
})

describe("the shared create helpers refuse a body the schema cannot hold", () => {
  /** A pb double: no server, and it records what it was asked to create. */
  function recorder() {
    const seen = []
    return {
      seen,
      collection: (name) => ({
        create: async (body) => {
          seen.push({ name, body })
          return { id: "rec_1", ...body }
        },
      }),
    }
  }

  it("refuses a trip body naming a column Phase G retired (error)", async () => {
    const pb = recorder()
    await assert.rejects(
      () =>
        createTrip(pb, {
          type: "cruise",
          name: "Cash Escape",
          start: "2026-09-26",
          end: "2026-10-12",
          ship: "Norwegian Escape",
        }),
      /row_shape: fixture invents field\(s\) \[ship\] on a 'trips' row/
    )
    assert.equal(pb.seen.length, 0) // it never reached the server
  })

  it("refuses a day body naming a column Phase G retired (error)", async () => {
    const pb = recorder()
    await assert.rejects(
      () => createDay(pb, { date: "2026-09-28", kind: "port", ship_time_offset_min: -180 }),
      /row_shape: fixture invents field\(s\) \[ship_time_offset_min\] on a 'days' row/
    )
    assert.equal(pb.seen.length, 0)
  })

  it("passes a body of real columns straight through (expected)", async () => {
    const pb = recorder()
    const trip = await createTrip(pb, {
      type: "road",
      name: "Two weeks west",
      start: "2027-05-02",
      end: "2027-05-15",
    })
    assert.equal(trip.type, "road")
    assert.equal(pb.seen[0].name, "trips")
    // createDay still defaults the offset the C13 guard requires.
    const day = await createDay(pb, { date: "2026-09-28", kind: "port" })
    assert.equal(day.segment_time_offset_min, -240)
    assert.equal(pb.seen[1].name, "days")
  })
})
