/** G.7 road-trip fixture. Test calendar, not a production seed. */

export const ROAD_COUNTRY = "Canada"
export const ROAD_CURRENCY = "CAD"
export const ROAD_START = "2027-07-01"
export const ROAD_END = "2027-07-05"

export const ROAD_TRIP = {
  id: "road1",
  scope_id: "scopeA",
  type: "road",
  name: "Quebec road trip",
  start: ROAD_START,
  end: ROAD_END,
}

export const ROAD_SEGMENTS = [
  {
    id: "seg-drive",
    trip: "road1",
    kind: "drive",
    vehicle_name: "Family car",
    start: ROAD_START,
    end: ROAD_END,
  },
]

export const ROAD_PLACES = [
  { name: "Montreal", country: ROAD_COUNTRY, type: "city" },
  { name: "Quebec City", country: ROAD_COUNTRY, type: "city" },
]

export const ROAD_DAY_DEFS = [
  { date: "2027-07-01", kind: "drive", place_name: "Montreal", country: "Canada", currency: "CAD" },
  { date: "2027-07-02", kind: "hotel", place_name: "Quebec City", country: "Canada", currency: "CAD" },
  { date: "2027-07-03", kind: "hotel", place_name: "Quebec City", country: "Canada", currency: "CAD" },
  { date: "2027-07-04", kind: "drive", place_name: "Quebec City", country: "Canada", currency: "CAD" },
  { date: "2027-07-05", kind: "hotel", place_name: "Montreal", country: "Canada", currency: "CAD" },
]
