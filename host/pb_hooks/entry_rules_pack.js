/**
 * Entry rules pack twin (Brief 03 PR1).
 * Keep in sync with kit/data/entry_rules/packs/2026.09.1.json via host/tools/sync-entry-pack.mjs
 */
module.exports = {
  "pack_version": "2026.09.1",
  "observed_on": "2026-08-11",
  "disclaimer": "Checklist data for planning. Not legal advice. Verify official sources before travel.",
  "deadline_modes": [
    "area_exit",
    "first_regime_entry",
    "trip_end",
    "trip_start",
    "trip_start_minus_days"
  ],
  "check_kinds": [
    "curator_recheck",
    "passport_issue_date_needed",
    "passport_valid_on_entry",
    "passport_validity_rule",
    "process_awareness",
    "regime_checklist",
    "travel_auth"
  ],
  "passport_check_kinds": [
    "passport_valid_on_entry",
    "passport_validity_rule",
    "passport_issue_date_needed"
  ],
  "emit_conditions": [
    "issue_date_missing"
  ],
  "non_regime_countries": [
    "USA"
  ],
  "prepare_display": {
    "non_regime_countries": [
      "USA"
    ],
    "passport": {
      "country_label": "Multiple",
      "requirement_type": "Passport",
      "chip_label": "6-month rule",
      "months_after_trip_end": 6,
      "valid_status": "valid",
      "needed_status": "action_needed",
      "detail_template": "Passport must be valid until {date} (6 months after trip end)"
    },
    "fallback": {
      "requirement_type": "Visa/ETA",
      "status": "action_needed",
      "chip_label": "Check entry",
      "details": "Verify entry requirements.",
      "country_codes": []
    },
    "regimes": [
      {
        "id": "canada",
        "match_countries": [
          "Canada"
        ],
        "country_codes": [
          "CA"
        ],
        "requirement_type": "Visa/ETA",
        "by_nationality": {
          "US": {
            "status": "exempt",
            "chip_label": "eTA exempt",
            "details": "US citizens are exempt from Canada eTA. Confirm on official IRCC pages."
          }
        },
        "non_us_eta": {
          "status": "action_needed",
          "chip_label": "eTA needed",
          "details": "Check Canada entry documents (eTA)."
        }
      },
      {
        "id": "schengen",
        "match_countries": [
          "Austria",
          "Belgium",
          "Bulgaria",
          "Croatia",
          "Czechia",
          "Czech Republic",
          "Denmark",
          "Estonia",
          "Finland",
          "France",
          "Germany",
          "Greece",
          "Hungary",
          "Iceland",
          "Italy",
          "Latvia",
          "Liechtenstein",
          "Lithuania",
          "Luxembourg",
          "Malta",
          "Netherlands",
          "Norway",
          "Poland",
          "Portugal",
          "Romania",
          "Slovakia",
          "Slovenia",
          "Spain",
          "Sweden",
          "Switzerland"
        ],
        "country_codes": [
          "AT",
          "BE",
          "BG",
          "HR",
          "CZ",
          "DK",
          "EE",
          "FI",
          "FR",
          "DE",
          "GR",
          "HU",
          "IS",
          "IT",
          "LV",
          "LI",
          "LT",
          "LU",
          "MT",
          "NL",
          "NO",
          "PL",
          "PT",
          "RO",
          "SK",
          "SI",
          "ES",
          "SE",
          "CH"
        ],
        "requirement_type": "Visa/ETA",
        "default": {
          "status": "action_needed",
          "chip_label": "90/180 rule",
          "details": "Schengen area. Check 90/180 rule and ETIAS (if applicable)."
        }
      },
      {
        "id": "gibraltar",
        "match_countries": [
          "UK territory",
          "Gibraltar"
        ],
        "country_codes": [
          "GI"
        ],
        "requirement_type": "Visa/ETA",
        "default": {
          "status": "action_needed",
          "chip_label": "UK border",
          "details": "Gibraltar entry rules (not Schengen). Verify current rules."
        }
      }
    ]
  },
  "sources": [
    {
      "id": "travel_gc_ca_eta",
      "name": "IRCC - eTA eligibility",
      "url": "https://www.canada.ca/en/immigration-refugees-citizenship/services/visit-canada/eta/eligibility.html",
      "class": "official"
    },
    {
      "id": "eu_ees",
      "name": "EU Entry/Exit System",
      "url": "https://travel-europe.europa.eu/ees_en",
      "class": "official"
    },
    {
      "id": "eu_etias",
      "name": "ETIAS",
      "url": "https://travel-europe.europa.eu/etias_en",
      "class": "official"
    },
    {
      "id": "gibraltar_border",
      "name": "Gibraltar borders / UK guidance",
      "url": "https://www.gibraltarborder.gi/",
      "class": "official"
    }
  ],
  "regimes": [
    {
      "id": "canada",
      "label": "Canada",
      "match_countries": [
        "Canada"
      ],
      "first_entry_only": false,
      "checks": [
        {
          "id": "passport_valid",
          "kind": "passport_valid_on_entry",
          "authority": "check",
          "remediation_days": 42,
          "buffer_days": 14,
          "deadline_mode": "first_regime_entry",
          "title": "Check passport for Canada ports",
          "detail_template": "Carry a valid passport. Verify current IRCC entry rules for your nationality and arrival mode (cruise). Official: {source_url}",
          "source_ids": [
            "travel_gc_ca_eta"
          ]
        },
        {
          "id": "entry_docs",
          "kind": "regime_checklist",
          "authority": "check",
          "for_nationalities": [
            "US"
          ],
          "remediation_days": 3,
          "buffer_days": 7,
          "deadline_mode": "first_regime_entry",
          "title": "Verify Canada entry documents for this cruise",
          "detail_template": "US citizens are generally eTA-exempt; cruise/boat arrivals often do not need eTA. Confirm on official IRCC pages for your documents. Not legal advice. Official: {source_url}",
          "source_ids": [
            "travel_gc_ca_eta"
          ]
        }
      ]
    },
    {
      "id": "schengen",
      "label": "Schengen Area",
      "match_countries": [
        "Austria",
        "Belgium",
        "Bulgaria",
        "Croatia",
        "Czechia",
        "Czech Republic",
        "Denmark",
        "Estonia",
        "Finland",
        "France",
        "Germany",
        "Greece",
        "Hungary",
        "Iceland",
        "Italy",
        "Latvia",
        "Liechtenstein",
        "Lithuania",
        "Luxembourg",
        "Malta",
        "Netherlands",
        "Norway",
        "Poland",
        "Portugal",
        "Romania",
        "Slovakia",
        "Slovenia",
        "Spain",
        "Sweden",
        "Switzerland"
      ],
      "first_entry_only": true,
      "checks": [
        {
          "id": "passport_beyond_exit",
          "kind": "passport_validity_rule",
          "authority": "check",
          "params": {
            "valid_beyond": "area_exit",
            "beyond_days": 0,
            "issued_within_years": 10,
            "emit_mode": "always_until_confirmed"
          },
          "remediation_days": 56,
          "buffer_days": 14,
          "deadline_mode": "first_regime_entry",
          "title": "Confirm Schengen passport rules for this sailing",
          "detail_template": "Confirm validity relative to area exit and issue-date rules on official sources. This task does not assert your passport fails. Official: {source_url}",
          "source_ids": [
            "eu_ees"
          ]
        },
        {
          "id": "passport_issue_date_needed",
          "kind": "passport_issue_date_needed",
          "authority": "check",
          "params": {
            "when": "issued_on_missing_and_rule_needs_it"
          },
          "remediation_days": 7,
          "buffer_days": 7,
          "deadline_mode": "first_regime_entry",
          "title": "Record passport issue date for Schengen checks",
          "detail_template": "Add passport issue date so Schengen issue-age rules can be checked. Official: {source_url}",
          "source_ids": [
            "eu_ees"
          ],
          "emit_when": "issue_date_missing"
        },
        {
          "id": "ees",
          "kind": "process_awareness",
          "authority": "check",
          "params": {
            "name": "EES",
            "note": "Biometric registration at first Schengen entry (this itinerary: Ponta Delgada)."
          },
          "remediation_days": 0,
          "buffer_days": 14,
          "deadline_mode": "first_regime_entry",
          "title": "Prepare for EES biometrics at first Schengen entry",
          "detail_template": "EES biometric registration may apply at first Schengen entry. Verify: {source_url}",
          "source_ids": [
            "eu_ees"
          ]
        },
        {
          "id": "etias",
          "kind": "travel_auth",
          "auth_code": "ETIAS",
          "authority": "unknown",
          "for_nationalities": [
            "US"
          ],
          "params": {
            "enforcement_note": "Scheduled last quarter 2026; enforcement reported not strict until spring 2027. Verify before this sailing."
          },
          "remediation_days": 14,
          "buffer_days": 14,
          "deadline_mode": "first_regime_entry",
          "title": "Verify ETIAS status before Schengen entry",
          "detail_template": "ETIAS policy is in flux. Verify current status before Schengen entry. Not legal advice. Official: {source_url}",
          "source_ids": [
            "eu_etias"
          ]
        }
      ]
    },
    {
      "id": "gibraltar",
      "label": "Gibraltar",
      "match_countries": [
        "UK territory",
        "Gibraltar"
      ],
      "first_entry_only": true,
      "checks": [
        {
          "id": "entry_rules",
          "kind": "regime_checklist",
          "authority": "check",
          "remediation_days": 7,
          "buffer_days": 7,
          "deadline_mode": "first_regime_entry",
          "title": "Check Gibraltar entry rules (not Schengen)",
          "detail_template": "Gibraltar is not Schengen. Verify current entry rules. Official URL may be empty until curator fills it.",
          "source_ids": [
            "gibraltar_border"
          ]
        }
      ]
    }
  ],
  "trip_meta_checks": [
    {
      "id": "pre_departure_verify",
      "kind": "curator_recheck",
      "authority": "check",
      "remediation_days": 3,
      "buffer_days": 3,
      "deadline_mode": "trip_start_minus_days",
      "deadline_offset_days": 14,
      "title": "Re-check official entry pages before departure; bump pack if needed",
      "traveler_slot": "system",
      "source_ids": [
        "eu_ees",
        "travel_gc_ca_eta"
      ],
      "detail_template": "Re-check official entry pages before departure; bump pack if needed. Checklist only; not legal advice. Official: {source_url}"
    }
  ]
}
