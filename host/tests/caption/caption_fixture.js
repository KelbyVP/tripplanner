/**
 * Shared caption fixtures (Brief 09). Do not import catalog.js here.
 */
export const DAYS_SPEC = {
  roles: ["hero"],
  facts: ["kind", "date", "place_name", "country", "currency", "segment_time_offset_min"],
  occasionFacts: ["id", "label", "kind", "start"],
  subjectKey: ["date"],
  voice: "journal-note",
}

export const ESCAPE_DATES = [
  "2026-09-26",
  "2026-09-27",
  "2026-09-28",
  "2026-09-29",
  "2026-09-30",
  "2026-10-01",
  "2026-10-02",
  "2026-10-03",
  "2026-10-04",
  "2026-10-05",
  "2026-10-06",
  "2026-10-07",
  "2026-10-08",
  "2026-10-09",
  "2026-10-10",
  "2026-10-11",
  "2026-10-12",
]

export const FIXTURE_NOTES = [
  "the afternoon we boarded",
  "a day at sea",
  "the morning we went ashore",
  "a day in Sydney",
  "a day at sea",
  "a day at sea",
  "a day at sea",
  "a day at sea",
  "ashore in the Azores",
  "a day at sea",
  "ashore in Madeira",
  "ashore in Gibraltar",
  "ashore in Motril",
  "ashore in Melilla",
  "ashore in Ibiza",
  "ashore in Palma",
  "the morning we left",
]

export const HALIFAX_DAY = {
  date: "2026-09-28",
  kind: "port",
  place_name: "Halifax",
  country: "Canada",
  currency: "CAD",
  segment_time_offset_min: -180,
}

export const HALIFAX_OCCASIONS = [
  { id: "occ1", title: "Old Town walk", start: "10:00" },
  { id: "occ2", title: "dinner", start: "18:30" },
]

export const HALIFAX_CLIMATE = {
  t_low_c: 8,
  t_high_c: 15,
  precip_likely: true,
  port_tags: [],
}

export const HALIFAX_ROW = {
  subject_collection: "days",
  subject_id: "day3",
  role: "hero",
  date: "2026-09-28",
  kind: "port",
  place_name: "Halifax",
  country: "Canada",
}

export const CROSSING_DAY = {
  date: "2026-09-30",
  kind: "sea",
  place_name: "Atlantic crossing",
  country: "",
}

export const HALIFAX_PROMPT =
  "Write a handwritten caption for a polaroid from a cruise vacation taken at a place and time.  The caption must match the vibe of the polaroid.  Use your creativity to capture a feeling inspired by the moment, or a sensory or activity fact.  It must bring the reader into the picture and make the image feel more real to the viewer.  The polaroid is already stamped with the place and date, so do not mention the name of the place or the date.  However, circumstances such as the place, the time, the weather, and the activities may be reflected in the caption's content in a way that connects the caption to the moment.\n" +
  "\n" +
  "Place: Halifax, Canada\n" +
  "Date: 28 September 2026\n" +
  "Today: Old Town walk\n" +
  "\n" +
  "Write 4 to 6 words, at most 28 characters including spaces and the period. Fit it on this ruler:\n" +
  "----------------------------\n" +
  "One sentence on one line, ending with a period. No quotation marks, no slogans. Do not write the month, weekday, or year. Landmarks that belong to this place are fine. Do not name other cities, islands, or landmarks.\n" +
  "\n" +
  "Reply with the caption only."
