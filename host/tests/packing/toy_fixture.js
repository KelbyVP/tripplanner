/**
 * Toy packing fixture — hand-derived 2026-08-13, engine 2026.08.1.
 *
 * 3 days, 5 occasions, 12 items (includes 1 underwear + 1 sleep).
 * Expected include names, leave-out count, and gap count are written
 * by walking stages A-J on paper. Do not paste engine output here.
 *
 * Hand walk (nights=3, color_base=navy by mode 2 vs 1):
 *   C: Navy trousers (score 60, category bottom before jacket) covers
 *      formality on all 5 occasions.
 *   D: Navy blazer closes AC/cool warmth; rain shell closes precip;
 *      hiking shoes close foot_closed; water shoes close foot_water.
 *   E: climate span 18 C >= 12; add White shirt as base (shirt < top).
 *   F: spare tops target 1 already met; add Khaki chinos toward bottoms
 *      target 3; add the one underwear and one sleep (short warnings).
 *   G: water+outdoor beach requires swim trunks.
 *   H: Heavy parka (warmth 5, t_high 26); Navy polo leftover.
 */
export const TOY_TRIP = {
  id: "toy-trip",
  start: "2026-09-01",
  end: "2026-09-04",
}

export const TOY_DAYS = [
  { id: "d1", date: "2026-09-01", kind: "sea", place_name: "Sea" },
  { id: "d2", date: "2026-09-02", kind: "port", place_name: "Halifax" },
  { id: "d3", date: "2026-09-03", kind: "port", place_name: "Ibiza" },
]

export const TOY_CLIMATE = {
  pack_version: "2026.08.1",
  observed_on: "2026-08-13",
  disclaimer: "Climate bands for packing estimates only. Not a forecast.",
  default_band: {
    t_low_c: 14,
    t_high_c: 20,
    precip_likely: false,
    port_tags: [],
  },
  by_date: {
    "2026-09-01": {
      t_low_c: 10,
      t_high_c: 16,
      precip_likely: false,
      port_tags: [],
    },
    "2026-09-02": {
      t_low_c: 8,
      t_high_c: 14,
      precip_likely: true,
      port_tags: [],
    },
    "2026-09-03": {
      t_low_c: 18,
      t_high_c: 26,
      precip_likely: false,
      port_tags: ["water"],
    },
  },
  by_kind: {},
}

export const TOY_OCCASIONS = [
  {
    id: "o1",
    day: "d1",
    kind: "dinner",
    start: "18:30",
    label: "Dinner onboard",
    dress_code: "evening",
    exposure: "indoor",
    activity_level: "low",
  },
  {
    id: "o2",
    day: "d2",
    kind: "excursion",
    start: "10:00",
    label: "Halifax walk",
    dress_code: "casual",
    exposure: "outdoor",
    activity_level: "high",
  },
  {
    id: "o3",
    day: "d2",
    kind: "dinner",
    start: "18:30",
    label: "Smart dinner",
    dress_code: "smart casual",
    exposure: "indoor",
    activity_level: "low",
  },
  {
    id: "o4",
    day: "d3",
    kind: "excursion",
    start: "11:00",
    label: "Beach time",
    dress_code: "casual",
    exposure: "outdoor",
    activity_level: "high",
  },
  {
    id: "o5",
    day: "d3",
    kind: "show",
    start: "20:00",
    label: "Evening show",
    dress_code: "evening",
    exposure: "indoor",
    activity_level: "low",
  },
]

function item(id, name, category, attrs, state) {
  return {
    id,
    traveler: "toy-A",
    category,
    name,
    state: state || "owned",
    attributes: attrs,
  }
}

export const TOY_ITEMS = [
  item("i-blazer", "Navy blazer", "jacket", {
    color_family: "navy",
    formality: 3,
    layer: "outer",
    warmth: 3,
    roles: ["evening_anchor"],
  }),
  item("i-shirt", "White shirt", "shirt", {
    color_family: "white",
    formality: 2,
    layer: "base",
    warmth: 1,
  }),
  item("i-polo", "Navy polo", "top", {
    color_family: "navy",
    formality: 1,
    layer: "base",
    warmth: 1,
  }),
  item("i-chinos", "Khaki chinos", "bottom", {
    color_family: "khaki",
    formality: 2,
    layer: "bottom",
    warmth: 1,
  }),
  item("i-trousers", "Navy trousers", "bottom", {
    color_family: "navy",
    formality: 3,
    layer: "bottom",
    warmth: 1,
  }),
  item("i-shell", "Rain shell", "outer", {
    color_family: "grey",
    formality: 1,
    layer: "outer",
    warmth: 2,
    waterproof: true,
    roles: ["rain"],
  }),
  item("i-hike", "Hiking shoes", "shoe", {
    color_family: "black",
    formality: 1,
    layer: "shoe",
    warmth: 0,
    shoe_type: "closed",
  }),
  item("i-water", "Water shoes", "shoe", {
    color_family: "black",
    formality: 1,
    layer: "shoe",
    warmth: 0,
    shoe_type: "water",
    wet_ok: true,
  }),
  item("i-swim", "Swim trunks", "swim", {
    color_family: "navy",
    formality: 1,
    layer: "swim",
    warmth: 0,
    roles: ["swim"],
  }),
  item("i-undies", "Underwear pair 1", "underwear", {
    color_family: "white",
    formality: 0,
    layer: "base",
    warmth: 0,
  }),
  item("i-sleep", "Sleep tee", "sleep", {
    color_family: "grey",
    formality: 0,
    layer: "base",
    warmth: 1,
  }),
  item("i-parka", "Heavy parka", "outer", {
    color_family: "black",
    formality: 1,
    layer: "outer",
    warmth: 5,
  }),
]

/** Hand-derived include names, sorted. */
export const TOY_INCLUDE_NAMES = [
  "Hiking shoes",
  "Khaki chinos",
  "Navy blazer",
  "Navy trousers",
  "Rain shell",
  "Sleep tee",
  "Swim trunks",
  "Underwear pair 1",
  "Water shoes",
  "White shirt",
]

export const TOY_LEAVE_OUT_COUNT = 2
export const TOY_GAP_COUNT = 0

export const TOY_TRAVELERS = [{ id: "toy-A", name: "Toy A" }]

export function toyInput(overrides) {
  return Object.assign(
    {
      trip: TOY_TRIP,
      days: TOY_DAYS,
      occasions: TOY_OCCASIONS,
      items: TOY_ITEMS,
      travelers: TOY_TRAVELERS,
      scope_id: "scope-b",
      climatePack: TOY_CLIMATE,
      prefs: { laundry: false },
    },
    overrides || {}
  )
}
