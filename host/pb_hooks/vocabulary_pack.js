/**
 * Domain vocabulary pack twin (TDD step 2b.1, gap S25).
 * Keep in sync with kit/data/vocabulary/packs/2026.09.1.json via host/tools/sync-vocabulary.mjs
 */
module.exports = {
  "pack_version": "2026.09.1",
  "observed_on": "2026-09-03",
  "note": "Domain enumerations (TDD step 2b.1, gap S25). host/pb_migrations declares the same values on the matching select column; host/tests/schema/vocabulary_twin.test.js fails when the two disagree. Adding a value is one edit here plus one migration, never a third copy in a lib.",
  "day_kinds": [
    "port",
    "sea",
    "drive",
    "rest",
    "embark",
    "disembark"
  ],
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
  "task_state_status": {
    "open": "open",
    "due": "open",
    "sent": "open",
    "confirmed": "done",
    "dismissed": "skipped"
  }
}
