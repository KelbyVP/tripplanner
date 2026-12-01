/**
 * Shared Escape timeline drafts (Brief 05 review cleanup).
 * Fixture seed and production seed both consume this — one graph definition.
 *
 * Pure data assembly only. No PocketBase I/O.
 */
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "./lib/repo-root.mjs"
import {
  DAY_DEFS,
  ESCAPE_RESERVATION,
  ashoreDefFor,
} from "../../kit/data/trips/reference-trip-data.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const timeline = require(join(root, "host/pb_hooks/shared/timeline_lib.js"))

export const ESCAPE_START = "2026-09-26"
export const ESCAPE_END = "2026-10-12"
/** Escape seed data: Atlantic sea nights for evening dress (not in pure lib). */
export const ESCAPE_EVENING_SEA_DATES = ["2026-10-01", "2026-10-02"]

/**
 * Ship-time offset from UTC, in minutes, per sailing date.
 *
 * Product spec 6.4 derives ship time as UTC plus this number. A literal 0
 * makes every leave-by alarm compute against UTC, so an alarm at a European
 * port fires two hours late. Design brief 13 Q3 said "seed 0". Kelby
 * overrode Q3 on 2026-08-14. Update the brief to match this table.
 *
 * How the table is derived:
 *
 * 1. A port day carries the port's real local UTC offset on its call date.
 *    The ship's clock matches the shore clock while guests are ashore.
 *    Europe keeps summer time until 2026-10-25, the last Sunday of October,
 *    so every European call on this sailing is still on summer time.
 *    The Azores are the trap. Azores standard time (AZOT) is UTC-1, but
 *    Azores summer time (AZOST) is UTC+0. The call on 2026-10-04 falls
 *    inside the summer window, so Ponta Delgada reads 0, not -60.
 *      New York 2026-09-26        EDT   UTC-4   -240
 *      Halifax 2026-09-28         ADT   UTC-3   -180
 *      Sydney NS 2026-09-29       ADT   UTC-3   -180
 *      Ponta Delgada 2026-10-04   AZOST UTC+0      0
 *      Madeira 2026-10-06         WEST  UTC+1    +60
 *      Gibraltar 2026-10-07       CEST  UTC+2   +120
 *      Motril, Melilla, Ibiza, Palma, Barcelona  CEST  UTC+2  +120
 *
 * 2. The eastbound advance is 360 minutes in total, New York to Barcelona.
 *    The clock moves forward overnight on sea days, never on a port day.
 *
 * 3. Each leg puts its steps on the last sea nights before arrival. The
 *    clock then reaches port-local time exactly at arrival and never runs
 *    ahead of the port the ship is sailing toward.
 *      New York to Halifax: 1 step over 1 sea night (09-27).
 *      Sydney NS to Ponta Delgada: 3 steps over 4 sea nights. The leg
 *      spans -180 to 0, so the steps land last, on 10-01, 10-02 and
 *      10-03. 09-30 holds Sydney time. The clock reaches Azores time on
 *      10-03 and never runs ahead of it.
 *      Ponta Delgada to Madeira: 1 hour over the single sea night 10-05,
 *      because Azores summer time is UTC+0 and Madeira is UTC+1.
 *      Madeira to Gibraltar: 1 hour with no sea night between. The step is
 *      the port's own real offset, not an invented sea-day step.
 *
 * 4. The table holds one closing row past the sailing end, 2026-10-13. It
 *    is not a trip day. It exists because the capture ladder closes trip
 *    day D with the offset of day D+1. See the comment beside the row.
 */
export const ESCAPE_SHIP_TIME_OFFSET_MIN = Object.freeze({
  "2026-09-26": -240,
  "2026-09-27": -180,
  "2026-09-28": -180,
  "2026-09-29": -180,
  "2026-09-30": -180,
  "2026-10-01": -120,
  "2026-10-02": -60,
  "2026-10-03": 0,
  "2026-10-04": 0,
  "2026-10-05": 60,
  "2026-10-06": 60,
  "2026-10-07": 120,
  "2026-10-08": 120,
  "2026-10-09": 120,
  "2026-10-10": 120,
  "2026-10-11": 120,
  "2026-10-12": 120,
  // The day after the sailing ends. It is not a trip day. The capture ladder
  // closes trip day D with the offset of day D+1 (design brief 15, gap C45,
  // rule K38 Step B), so the last trip day, 2026-10-12, needs this row.
  // Without it every photograph from the disembarkation day resolves to no
  // day. The value is 120 because Barcelona is UTC+2 in October and the ship
  // has already arrived. Do not delete this row and do not change the value.
  "2026-10-13": 120,
})

/**
 * Ship-time offset for one sailing date.
 * @param {string} date ISO date, YYYY-MM-DD
 * @returns {number} minutes from UTC
 */
export function escapeShipTimeOffsetMin(date) {
  const key = String(date).slice(0, 10)
  const minutes = ESCAPE_SHIP_TIME_OFFSET_MIN[key]
  if (typeof minutes !== "number") {
    throw new Error("no Escape ship time offset for date " + key)
  }
  return minutes
}

/**
 * Full 17-day Escape calendar (port anchors from DAY_DEFS, sea gaps filled).
 *
 * Brief 12 K13: the seven call-time columns ride beside the offset, keyed on
 * the day's kind, so a gap-filled sea day gets the empty window rather than
 * inheriting whatever the last edit left there.
 */
export function buildEscapeDayDrafts() {
  const days = timeline.expandCalendar(ESCAPE_START, ESCAPE_END, DAY_DEFS, "cruise")
  return days.map((day) =>
    Object.assign({}, day, ashoreDefFor(day.kind), {
      segment_time_offset_min: escapeShipTimeOffsetMin(day.date),
    })
  )
}

/**
 * Day row bodies for both Escape seeds. Pure: no PocketBase I/O.
 * @param {{ scopeId: string, createdBy: string, tripId: string }} owner
 */
export function escapeDayBodies(owner) {
  return buildEscapeDayDrafts().map((day) => ({
    scope: owner.scopeId,
    created_by: owner.createdBy,
    trip: owner.tripId,
    date: day.date,
    kind: day.kind,
    place_name: day.place_name,
    country: day.country,
    currency: day.currency,
    segment_time_offset_min: day.segment_time_offset_min,
    // Brief 12 K13: all seven, on every row, every upsert. Omitting the empty
    // ones would leave a stale window on a day that became a sea day.
    arrival: day.arrival,
    gangway_open: day.gangway_open,
    all_aboard: day.all_aboard,
    tender: day.tender,
    tender_out_min: day.tender_out_min,
    tender_back_min: day.tender_back_min,
    gangway_queue_min: day.gangway_queue_min,
  }))
}

/**
 * Occasion drafts keyed by date + template_id.
 * @param {object[]} [dayDrafts] defaults to buildEscapeDayDrafts()
 */
export function buildEscapeOccasionDrafts(dayDrafts) {
  const days = Array.isArray(dayDrafts) ? dayDrafts : buildEscapeDayDrafts()
  const evening = new Set(ESCAPE_EVENING_SEA_DATES)
  const out = []
  for (const day of days) {
    const date = String(day.date).slice(0, 10)
    const drafts = timeline.materializeOccasionsForDay(
      { date, kind: day.kind },
      { eveningDates: evening }
    )
    for (const d of drafts) {
      out.push({
        date,
        template_id: d.template_id,
        kind: d.kind,
        label: d.label,
        start: d.start,
        end: d.end,
        dress_code: d.dress_code,
        exposure: d.exposure,
        activity_level: d.activity_level,
      })
    }
  }
  return out
}

/**
 * Thin activity shells keyed by date + template_id (stable, not label text).
 */
export const ESCAPE_ACTIVITY_SPECS = [
  {
    date: "2026-10-04",
    template_id: "port.excursion",
    name: "NCL or independent Azores",
    cash_required: false,
    cost: 89,
    booking_ref: "NCL-AZORES-01",
    placeName: "Ponta Delgada Marina",
    status: "booked",
  },
  {
    date: "2026-10-04",
    template_id: "port.lunch",
    name: "Café / market",
    cash_required: true,
    cost: 25,
    status: "planned",
  },
  {
    date: "2026-10-04",
    template_id: "port.dinner",
    name: "Dinner onboard",
    cash_required: false,
    cost: 0,
    status: "planned",
  },
  {
    date: "2026-10-07",
    template_id: "port.transit.ashore",
    name: "Taxi / cable cash buffer",
    cash_required: true,
    cost: 30,
    placeName: "Gibraltar Rock",
    status: "planned",
  },
  {
    date: "2026-10-10",
    template_id: "port.lunch",
    name: "Shore cash buffer",
    cash_required: true,
    cost: 40,
    status: "planned",
  },
]

/** Map date|template_id → occasion draft (for tests / seed wiring). */
export function indexOccasionDraftsByTemplate(occasionDrafts) {
  const map = {}
  for (const o of occasionDrafts) {
    map[o.date + "|" + o.template_id] = o
  }
  return map
}

/**
 * The trip's legs (`segments`), and the one place the Escape's vehicle name is
 * written from.
 *
 * Migration 021 (G.5) is a MOVE: it copies `trips.ship` onto that trip's
 * segments and then drops the column. A trip with no segment row gives the
 * move nowhere to land, and nothing under host/tools/ ever created one - the
 * only writer in the repository is host/tools/reference-trip.js,
 * which seed-local-trip.mjs runs and which refuses to run against production.
 * So without this row the journal's vehicle token goes empty on the first
 * server carrying 021: a 200, no error, a blank line, which is the failure
 * K-12 exists to close. The seed that owns the trip's days owns its legs.
 *
 * One leg, not two. A homebound flight is a real thing, but its dates lie
 * outside trips.start..end and no `days` row falls on them, so it would be a
 * row nothing can ever read. The reference fixture carries a flight because it
 * exercises the multi-leg case; production data is not a fixture.
 */
export const ESCAPE_SEGMENT_DRAFTS = Object.freeze([
  Object.freeze({
    kind: "sail",
    start: ESCAPE_START,
    end: ESCAPE_END,
    operator: "Norwegian Cruise Line",
    vehicle_name: "Norwegian Escape",
  }),
])

/**
 * The natural key a re-run upserts on. `kind|start`, with the date cut to ten
 * characters because a server row spells the same date as a full datetime body
 * and a key that told the two apart would create a second row on every run.
 */
export function segmentDraftKey(segment) {
  return String(segment.kind || "") + "|" + String(segment.start || "").slice(0, 10)
}

/**
 * Segment bodies for the upsert.
 * @param {{ scopeId: string, createdBy: string, tripId: string }} owner
 */
export function escapeSegmentBodies(owner) {
  return ESCAPE_SEGMENT_DRAFTS.map((segment) => ({
    scope: owner.scopeId,
    created_by: owner.createdBy,
    trip: owner.tripId,
    kind: segment.kind,
    start: segment.start,
    end: segment.end,
    operator: segment.operator,
    vehicle_name: segment.vehicle_name,
  }))
}

export { DAY_DEFS, ESCAPE_RESERVATION, timeline }
