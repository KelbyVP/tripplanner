/**
 * G.7 Then-cell: whole Plane-7 suite against a road-trip fixture.
 * First red is ERR_MODULE_NOT_FOUND for tests/fixtures/road-trip-data.js.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { existsSync, readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { DAY_DEFS } from "../fixtures/reference-trip-data.js"
import {
  ROAD_START,
  ROAD_END,
  ROAD_TRIP,
  ROAD_SEGMENTS,
  ROAD_PLACES,
  ROAD_DAY_DEFS,
} from "../fixtures/road-trip-data.js"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const requireCjs = createRequire(import.meta.url)
const timeline = requireCjs(join(root, "pb/pb_hooks/timeline_lib.js"))
const cash = requireCjs(join(root, "pb/pb_hooks/cash_planner_lib.js"))
const caption = requireCjs(join(root, "pb/pb_hooks/caption_lib.js"))
const artwork = requireCjs(join(root, "pb/pb_hooks/artwork_prompt_lib.js"))
const climate = requireCjs(join(root, "pb/pb_hooks/packing_climate.js"))
const factsTwin = requireCjs(join(root, "pb/pb_hooks/caption_facts_pack.js"))
const climateTwin = requireCjs(join(root, "pb/pb_hooks/packing_climate_pack.js"))
const entry = requireCjs(join(root, "pb/pb_hooks/entry_rules_lib.js"))
const vehicleName = requireCjs(join(root, "pb/pb_hooks/vehicle_name_lib.js"))

const FIXTURE_PATH = join(root, "tests/fixtures/road-trip-data.js")
const FORBIDDEN_DAY_KINDS = new Set(["port", "sea", "embark", "disembark"])

const travelersUS = [
  {
    id: "travKelby",
    user: "userKelby",
    scope_id: "scopeKelby",
    nationality: "US",
  },
  {
    id: "travJill",
    user: "userJill",
    scope_id: "scopeJill",
    nationality: "US",
  },
]

const docsUS = [
  {
    id: "passKelby",
    kind: "passport",
    traveler_id: "travKelby",
    scope_id: "scopeKelby",
    expires_on: "2030-01-01",
    issued_on: "2020-01-01",
  },
  {
    id: "passJill",
    kind: "passport",
    traveler_id: "travJill",
    scope_id: "scopeJill",
    expires_on: "2030-01-01",
    issued_on: "2020-01-01",
  },
]

function collectionBlock(src, name) {
  const token = `define(app, users, scopes, "${name}"`
  const start = src.indexOf(token)
  if (start < 0) return ""
  const next = src.indexOf("define(app, users, scopes,", start + token.length)
  return src.slice(start, next < 0 ? src.length : next)
}

function driveDays() {
  return ROAD_DAY_DEFS.filter((d) => d.kind === "drive")
}

function hotelDays() {
  return ROAD_DAY_DEFS.filter((d) => d.kind === "hotel")
}

describe("road trip fixture", () => {
  it("road-trip fixture exists under tests/fixtures", () => {
    assert.equal(existsSync(FIXTURE_PATH), true)
    assert.equal(ROAD_DAY_DEFS.length, 5)
  })

  it("road trip has no ship, no port, drive and hotel days, one country", () => {
    assert.equal(Object.prototype.hasOwnProperty.call(ROAD_TRIP, "ship"), false)
    assert.equal(ROAD_TRIP.type, "road")
    const kinds = [...new Set(ROAD_DAY_DEFS.map((d) => d.kind))].sort()
    assert.deepEqual(kinds, ["drive", "hotel"])
    for (const d of ROAD_DAY_DEFS) {
      assert.equal(FORBIDDEN_DAY_KINDS.has(d.kind), false, d.date + " " + d.kind)
    }
    const countries = [...new Set(ROAD_DAY_DEFS.map((d) => d.country))].sort()
    assert.deepEqual(countries, ["Canada"])
    assert.equal(
      ROAD_SEGMENTS.some((s) => s.kind === "sail"),
      false
    )
    assert.equal(ROAD_SEGMENTS[0].vehicle_name, "Family car")
  })

  it("road trip places are city not port", () => {
    assert.ok(ROAD_PLACES.length >= 1)
    for (const p of ROAD_PLACES) {
      assert.equal(p.type, "city")
      assert.notEqual(p.type, "port")
    }
  })

  it("road trip calendar is contiguous and expandCalendar invents no sea days", () => {
    const expanded = timeline.expandCalendar(ROAD_START, ROAD_END, ROAD_DAY_DEFS)
    assert.equal(expanded.length, 5)
    for (const d of expanded) {
      assert.ok(d.kind === "drive" || d.kind === "hotel", d.date + " " + d.kind)
      assert.notEqual(d.kind, "sea")
    }
  })

  it("every road day validates against the shipped day_kinds pack", () => {
    for (const day of ROAD_DAY_DEFS) {
      const v = timeline.validateDay(day)
      assert.equal(v.ok, true, (v.errors || []).join("; "))
    }
  })

  it("drive days produce Travel drafts; hotel days produce Local day drafts", () => {
    const driveKind = timeline.defaultOccasionsForDayKind("drive")
    assert.ok(driveKind.length >= 1)
    assert.equal(driveKind[0].template_id, "drive.transit")
    assert.equal(driveKind[0].label, "Travel")
    const hotelKind = timeline.defaultOccasionsForDayKind("hotel")
    assert.ok(hotelKind.length >= 1)
    assert.equal(hotelKind[0].template_id, "hotel.other")
    assert.equal(hotelKind[0].label, "Local day")
    const driveDay = driveDays()[0]
    const hotelDay = hotelDays()[0]
    const driveMat = timeline.materializeOccasionsForDay(driveDay)
    assert.ok(driveMat.length >= 1)
    assert.equal(driveMat[0].template_id, "drive.transit")
    assert.equal(driveMat[0].label, "Travel")
    const hotelMat = timeline.materializeOccasionsForDay(hotelDay)
    assert.ok(hotelMat.length >= 1)
    assert.equal(hotelMat[0].template_id, "hotel.other")
    assert.equal(hotelMat[0].label, "Local day")
  })

  it("cash counts hotel days in Canada and omits drive days", () => {
    const map = cash.portDaysByCountry(ROAD_DAY_DEFS)
    assert.equal(map.Canada, 3)
    const driveOnly = cash.portDaysByCountry(driveDays())
    assert.equal(driveOnly.Canada, undefined)
  })

  it("buildCashPlans produces a Canada plan from hotel days", () => {
    const plans = cash.buildCashPlans({
      trip: ROAD_TRIP,
      days: ROAD_DAY_DEFS,
      opts: { scope_id: "scopeA", party_size: 2 },
    })
    const canada = plans.filter((p) => p.country === "Canada")
    assert.equal(canada.length, 1)
    assert.ok(canada[0].amount > 0)
  })

  it("caption slotOf returns drive and hotel ids", () => {
    assert.equal(caption.slotOf("drive"), "drive")
    assert.equal(caption.slotOf("hotel"), "hotel")
  })

  it("deriveContext yields drive and hotel slots without a facts-pack date row", () => {
    const hotelDay = hotelDays().find((d) => d.date === "2027-07-02") || hotelDays()[0]
    const driveDay = driveDays()[0]
    const hotelCtx = caption.deriveContext({ row: hotelDay })
    assert.equal(hotelCtx.slot, "hotel")
    assert.equal(String(hotelCtx.facts_hash || "").length, 64)
    const driveCtx = caption.deriveContext({ row: driveDay })
    assert.equal(driveCtx.slot, "drive")
    assert.equal(String(driveCtx.facts_hash || "").length, 64)
    assert.equal(factsTwin.by_date && factsTwin.by_date["2027-07-02"], undefined)
  })

  it("artwork timeOfDay is morning for drive and hotel", () => {
    assert.equal(
      artwork.contextFromSubject({ kind: "drive", date: "2027-07-01" }).timeOfDay,
      "morning"
    )
    assert.equal(
      artwork.contextFromSubject({ kind: "hotel", date: "2027-07-02" }).timeOfDay,
      "morning"
    )
  })

  it("climate resolves every road day to default_band without a by_kind row", () => {
    assert.equal(climateTwin.by_kind && climateTwin.by_kind.drive, undefined)
    assert.equal(climateTwin.by_kind && climateTwin.by_kind.hotel, undefined)
    for (const day of ROAD_DAY_DEFS) {
      const band = climate.resolveClimateForDay(day, climateTwin)
      assert.deepEqual(band, climateTwin.default_band)
    }
  })

  it("entry resolveRegimeVisits finds one Canada visit", () => {
    const pack = entry.loadPack()
    const visits = entry.resolveRegimeVisits(ROAD_DAY_DEFS, pack)
    assert.equal(visits.length, 1)
    assert.equal(visits[0].regimeId, "canada")
    assert.equal(visits[0].firstEntryDate, "2027-07-01")
    assert.equal(visits[0].lastExitDate, "2027-07-05")
    assert.equal(
      visits.some((v) => v.regimeId === "schengen" || v.regimeId === "gibraltar"),
      false
    )
  })

  it("entry buildEntryPrompts produces prompts for a US party", () => {
    const pack = entry.loadPack()
    const prompts = entry.buildEntryPrompts(
      ROAD_TRIP,
      ROAD_DAY_DEFS,
      travelersUS,
      docsUS,
      pack
    )
    assert.ok(prompts.length >= 1)
  })

  it("vehicle_name recipientsForTrip accepts the single drive segment", () => {
    const out = vehicleName.recipientsForTrip(ROAD_SEGMENTS, ROAD_TRIP.id)
    assert.equal(out.ok, true)
    assert.equal(out.recipients.length, 1)
    assert.equal(out.recipients[0].kind, "drive")
  })

  it("hotel without country is invalid; drive without country is ok", () => {
    const hotel = timeline.validateDay({ date: "2027-07-02", kind: "hotel" })
    assert.equal(hotel.ok, false)
    assert.match((hotel.errors || []).join("; "), /country required/)
    const drive = timeline.validateDay({ date: "2027-07-01", kind: "drive" })
    assert.equal(drive.ok, true)
  })

  it("Escape DAY_DEFS still exists and still contains port days", () => {
    assert.equal(DAY_DEFS.length, 17)
    assert.ok(DAY_DEFS.some((d) => d.kind === "port"))
  })

  it("schema days.kind still lists drive and hotel", () => {
    const src = readFileSync(
      join(root, "pb/pb_migrations/002_collections.js"),
      "utf8"
    )
    const block = collectionBlock(src, "days")
    const m = block.match(/name:\s*"kind"[\s\S]*?values:\s*(\[[^\]]*\])/)
    assert.ok(m, "days.kind values missing")
    const values = JSON.parse(m[1])
    assert.equal(values.includes("drive"), true)
    assert.equal(values.includes("hotel"), true)
  })
})
