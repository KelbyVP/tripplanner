/**
 * Caption voice pack twin (Brief 09).
 * Keep in sync with kit/data/caption_voice/packs/2026.08.1.json via host/tools/sync-caption-voice.mjs
 */
module.exports = {
  "pack_version": "2026.08.1",
  "prompt_version": 9,
  "voice": {
    "journal-note": {
      "speaker": "a woman writing one line in a travel journal",
      "register": "plain, warm, specific, not marketing",
      "form": "one sentence, 4 to 6 words, no clause pile",
      "address": "we / the day / the water / the town. Never you. Never the reader."
    }
  },
  "slots": {
    "embark": "the feeling of leaving, not the terminal name",
    "sea": "water, weather band, crossing progress, or ship-board quiet. Distinguish this night from the last.",
    "port": "one sensory or activity fact. Not the place name. Not 'ashore in'.",
    "disembark": "leaving the ship, not the city name",
    "drive": "the road, the hours, the country going by. Not the route number.",
    "rest": "a still day in one place. What the pause felt like."
  },
  "default_slot": "port",
  "nameless_passage": {
    "sea": "at sea"
  },
  "run_phrases": {
    "sea": {
      "single": "open water",
      "first": "first swell",
      "last": "last swell",
      "middle": [
        "second night",
        "third night"
      ],
      "otherwise": "mid ocean"
    }
  },
  "slot_phrases": {
    "embark": "first night",
    "disembark": "last morning"
  },
  "banned_prefix_stems": [
    "a day at",
    "a day in",
    "ashore in",
    "another day"
  ],
  "banned_anywhere_words": [
    "beautiful",
    "stunning",
    "unforgettable",
    "breathtaking"
  ],
  "distinctive_stop_words": [
    "a",
    "an",
    "the",
    "at",
    "in",
    "on",
    "of",
    "to",
    "for",
    "and",
    "or"
  ],
  "distinctive_generic_words": [
    "breakfast",
    "dinner",
    "lunch",
    "show",
    "theater",
    "entertainment",
    "onboard",
    "casual",
    "time",
    "ashore",
    "tender",
    "return",
    "ship"
  ],
  "max_words": 6,
  "min_words": 4,
  "max_chars": 28,
  "target_words": [
    4,
    6
  ],
  "providers": {
    "ollama-local": {
      "model_id": "llama3.2:3b",
      "license": "Llama 3.2 Community",
      "device": "cpu"
    }
  },
  "model_params": {
    "max_tokens": 24,
    "stop": [
      "\n"
    ],
    "temperature": 0.7,
    "timeout_ms": 15000
  },
  "uniqueness": {
    "word_ngram": 3,
    "char_ngram": 4,
    "word_jaccard_max": 0.34,
    "char_jaccard_max": 0.55
  }
}
