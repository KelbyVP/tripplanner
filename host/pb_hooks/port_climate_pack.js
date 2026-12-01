/**
 * Port climate advisory pack twin (modularity ticket 21).
 * Keep in sync with kit/data/port_climate/packs/2026.09.1.json via host/tools/sync-port-climate.mjs
 */
module.exports = {
  "pack_version": "2026.09.1",
  "observed_on": "2026-09-03",
  "note": "Port climate advisories. Halifax matches packing_climate on 2026-09-28, 8 to 15 C. The advisory table previously carried 5 to 12 C. warm_high_at_most_c stays 15 so that reconciled high still takes the warm layers.",
  "default": {
    "temp_min_c": 15,
    "temp_max_c": 20,
    "rain_probability_pct": 50,
    "wind_speed_kmh": 15,
    "advisory_text": "Average conditions expected."
  },
  "layering_rules": {
    "warm_high_at_most_c": 15,
    "warm_layers": [
      "Warm Fleece",
      "Light Jacket",
      "Long Pants"
    ],
    "mild_layers": [
      "T-Shirt",
      "Light Sweater",
      "Shorts or Light Pants"
    ],
    "rain_above_pct": 35,
    "rain_layer": "Rain Shell",
    "wind_above_kmh": 15,
    "wind_layer": "Windbreaker"
  },
  "ports": [
    {
      "port_name": "Halifax",
      "aliases": [],
      "temp_min_c": 8,
      "temp_max_c": 15,
      "rain_probability_pct": 60,
      "wind_speed_kmh": 20,
      "advisory_text": "Cool and potentially wet. Dress warmly."
    },
    {
      "port_name": "Sydney NS",
      "aliases": [
        "Sydney"
      ],
      "temp_min_c": 4,
      "temp_max_c": 11,
      "rain_probability_pct": 65,
      "wind_speed_kmh": 22,
      "advisory_text": "Cool and breezy. Prepare for rain."
    },
    {
      "port_name": "Ponta Delgada",
      "aliases": [],
      "temp_min_c": 17,
      "temp_max_c": 22,
      "rain_probability_pct": 40,
      "wind_speed_kmh": 25,
      "advisory_text": "Mild and humid. Occasional showers."
    },
    {
      "port_name": "Madeira",
      "aliases": [],
      "temp_min_c": 19,
      "temp_max_c": 25,
      "rain_probability_pct": 25,
      "wind_speed_kmh": 15,
      "advisory_text": "Warm and pleasant. Good weather expected."
    },
    {
      "port_name": "Gibraltar",
      "aliases": [],
      "temp_min_c": 17,
      "temp_max_c": 23,
      "rain_probability_pct": 30,
      "wind_speed_kmh": 20,
      "advisory_text": "Mild Mediterranean climate. Pleasant."
    },
    {
      "port_name": "Motril",
      "aliases": [],
      "temp_min_c": 15,
      "temp_max_c": 24,
      "rain_probability_pct": 20,
      "wind_speed_kmh": 12,
      "advisory_text": "Warm and mostly dry."
    },
    {
      "port_name": "Melilla",
      "aliases": [],
      "temp_min_c": 16,
      "temp_max_c": 24,
      "rain_probability_pct": 25,
      "wind_speed_kmh": 15,
      "advisory_text": "Warm with coastal breezes."
    },
    {
      "port_name": "Ibiza",
      "aliases": [],
      "temp_min_c": 16,
      "temp_max_c": 24,
      "rain_probability_pct": 30,
      "wind_speed_kmh": 15,
      "advisory_text": "Warm and pleasant. Can be breezy at night."
    },
    {
      "port_name": "Palma",
      "aliases": [
        "Palma de Mallorca"
      ],
      "temp_min_c": 15,
      "temp_max_c": 24,
      "rain_probability_pct": 35,
      "wind_speed_kmh": 14,
      "advisory_text": "Mild to warm. Occasional autumn showers."
    },
    {
      "port_name": "Barcelona",
      "aliases": [],
      "temp_min_c": 15,
      "temp_max_c": 23,
      "rain_probability_pct": 40,
      "wind_speed_kmh": 16,
      "advisory_text": "Mild. Prepare for mixed weather."
    }
  ]
}
