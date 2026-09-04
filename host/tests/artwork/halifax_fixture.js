/**
 * Shared Halifax fixtures for prompt tests (Brief 08).
 */
export const DAYS_SPEC = {
  roles: ["postcard"],
  facts: ["place_name", "country", "kind", "date"],
  subjectKey: ["country", "place_name"],
  style: "journal-watercolour",
}

export const HALIFAX_ROW = {
  place_name: "Halifax",
  country: "Canada",
  kind: "port",
  date: "2026-09-29",
  subject_collection: "days",
  subject_id: "day4",
  role: "postcard",
}

export const HALIFAX_CONTEXT = {
  season: "early autumn light",
  timeOfDay: "morning",
  skinFamily: "paper",
}

export const HALIFAX_PROMPT =
  "Halifax, Canada, a harbour town, early autumn light, morning, " +
  "loose watercolour and ink wash in a travel journal, " +
  "one landmark, generous sky, low horizon, wide margin of bare paper, " +
  "wet-edge bleed, fine pen underdrawing, soft edges, no border, " +
  "palette: kraft paper, warm cream, journal navy, faded pen red, sea green-grey"
