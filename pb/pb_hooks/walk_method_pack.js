/**
 * Walk method pack twin (walk minutes as pipeline output).
 * Keep in sync with data/walk_methods/packs/2026.08.1.json via tools/sync-walk-methods.mjs
 */
module.exports = {
  "pack_version": "2026.08.1",
  "prompt_version": 1,
  "methods": {
    "pier-to-centre-2026.08": {
      "label": "cruise berth to town centre",
      "question": "At the cruise port of {port}, {country}: how many whole minutes does it take an unhurried adult to walk from where a large cruise ship berths to the centre of town, and how many whole minutes does the same journey take by taxi? Give the two numbers, then one sentence naming the route the walk follows.",
      "assumptions": [
        "an unhurried adult walking pace of 4.5 km/h, on the route a passenger would actually take rather than the shortest line",
        "the berth a large cruise ship is assigned, never a tender pontoon or a cargo quay",
        "town centre means the first street a visitor would call the centre, not a single landmark"
      ],
      "rounding": "ceil",
      "bounds": {
        "walk_min": {
          "min": 0,
          "max": 120
        },
        "taxi_min": {
          "min": 0,
          "max": 60
        }
      },
      "basis_min_chars": 12
    }
  },
  "contingency": {
    "walk": 0,
    "taxi": 5
  },
  "default_buffer_min": 15
}
