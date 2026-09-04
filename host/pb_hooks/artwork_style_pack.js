/**
 * Artwork style pack twin (Brief 08).
 * Keep in sync with kit/data/artwork_styles/packs/2026.08.1.json via host/tools/sync-artwork-styles.mjs
 */
module.exports = {
  "pack_version": "2026.08.1",
  "prompt_version": 1,
  "styles": {
    "journal-watercolour": {
      "medium": "loose watercolour and ink wash in a travel journal",
      "palette": [
        "kraft paper",
        "warm cream",
        "journal navy",
        "faded pen red",
        "sea green-grey"
      ],
      "line": "wet-edge bleed, fine pen underdrawing, soft edges, no border",
      "composition": "one landmark, generous sky, low horizon, wide margin of bare paper"
    },
    "journal-ink-wash": {
      "medium": "fine pen sketch with a single grey-blue wash on cream paper",
      "palette": [
        "cream paper",
        "journal navy",
        "warm grey",
        "one faded red accent"
      ],
      "line": "sparse confident pen line, one wash layer, much bare paper, no border",
      "composition": "one subject, close view, plain ground, off-centre"
    },
    "journal-gouache": {
      "medium": "muted gouache study on toned kraft paper",
      "palette": [
        "kraft paper",
        "muted ochre",
        "journal navy",
        "sea green-grey",
        "chalk cream"
      ],
      "line": "soft brush edges, visible paper tooth, matte and unvarnished",
      "composition": "one landmark, heavy weather, low horizon, quiet foreground"
    },
    "journal-linocut": {
      "medium": "one-colour block print pressed into cream paper",
      "palette": [
        "pen red",
        "cream paper",
        "journal navy"
      ],
      "line": "carved strokes, visible tool marks, flat ink, slight registration shift",
      "composition": "one landmark, strong silhouette, plain ground, no border"
    }
  },
  "negative": "text, letters, signage, watermark, logo, people faces, hands, blur, HDR, neon, photo border, white frame, deckled edge, torn paper edge, adhesive tape, drop shadow, glossy, oversaturated",
  "roles": {
    "postcard": {
      "aspect": "3:2",
      "render": [
        1536,
        1024
      ],
      "deliver": [
        1080,
        720
      ]
    },
    "card": {
      "aspect": "4:3",
      "render": [
        1024,
        768
      ],
      "deliver": [
        720,
        540
      ]
    }
  },
  "curated": {},
  "fact_phrases": {
    "place_name": {
      "mode": "value"
    },
    "country": {
      "mode": "value"
    },
    "name": {
      "mode": "value"
    },
    "label": {
      "mode": "wrap",
      "before": "the event itself: ",
      "after": ", every part of that name visible in the scene, as the main subject of the picture"
    },
    "dress_code": {
      "mode": "value"
    },
    "date": {
      "mode": "empty"
    },
    "kind": {
      "mode": "map",
      "values": {
        "port": "a harbour town",
        "sea": "open ocean from a ship's rail",
        "embark": "a cruise terminal",
        "disembark": "a cruise terminal",
        "dinner": "a ship dining room",
        "show": "a theatre interior",
        "pool": "a sun deck",
        "excursion": "a shore excursion view",
        "lunch": "a harbour-side table",
        "transit": "",
        "other": ""
      }
    },
    "exposure": {
      "mode": "map",
      "values": {
        "indoor": "interior light",
        "outdoor": "open air"
      }
    }
  },
  "providers": {
    "sdxl-comfyui": {
      "model_id": "sdxl-illustration-checkpoint + style LoRA",
      "license": "CreativeML-OpenRAIL-M"
    }
  },
  "time_of_day": {
    "port": "morning",
    "sea": "morning",
    "drive": "morning",
    "rest": "morning",
    "embark": "morning",
    "disembark": "morning",
    "dinner": "evening",
    "show": "evening",
    "pool": "late afternoon",
    "lunch": "midday",
    "excursion": "morning"
  }
}
