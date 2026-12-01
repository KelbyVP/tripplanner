/**
 * Currency rate pack twin (modularity ticket 22).
 * Keep in sync with kit/data/currency_rates/packs/2026.09.1.json via host/tools/sync-currency-rates.mjs
 */
module.exports = {
  "pack_version": "2026.09.1",
  "observed_on": "2026-09-03",
  "symbols": {
    "USD": "$",
    "EUR": "€",
    "GBP": "£",
    "CAD": "$"
  },
  "quotes": {
    "USD": {
      "per_usd": 1
    },
    "EUR": {
      "usd_per_unit": 1.1
    },
    "GBP": {
      "usd_per_unit": 1.25
    },
    "CAD": {
      "per_usd": 1.35
    }
  },
  "tipping": {
    "USD": {
      "taxi": {
        "mode": "percent",
        "percent": 0.15,
        "etiquette": "15-20% standard"
      },
      "dining": {
        "mode": "percent",
        "percent": 0.18,
        "etiquette": "18-20% standard"
      }
    },
    "EUR": {
      "taxi": {
        "mode": "round_up",
        "etiquette": "Round up to the next euro/pound"
      },
      "dining": {
        "mode": "percent",
        "percent": 0.1,
        "etiquette": "5-10% for good table service; discretionary"
      }
    },
    "GBP": {
      "taxi": {
        "mode": "round_up",
        "etiquette": "Round up to the next euro/pound"
      },
      "dining": {
        "mode": "percent",
        "percent": 0.1,
        "etiquette": "5-10% for good table service; discretionary"
      }
    }
  }
}
