/**
 * Domain vocabulary pack twin (TDD step 2b.1, gap S25).
 * Keep in sync with kit/data/vocabulary/packs/2026.09.1.json via host/tools/sync-vocabulary.mjs
 */
module.exports = {
  "pack_version": "2026.09.1",
  "observed_on": "2026-09-03",
  "note": "Domain enumerations (TDD steps 2b.1 and G.1-G.2, gaps S25 and C43). host/pb_migrations declares the same values on the matching select column; host/tests/schema/vocabulary_twin.test.js fails when the two disagree. Adding a value is one edit here plus one migration, never a third copy in a lib. `day_kind_flags` is what features read: a day kind's NAME decides nothing (product-spec.md 3.1).",
  "day_kinds": [
    "port",
    "sea",
    "drive",
    "rest",
    "embark",
    "disembark"
  ],
  "trip_kinds": [
    "cruise",
    "road",
    "general"
  ],
  "default_trip_kind": "general",
  "trip_kind_defaults": {
    "cruise": {
      "gap_day_kind": "sea"
    },
    "road": {
      "gap_day_kind": "drive"
    },
    "general": {
      "gap_day_kind": "rest"
    }
  },
  "place_kinds": [
    "port",
    "city",
    "stop",
    "attraction"
  ],
  "segment_kinds": [
    "sail",
    "flight",
    "drive",
    "stay"
  ],
  "day_kind_flags": {
    "port": {
      "label": "Port call",
      "is_moving": false,
      "has_departure_deadline": true,
      "spends_local_cash": true
    },
    "sea": {
      "label": "At sea",
      "is_moving": true,
      "has_departure_deadline": false,
      "spends_local_cash": false
    },
    "drive": {
      "label": "Driving day",
      "is_moving": true,
      "has_departure_deadline": false,
      "spends_local_cash": true
    },
    "rest": {
      "label": "Rest day",
      "is_moving": false,
      "has_departure_deadline": false,
      "spends_local_cash": true
    },
    "embark": {
      "label": "Embarkation",
      "is_moving": false,
      "has_departure_deadline": false,
      "spends_local_cash": false
    },
    "disembark": {
      "label": "Disembarkation",
      "is_moving": false,
      "has_departure_deadline": false,
      "spends_local_cash": true
    }
  },
  "occasion_kinds": [
    "excursion",
    "dinner",
    "show",
    "pool",
    "transit",
    "lunch",
    "other"
  ],
  "exposure": [
    "indoor",
    "outdoor",
    "mixed"
  ],
  "activity_level": [
    "low",
    "moderate",
    "high"
  ],
  "document_kinds": [
    "passport",
    "visa",
    "boarding_pass",
    "insurance",
    "other"
  ],
  "default_watch": {
    "passport": [
      365,
      180
    ],
    "visa": [
      90,
      30
    ],
    "insurance": [
      60,
      14
    ],
    "boarding_pass": [
      14,
      3
    ],
    "other": [
      30
    ]
  },
  "task_states": [
    "open",
    "due",
    "sent",
    "confirmed",
    "dismissed"
  ],
  "task_statuses": [
    "open",
    "done",
    "skipped"
  ],
  "checkin_statuses": [
    "still_out",
    "heading_back",
    "at_pier",
    "stopped"
  ],
  "task_state_status": {
    "open": "open",
    "due": "open",
    "sent": "open",
    "confirmed": "done",
    "dismissed": "skipped"
  }
}
