/**
 * Occasion template pack twin (TDD step 2b.2, gap S19).
 * Keep in sync with kit/data/timeline/packs/2026.09.1.json via host/tools/sync-timeline.mjs
 */
module.exports = {
  "pack_version": "2026.09.1",
  "observed_on": "2026-09-03",
  "note": "Occasion templates per day kind (TDD step 2b.2, gap S19). These were a 140-line if-chain in timeline_lib.js that fell off the end for the legal day kinds `drive` and `rest`, so both produced no occasions and nothing said so. sync-timeline.mjs now refuses a pack that leaves a day kind of the vocabulary pack undeclared, and refuses an empty list that carries no empty_reason.",
  "evening_dress": {
    "kinds": [
      "dinner",
      "show"
    ],
    "dress_code": "evening",
    "day_kinds": [
      "sea"
    ]
  },
  "occasion_templates": {
    "port": {
      "templates": [
        {
          "template_id": "port.transit.ashore",
          "kind": "transit",
          "label": "Ashore / tender",
          "start": "08:00",
          "end": "09:00",
          "dress_code": "casual",
          "exposure": "mixed",
          "activity_level": "moderate"
        },
        {
          "template_id": "port.excursion",
          "kind": "excursion",
          "label": "Port time / excursion",
          "start": "09:00",
          "end": "14:00",
          "dress_code": "active / sportswear",
          "exposure": "outdoor",
          "activity_level": "high"
        },
        {
          "template_id": "port.lunch",
          "kind": "lunch",
          "label": "Lunch ashore",
          "start": "13:00",
          "end": "14:30",
          "dress_code": "casual",
          "exposure": "mixed",
          "activity_level": "low"
        },
        {
          "template_id": "port.transit.return",
          "kind": "transit",
          "label": "Return to ship",
          "start": "15:00",
          "end": "16:30",
          "dress_code": "casual",
          "exposure": "mixed",
          "activity_level": "moderate"
        },
        {
          "template_id": "port.dinner",
          "kind": "dinner",
          "label": "Dinner onboard",
          "start": "18:30",
          "end": "21:00",
          "dress_code": "smart casual",
          "exposure": "indoor",
          "activity_level": "low"
        },
        {
          "template_id": "port.show",
          "kind": "show",
          "label": "Evening entertainment",
          "start": "20:30",
          "end": "22:00",
          "dress_code": "smart casual",
          "exposure": "indoor",
          "activity_level": "low"
        }
      ]
    },
    "sea": {
      "templates": [
        {
          "template_id": "sea.pool",
          "kind": "pool",
          "label": "Pool / open deck",
          "start": "10:00",
          "end": "16:00",
          "dress_code": "casual",
          "exposure": "outdoor",
          "activity_level": "low"
        },
        {
          "template_id": "sea.dinner",
          "kind": "dinner",
          "label": "Dinner onboard",
          "start": "18:30",
          "end": "21:00",
          "dress_code": "smart casual",
          "exposure": "indoor",
          "activity_level": "low"
        },
        {
          "template_id": "sea.show",
          "kind": "show",
          "label": "Show / theater",
          "start": "20:00",
          "end": "21:30",
          "dress_code": "smart casual",
          "exposure": "indoor",
          "activity_level": "low"
        }
      ]
    },
    "drive": {
      "templates": [
        {
          "template_id": "drive.transit",
          "kind": "transit",
          "label": "Drive / transfer",
          "start": "09:00",
          "end": "12:00",
          "dress_code": "casual",
          "exposure": "mixed",
          "activity_level": "moderate"
        },
        {
          "template_id": "drive.lunch",
          "kind": "lunch",
          "label": "Lunch en route",
          "start": "12:00",
          "end": "13:00",
          "dress_code": "casual",
          "exposure": "mixed",
          "activity_level": "low"
        },
        {
          "template_id": "drive.dinner",
          "kind": "dinner",
          "label": "Dinner",
          "start": "18:30",
          "end": "20:00",
          "dress_code": "casual",
          "exposure": "indoor",
          "activity_level": "low"
        }
      ]
    },
    "rest": {
      "templates": [
        {
          "template_id": "rest.other",
          "kind": "other",
          "label": "Rest day",
          "start": "10:00",
          "end": "16:00",
          "dress_code": "casual",
          "exposure": "indoor",
          "activity_level": "low"
        },
        {
          "template_id": "rest.dinner",
          "kind": "dinner",
          "label": "Dinner",
          "start": "18:30",
          "end": "20:00",
          "dress_code": "casual",
          "exposure": "indoor",
          "activity_level": "low"
        }
      ]
    },
    "embark": {
      "templates": [
        {
          "template_id": "embark.transit",
          "kind": "transit",
          "label": "Embark / muster",
          "start": "14:00",
          "end": "17:00",
          "dress_code": "casual",
          "exposure": "mixed",
          "activity_level": "moderate"
        },
        {
          "template_id": "embark.dinner",
          "kind": "dinner",
          "label": "First night dinner",
          "start": "18:30",
          "end": "21:00",
          "dress_code": "smart casual",
          "exposure": "indoor",
          "activity_level": "low"
        }
      ]
    },
    "disembark": {
      "templates": [
        {
          "template_id": "disembark.transit",
          "kind": "transit",
          "label": "Disembark / transfer",
          "start": "06:30",
          "end": "10:00",
          "dress_code": "casual",
          "exposure": "mixed",
          "activity_level": "moderate"
        }
      ]
    }
  }
}
