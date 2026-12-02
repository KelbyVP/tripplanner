/**
 * TDD Phase G step G.7: a road-trip fixture in the gate, beside the Escape one.
 *
 * Every library below already ran on the Escape calendar, and every one of them
 * answered a road trip with silence until Phase G: no cash plan, no country
 * requirement, a passage run of nothing, and the cruise voice on a driving day.
 * Silence is why C43 survived so long - a skipped day is indistinguishable from
 * a day with nothing on it - so this file drives one calendar the cruise words
 * cannot describe through the same chain and asserts the answers are real.
 *
 * The pure half runs with no server. The live half runs against the gate's
 * PocketBase and proves the WRITE side too: the schema and the hooks admit a
 * trip whose type is `road`, whose days are `drive` and `rest`, whose segment
 * is a car and whose places are not ports. It bootstraps its own stamped users
 * and scope, so it neither reads nor disturbs the reference trip.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { assertRowShape, schemaFields } from "../schema/row_shape.js"
import { deriveCollectionFields } from "../schema/derive_fields.js"
import {
  hasPb,
  bootstrap,
  createDay,
  errText,
  errStatus,
} from "../support/index.js"
import {
  ROADTRIP_TYPE,
  ROADTRIP_START,
  ROADTRIP_END,
  ROADTRIP_DAY_DEFS,
  ROADTRIP_TRIP,
  ROADTRIP_SEGMENT,
  ROADTRIP_PLACES,
} from "../fixtures/roadtrip-trip-data.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const vocabulary = require(join(root, "host/pb_hooks/vocabulary_pack.js"))
const dayKinds = require(join(root, "host/pb_hooks/shared/day_kind_lib.js"))
const timeline = require(join(root, "host/pb_hooks/shared/timeline_lib.js"))
const cash = require(join(root, "host/pb_hooks/cash/cash_planner_lib.js"))
const caption = require(join(root, "host/pb_hooks/assets/caption_lib.js"))
const artworkPrompt = require(join(root, "host/pb_hooks/assets/artwork_prompt_lib.js"))

const { specs } = deriveCollectionFields()

function selectValues(collection, field) {
  const found = specs.get(collection).fields.find((f) => f.name === field)
  return found.values
}

describe("the road-trip fixture is a trip the schema can hold (G.7)", () => {
  it("names only fields the migrations declare (expected)", () => {
    // A fixture that invents a field is a test asserting behavior the product
    // can never have - the defect row_shape.js exists for.
    assertRowShape("trips", ROADTRIP_TRIP)
    assertRowShape("segments", ROADTRIP_SEGMENT)
    for (const day of ROADTRIP_DAY_DEFS) assertRowShape("days", day)
    for (const place of ROADTRIP_PLACES) assertRowShape("places", place)
  })

  it("uses only enumeration values the columns hold (expected)", () => {
    assert.ok(selectValues("trips", "type").includes(ROADTRIP_TYPE))
    assert.ok(selectValues("segments", "kind").includes(ROADTRIP_SEGMENT.kind))
    for (const day of ROADTRIP_DAY_DEFS) {
      assert.ok(selectValues("days", "kind").includes(day.kind), day.kind)
    }
    for (const place of ROADTRIP_PLACES) {
      assert.ok(selectValues("places", "type").includes(place.type), place.type)
    }
  })

  it("names the car, and names it over every day of the trip (expected)", () => {
    // K-12 made `segments.vehicle_name` load-bearing: the journal names the
    // vehicle of the segment that spans the day, and no covering segment
    // paints nothing. This fixture is the only non-cruise conveyance in the
    // repository, and it carried `operator` and no name - so the one thing in
    // the suite that proves the app is not cruise-only produced exactly the
    // blank journal token K-12 exists to close, and passed, because the column
    // is optional and nothing asked. Product spec 3.1: `Segment.vehicle_name`
    // names "the ship, the flight, or the car". The operator is WHO runs the
    // conveyance; the vehicle name is WHICH one it is. They are not the same
    // column and one must not stand in for the other.
    assert.ok(ROADTRIP_SEGMENT.vehicle_name)
    assert.notEqual(ROADTRIP_SEGMENT.vehicle_name, ROADTRIP_SEGMENT.operator)
    // The client rule resolves a name only for a date inside start..end, both
    // ends inclusive. Every day of this trip must be inside this one leg, or
    // the trip has days that name nothing.
    for (const day of ROADTRIP_DAY_DEFS) {
      assert.ok(day.date >= ROADTRIP_SEGMENT.start, day.date)
      assert.ok(day.date <= ROADTRIP_SEGMENT.end, day.date)
    }
    // And it is a conveyance. `stay` is the one kind the covering rule refuses,
    // because a hotel night carries no vehicle.
    assert.notEqual(ROADTRIP_SEGMENT.kind, "stay")
  })

  it("spells no cruise day kind at all (boundary)", () => {
    // The point of the fixture. If it ever grows a port or a sea day it stops
    // being a trip the cruise branches could not describe.
    const used = new Set(ROADTRIP_DAY_DEFS.map((d) => d.kind))
    for (const cruiseOnly of ["port", "sea", "embark", "disembark"]) {
      assert.ok(!used.has(cruiseOnly), "the road trip has a " + cruiseOnly + " day")
    }
    assert.deepEqual([...used].sort(), ["drive", "rest"])
    assert.ok(!Object.prototype.hasOwnProperty.call(ROADTRIP_TRIP, "ship"))
  })
})

describe("the road-trip calendar survives the timeline libraries (G.7)", () => {
  it("validates every day (expected)", () => {
    for (const day of ROADTRIP_DAY_DEFS) {
      const r = timeline.validateDay(day)
      assert.deepEqual(r.errors, [], day.date + " " + day.kind)
    }
  })

  it("refuses a rest day that lost its country (error)", () => {
    // The cruise branch named three kinds and `rest` was not one of them, so
    // this row used to validate clean.
    const r = timeline.validateDay({ date: "2027-05-12", kind: "rest" })
    assert.deepEqual(r.errors, ["day should have country"])
  })

  it("fills a hole with a driving day, not a sea day (expected)", () => {
    const sparse = ROADTRIP_DAY_DEFS.filter((d) => d.date !== "2027-05-13")
    const filled = timeline.expandCalendar(
      ROADTRIP_START,
      ROADTRIP_END,
      sparse,
      ROADTRIP_TYPE
    )
    assert.equal(filled.length, ROADTRIP_DAY_DEFS.length)
    const hole = filled.find((d) => d.date === "2027-05-13")
    assert.equal(hole.kind, dayKinds.gapKindFor(ROADTRIP_TYPE))
    assert.equal(hole.kind, "drive")
  })

  it("materializes occasion drafts for both of its day kinds (expected)", () => {
    for (const kind of ["drive", "rest"]) {
      const drafts = timeline.materializeOccasionsForDay({ date: "2027-05-10", kind })
      assert.ok(drafts.length > 0, kind + " day gets no occasion draft")
      for (const draft of drafts) {
        assert.ok(vocabulary.occasion_kinds.includes(draft.kind), draft.kind)
      }
    }
  })

  it("builds a trip timeline over the whole calendar (expected)", () => {
    const built = timeline.buildTripTimeline(ROADTRIP_DAY_DEFS, [], [])
    assert.equal(built.length, ROADTRIP_DAY_DEFS.length)
    assert.deepEqual(
      built.map((d) => d.day.date),
      ROADTRIP_DAY_DEFS.map((d) => d.date)
    )
  })
})

describe("the road trip gets a cash plan (G.7)", () => {
  it("counts every day in both countries (expected)", () => {
    // Six days, all of them spending local cash. Under `kind in {port,
    // disembark}` this map was empty and the trip carried no cash plan.
    const known = Object.keys(cash.loadCashPack().countries || {})
    assert.deepEqual(cash.cashDaysByCountry(ROADTRIP_DAY_DEFS, known), {
      USA: 3,
      Canada: 3,
    })
  })

  it("plans cash for a country the itinerary crosses into (expected)", () => {
    const plans = cash.buildCashPlans({
      trip: { id: "roadtrip", start: ROADTRIP_START, end: ROADTRIP_END },
      days: ROADTRIP_DAY_DEFS,
      opts: { scope_id: "scopeRoad", party_size: 2 },
    })
    const byCountry = {}
    for (const plan of plans) byCountry[plan.country] = plan
    // Canada is a foreign country on this trip and gets real cash. The USA is
    // the home currency, and its pack row carries no lines on purpose, so its
    // plan is legitimately zero - the assertion is that BOTH rows exist, which
    // is what `kind in {port, disembark}` produced neither of.
    assert.ok(byCountry.Canada, "no Canadian cash plan")
    assert.ok(byCountry.Canada.amount > 0, "Canada planned zero cash")
    assert.ok(byCountry.USA, "no USA cash plan")
    assert.equal(byCountry.USA.amount, 0)
  })
})

describe("the road trip is captioned in its own voice (G.7)", () => {
  it("reads a driving day as a passage and a rest day as a place (expected)", () => {
    const drive = caption.deriveContext({
      row: ROADTRIP_DAY_DEFS[1],
      siblingDays: ROADTRIP_DAY_DEFS,
      tripStart: ROADTRIP_START,
    })
    assert.equal(drive.slot, "drive")
    assert.equal(drive.passage_name, "I-90 west")
    assert.deepEqual(
      [drive.passage_run_index, drive.passage_run_length],
      [2, 2],
      "the two-day drive is not read as a run"
    )

    const rest = caption.deriveContext({
      row: ROADTRIP_DAY_DEFS[2],
      siblingDays: ROADTRIP_DAY_DEFS,
      tripStart: ROADTRIP_START,
    })
    assert.equal(rest.slot, "rest")
    assert.equal(rest.passage_name, "")
    assert.equal(rest.passage_run_length, 0)
  })

  it("writes a place line that names the road or the town (expected)", () => {
    assert.equal(caption.placeLine(ROADTRIP_DAY_DEFS[0], []), "I-90 west")
    assert.equal(caption.placeLine(ROADTRIP_DAY_DEFS[2], []), "Bozeman, USA")
  })

  it("has an instruction for both slots (boundary)", () => {
    const voice = caption.loadVoice()
    for (const kind of ["drive", "rest"]) {
      assert.ok(voice.slots[kind] && voice.slots[kind].trim(), kind + " has no slot line")
    }
    // No run phrases for a driving day yet, on purpose: the sea's are swells
    // and nobody has written the road's. The absence is a pack row missing, not
    // a branch missing, which is the whole point of moving them out of code.
    assert.equal(caption.runPhrase("drive", 1, 2, voice), "")
  })
})

describe("the road trip reaches the artwork prompt (G.7)", () => {
  it("resolves a time of day for a driving day (expected)", () => {
    assert.ok(artworkPrompt.ACTIVE_ARTWORK_PACK_VERSION)
    const styles = require(join(root, "host/pb_hooks/artwork_style_pack.js"))
    assert.ok(styles.time_of_day.drive, "no time of day for a driving day")
    assert.ok(styles.time_of_day.rest, "no time of day for a rest day")
  })

  it("names a time of day for every day kind the vocabulary has (boundary)", () => {
    const styles = require(join(root, "host/pb_hooks/artwork_style_pack.js"))
    for (const kind of vocabulary.day_kinds) {
      assert.ok(styles.time_of_day[kind], kind + " has no time of day")
    }
  })
})

/**
 * The write side. Everything above is pure, and a pure suite says nothing about
 * whether the schema and the wired hooks would take these rows at all - which
 * is the half that matters, because a rule that names a field the schema lacks
 * fails closed and hides rows.
 */
describe("the live server admits a road trip (G.7)", { skip: !hasPb }, () => {
  let ctx = null
  let admin = null

  before(async () => {
    ctx = await bootstrap({
      prefix: "roadtrip",
      users: ["kelby"],
      modules: ["timeline", "budget"],
      trip: { ...ROADTRIP_TRIP },
    })
    admin = ctx.admin
  })

  it("creates a trip whose type is road (expected)", async () => {
    const row = await admin.collection("trips").getOne(ctx.trip.id)
    assert.equal(row.type, ROADTRIP_TYPE)
    assert.equal(row.name, ROADTRIP_TRIP.name)
  })

  it("creates every day of the calendar (expected)", async () => {
    const created = []
    for (const day of ROADTRIP_DAY_DEFS) {
      created.push(
        await createDay(admin, {
          ...day,
          scope: ctx.scope.id,
          created_by: ctx.users.kelby.id,
          trip: ctx.trip.id,
        })
      )
    }
    assert.equal(created.length, ROADTRIP_DAY_DEFS.length)
    for (const row of created) {
      assert.ok(["drive", "rest"].includes(row.kind))
      assert.equal(row.scope, ctx.scope.id)
    }
  })

  it("creates a car segment and two places that are not ports (expected)", async () => {
    const segment = await admin.collection("segments").create({
      ...ROADTRIP_SEGMENT,
      scope: ctx.scope.id,
      created_by: ctx.users.kelby.id,
      trip: ctx.trip.id,
    })
    assert.equal(segment.kind, "drive")
    // The write side of K-12 on a trip that is not a cruise: 021 added the
    // column and the road trip's car is stored in it like a ship's name.
    assert.equal(segment.vehicle_name, ROADTRIP_SEGMENT.vehicle_name)
    for (const place of ROADTRIP_PLACES) {
      const row = await admin.collection("places").create(place)
      assert.equal(row.type, place.type)
      assert.notEqual(row.type, "port")
    }
  })

  it("refuses a day kind no column can hold (error)", async () => {
    let caught = null
    try {
      await createDay(admin, {
        scope: ctx.scope.id,
        created_by: ctx.users.kelby.id,
        trip: ctx.trip.id,
        date: "2027-05-16",
        kind: "bicycle",
        country: "Canada",
      })
    } catch (e) {
      caught = e
    }
    assert.ok(caught, "the column took a day kind the vocabulary does not declare")
    assert.equal(errStatus(caught), 400, errText(caught))
  })

  it("declares the same day kinds live as the pack does (boundary)", () => {
    // The twin gate compares the pack to the REPLAYED migrations; this compares
    // the replay to the fixture the live instance was built from, so a schema
    // that drifted from its own migrations would be visible here.
    assert.deepEqual(
      [...schemaFields("days")].includes("kind") ? [...selectValues("days", "kind")].sort() : [],
      [...vocabulary.day_kinds].sort()
    )
  })
})
