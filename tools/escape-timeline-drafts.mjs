/**
 * Shared Escape timeline drafts (Brief 05 review cleanup).
 * Fixture seed and production seed both consume this — one graph definition.
 *
 * Pure data assembly only. No PocketBase I/O.
 */
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import {
  DAY_DEFS,
  ESCAPE_RESERVATION,
} from "../tests/fixtures/reference-trip-data.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "..")
const timeline = require(join(root, "pb/pb_hooks/timeline_lib.js"))

export const ESCAPE_START = "2026-09-26"
export const ESCAPE_END = "2026-10-12"
/** Escape seed data: Atlantic sea nights for evening dress (not in pure lib). */
export const ESCAPE_EVENING_SEA_DATES = ["2026-10-01", "2026-10-02"]

/**
 * Full 17-day Escape calendar (port anchors from DAY_DEFS, sea gaps filled).
 */
export function buildEscapeDayDrafts() {
  return timeline.expandCalendar(ESCAPE_START, ESCAPE_END, DAY_DEFS)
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

export { DAY_DEFS, ESCAPE_RESERVATION, timeline }
