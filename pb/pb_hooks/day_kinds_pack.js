/**
 * Day kinds pack twin.
 * Keep in sync with data/day_kinds/packs/2026.08.1.json via tools/sync-day-kinds.mjs
 */
module.exports = {
  "pack_version": "2026.08.1",
  "observed_on": "2026-08-17",
  "disclaimer": "Curated day kinds. A new kind is a pack row, never a branch.",
  "values": [
    "port",
    "sea",
    "drive",
    "rest",
    "embark",
    "disembark"
  ],
  "kinds": {
    "port": {
      "label": "Port",
      "is_moving": false,
      "has_departure_deadline": true,
      "spends_local_cash": true
    },
    "sea": {
      "label": "Sea",
      "is_moving": true,
      "has_departure_deadline": false,
      "spends_local_cash": false
    },
    "drive": {
      "label": "Drive",
      "is_moving": true,
      "has_departure_deadline": true,
      "spends_local_cash": false
    },
    "rest": {
      "label": "Rest",
      "is_moving": false,
      "has_departure_deadline": false,
      "spends_local_cash": false
    },
    "embark": {
      "label": "Embark",
      "is_moving": false,
      "has_departure_deadline": true,
      "spends_local_cash": false
    },
    "disembark": {
      "label": "Disembark",
      "is_moving": false,
      "has_departure_deadline": false,
      "spends_local_cash": true
    }
  }
}
