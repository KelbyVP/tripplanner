/**
 * Packing attribute pack twin (TDD step 2b.6, gap S27).
 * Keep in sync with kit/data/packing_attributes/packs/2026.09.1.json via host/tools/sync-packing-attributes.mjs
 */
module.exports = {
  "pack_version": "2026.09.1",
  "observed_on": "2026-09-03",
  "note": "Item attribute vocabulary (TDD step 2b.6, gap S27). FORMALITY_LAYER_OK, FORMALITY_MAP and CATEGORY_DEFAULTS were code tables in host/pb_hooks/packing_attributes.js, which is an I3 violation already in tree: a new garment category or a new dress code was a code edit. The quota engine is this vocabulary’s second consumer, which is why quota_variables lives here too.",
  "default_dress_formality": 2,
  "default_item_formality": 1,
  "layers": [
    "base",
    "mid",
    "outer",
    "bottom",
    "shoe",
    "swim",
    "accessory"
  ],
  "formality_layer_ok": {
    "1": [
      "shirt",
      "top",
      "bottom",
      "dress",
      "jacket",
      "layer",
      "other"
    ],
    "2": [
      "shirt",
      "top",
      "bottom",
      "dress",
      "jacket",
      "layer"
    ],
    "3": [
      "jacket",
      "dress",
      "shirt",
      "bottom",
      "layer"
    ],
    "4": [
      "jacket",
      "dress",
      "shirt",
      "bottom"
    ]
  },
  "formality_map": {
    "casual": 1,
    "active / sportswear": 1,
    "active": 1,
    "sportswear": 1,
    "smart casual": 2,
    "evening": 3
  },
  "category_defaults": {
    "jacket": {
      "formality": 3,
      "layer": "outer",
      "warmth": 3
    },
    "shirt": {
      "formality": 2,
      "layer": "base",
      "warmth": 1
    },
    "top": {
      "formality": 1,
      "layer": "base",
      "warmth": 1
    },
    "bottom": {
      "formality": 2,
      "layer": "bottom",
      "warmth": 1
    },
    "dress": {
      "formality": 3,
      "layer": "base",
      "warmth": 1
    },
    "shoe": {
      "formality": 1,
      "layer": "shoe",
      "warmth": 0
    },
    "swim": {
      "formality": 1,
      "layer": "swim",
      "warmth": 0
    },
    "outer": {
      "formality": 1,
      "layer": "outer",
      "warmth": 3
    },
    "layer": {
      "formality": 2,
      "layer": "mid",
      "warmth": 2
    },
    "accessory": {
      "formality": 1,
      "layer": "accessory",
      "warmth": 0
    },
    "underwear": {
      "formality": 0,
      "layer": "base",
      "warmth": 0
    },
    "sleep": {
      "formality": 0,
      "layer": "base",
      "warmth": 1
    },
    "other": {
      "formality": 1,
      "layer": "base",
      "warmth": 1
    }
  }
}
