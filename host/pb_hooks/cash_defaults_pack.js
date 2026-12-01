/**
 * Cash defaults pack twin (Brief 04).
 * Keep in sync with kit/data/cash_defaults/packs/2026.08.1.json via host/tools/sync-cash-defaults.mjs
 */
module.exports = {
  "pack_version": "2026.08.1",
  "observed_on": "2026-08-12",
  "disclaimer": "Estimates for planning only. Not financial advice. Edit cash plans if your itinerary differs.",
  "default_party_size": 2,
  "home_currency": "USD",
  "default_cash_operator": 40,
  "country_aliases": {
    "gibraltar": "UK territory",
    "uk territory": "UK territory",
    "canada": "Canada",
    "portugal": "Portugal",
    "spain": "Spain",
    "usa": "USA",
    "united states": "USA",
    "united states of america": "USA"
  },
  "countries": {
    "Canada": {
      "currency": "CAD",
      "include_in_bank_order": true,
      "denominations_pref": [
        "20",
        "10",
        "5"
      ],
      "lines": [
        {
          "id": "taxi",
          "category": "taxi",
          "label": "Taxis / local transit",
          "unit": "per_port_day",
          "unit_amount": 40
        },
        {
          "id": "tips",
          "category": "tips",
          "label": "Tips",
          "unit": "per_port_day",
          "unit_amount": 15
        },
        {
          "id": "markets",
          "category": "markets",
          "label": "Markets / small vendors",
          "unit": "per_port_day",
          "unit_amount": 25
        },
        {
          "id": "contingency",
          "category": "contingency",
          "label": "Contingency",
          "unit": "flat",
          "unit_amount": 40
        }
      ],
      "guidance": {
        "where": "Order CAD from your bank before departure. Port ATMs charge fees.",
        "card_vs_cash": "Restaurants often take cards. Taxis and stalls often need cash.",
        "tipping": "Round up in CAD cash.",
        "denom_note": "Prefer small notes. Vendors rarely break a large bill."
      }
    },
    "Portugal": {
      "currency": "EUR",
      "include_in_bank_order": true,
      "denominations_pref": [
        "20",
        "10",
        "5"
      ],
      "lines": [
        {
          "id": "taxi",
          "category": "taxi",
          "label": "Taxis / local transit",
          "unit": "per_port_day",
          "unit_amount": 35
        },
        {
          "id": "tips",
          "category": "tips",
          "label": "Tips",
          "unit": "per_port_day",
          "unit_amount": 12
        },
        {
          "id": "markets",
          "category": "markets",
          "label": "Markets / small vendors",
          "unit": "per_port_day",
          "unit_amount": 30
        },
        {
          "id": "contingency",
          "category": "contingency",
          "label": "Contingency",
          "unit": "flat",
          "unit_amount": 40
        }
      ],
      "guidance": {
        "where": "Order EUR from your bank before departure. Port ATMs charge fees.",
        "card_vs_cash": "Cards common in towns; cash helps for taxis and markets.",
        "tipping": "Round up in EUR cash.",
        "denom_note": "Prefer 20s and 10s."
      }
    },
    "UK territory": {
      "currency": "GBP",
      "include_in_bank_order": true,
      "denominations_pref": [
        "20",
        "10",
        "5"
      ],
      "lines": [
        {
          "id": "taxi",
          "category": "taxi",
          "label": "Taxis / local transit",
          "unit": "per_port_day",
          "unit_amount": 30
        },
        {
          "id": "tips",
          "category": "tips",
          "label": "Tips",
          "unit": "per_port_day",
          "unit_amount": 10
        },
        {
          "id": "markets",
          "category": "markets",
          "label": "Markets / small vendors",
          "unit": "per_port_day",
          "unit_amount": 25
        },
        {
          "id": "contingency",
          "category": "contingency",
          "label": "Contingency",
          "unit": "flat",
          "unit_amount": 20
        }
      ],
      "guidance": {
        "where": "Order GBP from your bank before departure. Some vendors take EUR at a poor rate; plan in GBP.",
        "card_vs_cash": "Tourist sites may take cards; keep GBP for small purchases.",
        "tipping": "Round up in GBP cash.",
        "denom_note": "Prefer small notes."
      }
    },
    "Spain": {
      "currency": "EUR",
      "include_in_bank_order": true,
      "denominations_pref": [
        "20",
        "10",
        "5"
      ],
      "lines": [
        {
          "id": "taxi",
          "category": "taxi",
          "label": "Taxis / local transit",
          "unit": "per_port_day",
          "unit_amount": 30
        },
        {
          "id": "tips",
          "category": "tips",
          "label": "Tips",
          "unit": "per_port_day",
          "unit_amount": 12
        },
        {
          "id": "markets",
          "category": "markets",
          "label": "Markets / small vendors",
          "unit": "per_port_day",
          "unit_amount": 25
        },
        {
          "id": "contingency",
          "category": "contingency",
          "label": "Contingency",
          "unit": "flat",
          "unit_amount": 50
        }
      ],
      "guidance": {
        "where": "Order EUR from your bank before departure (covers Portugal + Spain rollup in bank order).",
        "card_vs_cash": "Restaurants often take cards. Taxis, markets, and beach stalls often need cash.",
        "tipping": "Round up in EUR cash.",
        "denom_note": "Prefer small notes. Vendors rarely break a large bill."
      }
    },
    "USA": {
      "currency": "USD",
      "include_in_bank_order": false,
      "denominations_pref": [
        "20",
        "10",
        "5"
      ],
      "lines": [],
      "guidance": {
        "where": "Home currency — not a foreign bank-order line by default.",
        "card_vs_cash": "",
        "tipping": "",
        "denom_note": ""
      }
    }
  }
}
