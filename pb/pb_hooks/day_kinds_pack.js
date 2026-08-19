/**
 * Day-kinds pack twin (Phase G.1).
 * Keep in sync with data/day_kinds/packs/2026.08.1.json via tools/sync-day-kinds.mjs
 */
module.exports = {
  "pack_version": "2026.08.1",
  "observed_on": "2026-08-18",
  "disclaimer": "Day-kind flags drive the countdown, the cash plan, and travel-time treatment. This pack is not an itinerary.",
  "kinds": {
    "port": {
      "label": "Port",
      "is_moving": false,
      "has_departure_deadline": true,
      "spends_local_cash": true
    },
    "sea": {
      "label": "Sea",
      "is_moving": false,
      "has_departure_deadline": false,
      "spends_local_cash": false
    },
    "drive": {
      "label": "Drive",
      "is_moving": true,
      "has_departure_deadline": false,
      "spends_local_cash": false
    },
    "rest": {
      "label": "Rest",
      "is_moving": false,
      "has_departure_deadline": false,
      "spends_local_cash": false
    },
    "flight": {
      "label": "Flight",
      "is_moving": true,
      "has_departure_deadline": true,
      "spends_local_cash": false
    },
    "rail": {
      "label": "Rail",
      "is_moving": true,
      "has_departure_deadline": true,
      "spends_local_cash": false
    },
    "hotel": {
      "label": "Hotel",
      "is_moving": false,
      "has_departure_deadline": true,
      "spends_local_cash": true
    },
    "embark": {
      "label": "Embark",
      "is_moving": false,
      "has_departure_deadline": false,
      "spends_local_cash": false
    },
    "disembark": {
      "label": "Disembark",
      "is_moving": false,
      "has_departure_deadline": true,
      "spends_local_cash": true
    }
  }
}
