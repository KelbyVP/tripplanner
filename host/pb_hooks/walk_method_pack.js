/**
 * Walk method pack twin (walk minutes as pipeline output).
 * Keep in sync with kit/data/walk_methods/packs/2026.08.1.json via host/tools/sync-walk-methods.mjs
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
    },
    "pier-to-centre-geo-2026.08": {
      "label": "cruise berth to town centre, by great-circle geometry",
      "kind": "deterministic",
      "assumptions": [
        "an unhurried adult walking pace of 4.5 km/h, the same pace the asked method assumes",
        "the berth a large cruise ship is assigned, named per port in the berths table below",
        "town centre means the first street a visitor would call the centre, not a single landmark",
        "a route factor of 1.3 over the great-circle line, the middle of the published 1.2-1.4 range for walking street networks; a cruise pier is a dead-end spur with one exit gate, so a port whose walk rounds a harbour basin comes out short rather than long",
        "distances are carried at km_decimals places, and the minutes are derived from those rounded distances rather than from full precision, so the basis sentence states the arithmetic that actually ran; at 2 places the quantum is 10 m, which is under a sixth of a walking minute and far inside the berth-position confidence the table already declares"
      ],
      "constants": {
        "earth_radius_km": 6371.0088,
        "walk_speed_kmh": 4.5,
        "route_factor": 1.3,
        "taxi_speed_kmh": 25,
        "taxi_overhead_min": 4,
        "tender_policy": "exclude",
        "km_decimals": 2
      },
      "tender_note": "tender_policy is 'exclude' and no tender_allowance_min is curated, so a berth row marked tender:true fails closed with a named error rather than being derived. The marking is not the curator's to forget: tools/sync-walk-methods.mjs refuses any berth row that does not declare tender true or false, so an unmarked anchorage cannot ship as pier geometry. Time in a tender queue is a ship-operations number, not a geometry one: it depends on the number of tenders in the water, the number of passengers ashore and the hour of the day, none of which this method holds. Inventing an allowance would put back exactly the unsourced minute count this method replaces. To derive a tender port, curate tender_allowance_min here and set tender_policy to 'allowance'; the derivation then adds it to both the walk and the taxi leg and says so in the basis, stating the pace minutes and the allowance separately so the sentence still redoes to itself. The allowance must be at least one minute: zero would derive a tender port whose basis reads word for word like a docked pier's. None of the nine ports the Escape calls at is a tender call.",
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
  "berths": {
    "source_note": "Reconciled from two independent coordinate passes on 2026-08-24, then audited against the assumption sentence on the same day. 18 of 22 pairs agreed within 200 m. The four that did not are resolved by a named feature and recorded in confidence: Madeira's berth is the Gare Maritima Internacional rather than the mid-mole midpoint, because that is where passengers leave the pier; Motril's berth is the Muelle del Dique on draught grounds (the Muelle de Poniente is 6.4 m and cannot float a ship drawing 8.5 m); Melilla's berth is the Espigon Nordeste, the only placement with a length argument for a 326 m ship. Motril and Melilla stay low: where along an 860 m quay a ship lies is not known here. New York and Barcelona carry no row on purpose - eligibleDays filters embark and disembark days, so a row for either would be data nothing can reach. The audit moved three centres that were landmark squares rather than the first street a passenger would call the centre, each of which inflated its walk: Halifax from Grand Parade to Barrington at Spring Garden (579 m nearer, 25 min to 17), Madeira from Praca do Municipio to Avenida Arriaga at the Zarco monument (234 m, 15 to 11), Palma from Placa Major to the foot of the Born at Placa de la Reina (523 m, 47 to 38). All three got in through a 'civic-square convention' this note used to cite, which had also been written into the deterministic method's own assumption line - it read 'the named civic square or street corner in the berths table', so the sentence described the table instead of constraining it. That line is now the asked method's sentence verbatim, and validatePack refuses a pack whose methods word it two different ways. The six unmoved rows already satisfied the sentence; the convention only changed the answer where it was wrong.",
    "ports": [
      {
        "country": "Canada",
        "place_name": "Halifax",
        "berth_label": "Pier 22, Halifax Seaport",
        "berth_lat": 44.6379,
        "berth_lon": -63.5646,
        "centre_label": "Barrington Street at Spring Garden Road",
        "centre_lat": 44.643,
        "centre_lon": -63.5747,
        "km": 0.98,
        "tender": false,
        "confidence": "high"
      },
      {
        "country": "Canada",
        "place_name": "Sydney NS",
        "berth_label": "Joan Harriss Cruise Pavilion berth, 74 Esplanade (quay face west of the pavilion)",
        "berth_lat": 46.1421,
        "berth_lon": -60.2007,
        "centre_label": "Charlotte Street at Dorchester Street",
        "centre_lat": 46.1409,
        "centre_lon": -60.1957,
        "km": 0.408,
        "tender": false,
        "confidence": "medium"
      },
      {
        "country": "Portugal",
        "place_name": "Ponta Delgada",
        "berth_label": "Portas do Mar cruise quay (south berthing face)",
        "berth_lat": 37.7383,
        "berth_lon": -25.6618,
        "centre_label": "Portas da Cidade, Praca Goncalo Velho Cabral",
        "centre_lat": 37.7395,
        "centre_lon": -25.6685,
        "km": 0.604,
        "tender": false,
        "confidence": "medium"
      },
      {
        "country": "Portugal",
        "place_name": "Madeira",
        "berth_label": "Molhe da Pontinha north face at the Gare Maritima Internacional",
        "berth_lat": 32.6423,
        "berth_lon": -16.9105,
        "centre_label": "Avenida Arriaga at the Zarco monument",
        "centre_lat": 32.6475,
        "centre_lon": -16.909,
        "km": 0.595,
        "tender": false,
        "confidence": "medium"
      },
      {
        "country": "UK territory",
        "place_name": "Gibraltar",
        "berth_label": "Gibraltar Cruise Terminal, Western Arm of the North Mole",
        "berth_lat": 36.1476,
        "berth_lon": -5.3658,
        "centre_label": "Grand Casemates Square",
        "centre_lat": 36.1451,
        "centre_lon": -5.3527,
        "km": 1.209,
        "tender": false,
        "confidence": "high"
      },
      {
        "country": "Spain",
        "place_name": "Motril",
        "berth_label": "Muelle del Dique, Puerto de Motril-Granada (inner face of the main breakwater)",
        "berth_lat": 36.715,
        "berth_lon": -3.518,
        "centre_label": "Plaza de Espana, Motril",
        "centre_lat": 36.7452,
        "centre_lon": -3.5208,
        "km": 3.367,
        "tender": false,
        "confidence": "low"
      },
      {
        "country": "Spain",
        "place_name": "Melilla",
        "berth_label": "Espigon Nordeste II/III, Puerto de Melilla",
        "berth_lat": 35.2947,
        "berth_lon": -2.9285,
        "centre_label": "Plaza de Espana, Melilla",
        "centre_lat": 35.2922,
        "centre_lon": -2.9379,
        "km": 0.897,
        "tender": false,
        "confidence": "low"
      },
      {
        "country": "Spain",
        "place_name": "Ibiza",
        "berth_label": "Dic de Botafoc cruise quay, Estacion Maritima Ibiza-Botafoc",
        "berth_lat": 38.9083,
        "berth_lon": 1.4515,
        "centre_label": "Passeig de Vara de Rey",
        "centre_lat": 38.9093,
        "centre_lon": 1.4337,
        "km": 1.544,
        "tender": false,
        "confidence": "medium"
      },
      {
        "country": "Spain",
        "place_name": "Palma de Mallorca",
        "berth_label": "Moll de Ponent cruise terminals, north berthing face",
        "berth_lat": 39.5546,
        "berth_lon": 2.6288,
        "centre_label": "Passeig del Born at Placa de la Reina",
        "centre_lat": 39.5687,
        "centre_lon": 2.6466,
        "km": 2.188,
        "tender": false,
        "confidence": "medium"
      }
    ]
  },
  "contingency": {
    "walk": 0,
    "taxi": 5
  },
  "default_buffer_min": 15
}
