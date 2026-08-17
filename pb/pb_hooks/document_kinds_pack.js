/**
 * Document kinds pack twin.
 * Keep in sync with data/document_kinds/packs/2026.08.1.json via tools/sync-document-kinds.mjs
 */
module.exports = {
  "pack_version": "2026.08.1",
  "observed_on": "2026-08-17",
  "disclaimer": "Curated document kinds. A new kind is a pack row, never a branch.",
  "values": [
    "passport",
    "visa",
    "boarding_pass",
    "insurance",
    "other"
  ],
  "watch": {
    "passport": [
      365,
      180
    ],
    "visa": [
      90,
      30
    ],
    "boarding_pass": [
      14,
      3
    ],
    "insurance": [
      60,
      14
    ],
    "other": [
      30
    ]
  }
}
