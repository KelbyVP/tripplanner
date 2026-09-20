/**
 * Brief 20 In Town Option Pack Twin.
 * Curated town coordinate pairs and options per (country, place_name).
 */

var TOWNS = {
  "Canada:Halifax": { lat: 44.6430, lon: -63.5747 },
  "Canada:Sydney NS": { lat: 46.1409, lon: -60.1957 },
  "Portugal:Ponta Delgada": { lat: 37.7395, lon: -25.6685 },
  "Portugal:Madeira": { lat: 32.6475, lon: -16.9090 },
  "UK territory:Gibraltar": { lat: 36.1451, lon: -5.3527 },
  "Spain:Motril": { lat: 36.7452, lon: -3.5208 },
  "Spain:Melilla": { lat: 35.2922, lon: -2.9379 },
  "Spain:Barcelona": { lat: 41.3851, lon: 2.1734 },
}

var OPTIONS = [
  // Halifax
  {
    option_id: "hfx_citadel",
    place_name: "Halifax",
    country: "Canada",
    title: "Halifax Citadel National Historic Site",
    kind: "activity",
    lat: 44.6474,
    lon: -63.5804,
    duration_min: 120,
    activity_level: "moderate",
    tags: ["history", "outdoor", "fort", "views"],
    hours_open: "09:00",
    hours_close: "17:00",
    reason: "Historic hilltop fortress with commanding harbour views and live reenactments.",
  },
  {
    option_id: "hfx_waterfront",
    place_name: "Halifax",
    country: "Canada",
    title: "Halifax Waterfront Boardwalk Walk",
    kind: "activity",
    lat: 44.6450,
    lon: -63.5700,
    duration_min: 90,
    activity_level: "low",
    tags: ["scenic", "outdoor", "walk", "maritime"],
    hours_open: "08:00",
    hours_close: "20:00",
    reason: "Brisk scenic seaside boardwalk lined with shops and historic piers.",
  },
  {
    option_id: "hfx_shuckers",
    place_name: "Halifax",
    country: "Canada",
    title: "The Five Fishermen Restaurant",
    kind: "dining",
    lat: 44.6465,
    lon: -63.5740,
    duration_min: 75,
    activity_level: "low",
    tags: ["lunch", "dinner", "seafood", "shellfish", "historic"],
    hours_open: "11:30",
    hours_close: "22:00",
    reason: "Classic downtown maritime restaurant famous for local catches and oysters.",
  },
  {
    option_id: "hfx_wooden_monkey",
    place_name: "Halifax",
    country: "Canada",
    title: "The Wooden Monkey",
    kind: "dining",
    lat: 44.6441,
    lon: -63.5732,
    duration_min: 60,
    activity_level: "low",
    tags: ["lunch", "dinner", "organic", "vegetarian_friendly", "local"],
    hours_open: "11:30",
    hours_close: "21:00",
    reason: "Locally sourced farm-to-table bistro with organic specialties.",
  },

  // Motril
  {
    option_id: "mot_sugar_museum",
    place_name: "Motril",
    country: "Spain",
    title: "Pre-Industrial Sugar Cane Museum",
    kind: "activity",
    lat: 36.7480,
    lon: -3.5180,
    duration_min: 90,
    activity_level: "low",
    tags: ["history", "museum", "indoor", "cultural"],
    hours_open: "10:00",
    hours_close: "14:00",
    reason: "Unique Mediterranean industrial heritage museum showing early sugar processing.",
  },
  {
    option_id: "mot_tapas_el_gato",
    place_name: "Motril",
    country: "Spain",
    title: "Meson El Gato Tapas Bar",
    kind: "dining",
    lat: 36.7445,
    lon: -3.5200,
    duration_min: 60,
    activity_level: "low",
    tags: ["lunch", "tapas", "andalusian", "wine"],
    hours_open: "12:00",
    hours_close: "16:00",
    reason: "Authentic Andalusian tapas bar in the historic centre.",
  },

  // Barcelona
  {
    option_id: "bcn_sagrada",
    place_name: "Barcelona",
    country: "Spain",
    title: "Basilica de la Sagrada Familia",
    kind: "activity",
    lat: 41.4036,
    lon: 2.1744,
    duration_min: 150,
    activity_level: "moderate",
    tags: ["architecture", "gaudi", "indoor", "must_see"],
    hours_open: "09:00",
    hours_close: "18:00",
    reason: "Gaudi's world-famous architectural masterpiece.",
  },
  {
    option_id: "bcn_park_guell",
    place_name: "Barcelona",
    country: "Spain",
    title: "Park Guell Architectural Park",
    kind: "activity",
    lat: 41.4145,
    lon: 2.1527,
    duration_min: 120,
    activity_level: "high",
    tags: ["outdoor", "views", "gaudi", "scenic"],
    hours_open: "09:30",
    hours_close: "19:30",
    reason: "Vibrant mosaic terraces and panoramic vistas across Barcelona.",
  },
  {
    option_id: "bcn_tapas_cal_pep",
    place_name: "Barcelona",
    country: "Spain",
    title: "Cal Pep Mediterranean Tapas",
    kind: "dining",
    lat: 41.3837,
    lon: 2.1830,
    duration_min: 75,
    activity_level: "low",
    tags: ["lunch", "dinner", "tapas", "seafood", "mediterranean"],
    hours_open: "13:00",
    hours_close: "23:00",
    reason: "Famous Born seafood counter serving freshest daily market tapas.",
  }
]

module.exports = {
  TOWNS: TOWNS,
  OPTIONS: OPTIONS,
  getTownCoords: function (country, placeName) {
    var key = country + ":" + placeName
    return TOWNS[key] || null
  },
  getOptionsForPlace: function (country, placeName) {
    return OPTIONS.filter(function (opt) {
      return opt.country === country && opt.place_name === placeName
    })
  }
}
