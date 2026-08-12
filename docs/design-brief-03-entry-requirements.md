# Design: Brief 03 — Visa and Entry Requirements

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 03 (visa / entry requirements) |
| **Project** | TripPlanner — Android (Qt/QML/C++), PocketBase, offline-first |
| **Author** | Design agent (for Kelby, `kelbyvp@gmail.com`) |
| **Date** | 2026-08-11 |
| **Revised** | 2026-08-11 (review round 2 — party algorithm, emit vs fitness, meta FCM scope, pack sync required) |
| **Status** | Draft |
| **Depends on** | Brief 01 (access foundation), Brief 02 (documents + reminder engine + FCM) — both complete |
| **Reference trip** | Norwegian Escape, 2026-09-26 → 2026-10-12, reservation `65851725` |
| **Gate today** | `PASS migrations 4/4 collections 30/30 ruled assertions 39/39` |

This document locks authority, sources, offline contract, Escape coverage, update path, money, and how entry plugs into the Brief 02 task engine. It is detailed enough that `docs/build-brief-03-*.md` can be written largely by transcription.

**Build Brief 03 offline note (v1):** offline = last synced entry **tasks**, not on-device re-eval of the rule pack.

---

## Overview

Brief 02 built a pure reminder evaluator, standing document watches, trip-relative prompts, task upsert, FCM delivery with generic lock-screen text, and Escape absolute deadlines as seed data. It explicitly deferred **visa and entry-requirement data sourcing** (`docs/build-brief-02-documents-and-reminders.md` §8).

Brief 03 finishes product-spec §4 for this sailing: entry prompts driven by **itinerary countries + traveler nationality + curated rules**, not only document expiry. The design keeps absolute country facts and regime rules as **versioned data**, runs them through the **existing pure-evaluator → tasks → FCM pipeline**, and uses **conservative authority wording** (checklist + official-source verify — never legal advice).

**Default stance (locked):** curated, versioned entry-rule pack + Escape seed. No live scrapers. No paid aggregators unless Kelby later approves money. Server-side evaluation remains authoritative; offline devices show synced tasks.

---

## Background & Motivation

### Current state (Brief 02)

| Piece | Path / behavior |
|---|---|
| Pure evaluator | `pb/pb_hooks/reminders_lib.js` — `evaluate({ travelers, documents, trips, today })` |
| Concern collapse | Dedup on `concern_key`; earliest `fire_date` wins |
| Standing watches | `watch:{documentId}:{offset}` via `watchConcernKey` |
| Trip relative prompts | `buildRelativeTripPrompts` — check-in, card notice, cash order from `start`/`end` only |
| Passport trip prompts | `buildPassportTripPrompts` — reuses watch keys so trip + standing collapse; **notice `source` is `"trip"`** after evaluate (concern_key stays `watch:…`) |
| Cron | `reminders.pb.js` — `15 6 * * *` UTC → `reminders_eval_lib.runEvaluation` |
| Delivery | `tools/deliver-notices.mjs` — generic FCM text only (also hard-coded in `fcm-send.mjs`, `finish-fcm.mjs`, `README.md`) |
| Escape absolute dates | `tools/seed-escape-deadlines.mjs` — data, not hook constants |
| Gate | `tools/verify.ps1` — one PASS/FAIL line, fail-closed parse |
| Scope on trip prompts | Today: `scope_id: asId(trip.scope_id \|\| trip.scope \|\| pr.scope_id)` — trip wins when set |

`days` already carry `country` (`pb_migrations/002_collections.js`). Escape ports live in `tests/fixtures/reference-trip-data.js` (`DAY_DEFS`). Travelers have no nationality field. Documents have kinds `passport | visa | boarding_pass | insurance | other` but no issuance date. Tasks `source` is `trip | watch` only. `tasks.concern_key` max length **200** (migration 003). Index `idx_tasks_concern` is a **partial UNIQUE** index (`WHERE concern_key != ''`) from migration `006_unique_concern_key.js` (empty keys may repeat). Dedup remains find-then-save in `upsertTask`, with unique-conflict retry on create race.

### Pain points Brief 03 must close

1. **Three entry regimes on one sailing** (product-spec §9.7): Canada, Schengen (first entry Ponta Delgada), Gibraltar (not Schengen).
2. **Passport validity is not only “expires soon.”** Schengen patterns include validity beyond area exit and “issued within last ten years.” Standing watches cover expiry offsets; they do not evaluate regime fitness.
3. **EES / ETIAS sit on the sailing’s calendar edge.** EES is live (biometric at first Schengen entry). ETIAS is scheduled late 2026 with enforcement reportedly soft until spring 2027 — verify, do not hardcode certainty.
4. **Authority and liability.** The app must not present curated checklists as government rulings.
5. **Money and maintenance.** Owner rule: no spend without approval; implementers must not invent scrapers or paid APIs by default.

### Why this is still priority 1 pre-departure

Product-spec §17.3 ranks “Document and entry prompts” first. Brief 02 finished documents. Escape sails **2026-09-26**. Entry checks that need weeks of remediation (visa, passport reissue) lose value every day they stay unprompted.

---

## Goals & Non-Goals

### Goals

1. Produce **due tasks** for Escape entry concerns through the existing evaluator / upsert / FCM path.
2. Ship a **versioned, curated rule pack** for regimes needed by Escape (and a clean extension path for later trips).
3. Bind rules to **itinerary countries** (from `days.country`) and **traveler nationality**.
4. Use **conservative authority language** in task titles, in-app copy, and seed notes.
5. Keep evaluation **pure** (no DB/network/clock inside pure functions); pass `today` into `evaluate` only; `buildEntryPrompts` does **not** take or use `today`.
6. Cover **expected / edge / error** tests; extend `tools/verify.ps1` with honest assertion counts.
7. Seed Escape-specific verification checklist items (EES, ETIAS status-as-of date) as data with `observed_on`.

### Non-Goals (out of Brief 03)

- Phone UI beyond what already shows tasks / receives FCM (same as Brief 02).
- Cash planner (next priority after this slice).
- Paid visa APIs, government scrapers, or continuous web refresh bots.
- Full world coverage of visa matrices (only Escape regimes + pack structure).
- Vaccination / drug-import rules (later briefs; same pattern may reuse the pack).
- Client-side legal determination or “you are cleared to enter” UX.
- Changing FCM privacy rule (still no nationality, passport numbers, or country details on the lock screen).
- Opening T5 `facts`/`sources` list rules to clients (access-control-contract §7.2 stays).
- On-device re-eval of the rule pack (v1 offline = synced tasks only).
- Delivery allowlist for non-Kelby tokens (ops checklist only; optional later).

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| K1 | **Authority tokens (only these three): `check` \| `likely` \| `unknown`.** Checklist + verify official source. Never “required by law” as app assertion. Do **not** use synonym `check_official`. | Liability; policies change; one enum for pack, tasks, brief. |
| K2 | **Source of truth: versioned rule pack in repo + Escape seed.** Not live APIs, not scrapers. | Owner forbids unapproved spend; Escape needs reliable offline tasks now; data-not-branches matches Brief 02. |
| K3 | **Offline: tasks are the offline surface.** Devices show last synced tasks. Pack version stamps on notices. Mid-sea pack updates are irrelevant for pre-departure entry work. **v1 does not require pack-on-device.** | Offline-first without forcing T5 client reads or dual evaluators in v1. |
| K4 | **Escape coverage in scope:** Canada entry docs (not false eTA for US cruise), Schengen first entry, Gibraltar, EES awareness, ETIAS verify-before-sail. | Product-spec §9.7; IRCC: US citizens exempt from eTA; cruise/boat arrivals generally do not need eTA. |
| K5 | **Update path: human curator (Kelby) via PR + seed/re-eval.** Daily cron re-evaluates; pre-departure checklist task forces a human verify pass near sail. | No money, no scraper; Escape needs one trusted refresh before 2026-09-26. |
| K6 | **Money: default no paid APIs.** | Explicit owner constraint. |
| K7 | **Same task engine.** New pure builder `buildEntryPrompts`; new `source: "entry"`; `concern_key` prefix `entry:`; FCM stays generic. | Collapse, delivery, notice_log, confirm/dismiss already work. Separate checklist UI would fork state. |
| K8 | **Passport expiry watches stay on `watch:` keys.** Entry *regime fitness* uses `entry:` keys (linked to `document_id` when known). Dual tasks are accepted when both due; titles stay distinct. | Different worries; confirm paths must not cross-suppress. |
| K9 | **Nationality on `travelers` (ISO 3166-1 alpha-2).** Rules select by nationality; missing nationality yields a meta entry task, not silent skip. | Without nationality the pack cannot choose auth paths. |
| K10 | **Absolute Escape ports stay in seed/fixture data; hooks stay free of Escape calendar hardcodes.** | Same discipline as `seed-escape-deadlines.mjs` + integration tests that forbid Escape dates in relative builders. |
| K11 | **Traveler×trip scoping (locked).** Entry prompts only for travelers in the **trip party set** for that trip (see § Traveler set). Never all travelers × all trips. | Prevents outsider/Clint fan-out and wrong FCM recipients. |
| K12 | **Task scope precedence (locked).** `evaluate` uses `pr.scope_id \|\| trip.scope_id \|\| trip.scope`. Entry prompts set `pr.scope_id` to personal document scope when known, else trip scope. | Today trip always wins; entry needs personal scopes for T2 docs / FCM fan-out control. |
| K13 | **Metadata pass-through required.** `authority`, `pack_version`, `detail` flow prompt → evaluate notice → `noticeToTaskFields` / `applyNoticeToRecord` → task row. | Offline UI and pack staleness depend on them. |
| K14 | **Confirm stamp primary gate: `concern_key` starts with `watch:`.** Do **not** require `source === "watch"` alone (trip passport prompts use `source=trip` + `watch:` keys). Entry never stamps. | Preserves Brief 02 confirm; blocks entry false-stamp. |

---

## Proposed Design

### High-level architecture

```mermaid
flowchart TB
  subgraph data [Versioned data]
    Pack["entry_rules pack JSON\npack_version + regimes"]
    Days["days.country per trip"]
    Trav["travelers.nationality"]
    Docs["documents passport/visa"]
    Party["trip party travelers only"]
  end

  subgraph pure [Pure layer — test exhaustively]
    Pipeline["buildTripPromptBundle shared"]
    Build["buildEntryPrompts(...)"]
    Eval["evaluate(...)"]
  end

  subgraph server [PocketBase]
    Cron["cron 06:15 UTC\nreminders_eval_lib"]
    Tasks["tasks rows\nsource=entry"]
    Deliver["deliver-notices.mjs\nFCM generic text"]
  end

  subgraph device [Android offline]
    Sync["Synced tasks only"]
    UI["Task list / confirm"]
  end

  Pack --> Build
  Days --> Build
  Trav --> Build
  Docs --> Build
  Party --> Build
  Build --> Pipeline
  Pipeline --> Eval
  Eval --> Cron
  Cron --> Tasks
  Tasks --> Deliver
  Tasks --> Sync
  Sync --> UI
```

### Design principle (matches Brief 02)

```
fire_date = deadline − remediation_days − buffer_days
```

Entry checks are prompts with remediation duration. The number is data on the rule, not a code branch. **`buildEntryPrompts` does not filter by `today`.** Due/not-due gating stays solely in `evaluate` (so seed and cron share prompt sets; only `today` changes the due subset).

### Authority model

Every rule and every emitted notice carries an **authority level**. Enum is closed:

| Level | Meaning | Example wording (in-app task title / `detail`) |
|---|---|---|
| `check` | App raises a checklist item; traveler must confirm against an official source | "Check Canada entry documents for this cruise" |
| `likely` | Curated pack says this usually applies for this nationality + regime + mode; still verify | (reserved for real likely cases — **not** US eTA on Escape cruise) |
| `unknown` | Policy is in flux or not encoded; force human research | "Verify ETIAS status before Schengen entry" |

**Forbidden:**

- “You are required to obtain X” as a legal statement without `check`/`likely` framing.
- Document numbers, nationality codes, or passport expiry dates in **FCM** text.
- Presenting the pack as a government feed.
- Synonym tokens (`check_official`, etc.) in pack, schema, or brief.

**Allowed:**

- In-app `detail` (after open): regime id, official URL from pack, `observed_on`, `pack_version`, disclaimer.
- **FCM (locked):** body/title = `"Something needs your attention"` for **every** source. In-app `title` may be specific.

### Source of truth: entry-rule pack

**Location (repo):**

```
data/entry_rules/
  packs/
    2026.08.1.json          # immutable version snapshot
  README.md                 # curator notes: how to bump, official links to re-check
```

**Locked load approach:**

1. Canonical human-editable JSON under `data/entry_rules/packs/{version}.json`.
2. Checked-in twin `pb/pb_hooks/entry_rules_pack.js` that `module.exports = { ... }` the same content.
3. **Required:** `tools/sync-entry-pack.mjs` is checked in with PR1 and wired into `tools/verify.ps1`. The gate **fails** if JSON and JS diverge on `pack_version` + content hash. A pure-test-only equality check is acceptable only as a temporary stand-in if the sync script is not yet runnable in CI, but PR1 must still land the script file and a failing gate path — drift must never be silent.
4. Pure code: `pb/pb_hooks/entry_rules_lib.js`.

**Canada eTA facts (locked for Escape pack content):**

Official IRCC rules (verify links in pack sources):

- **U.S. citizens are exempt from eTA** and must carry proper identification (e.g. valid U.S. passport).
- For many visa-exempt nationals, eTA is an **air** requirement; arrival by **cruise ship / boat** generally does **not** require an eTA.
- Escape is New York → Halifax by ship; production seed nationality for Kelby and Jill is **US** (Q2 locked).

Therefore the pack **must not** emit a `likely` “US needs Canada eTA” task for this sailing. Structure may still support `CA_eTA` for **other** nationalities / air mode later via `for_nationalities` + optional `arrival_modes` filter.

**Pack schema (concrete, corrected):**

```json
{
  "pack_version": "2026.08.1",
  "observed_on": "2026-08-11",
  "disclaimer": "Checklist data for planning. Not legal advice. Verify official sources before travel.",
  "sources": [
    {
      "id": "travel_gc_ca_eta",
      "name": "IRCC — eTA eligibility",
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
      "url": "",
      "class": "official"
    }
  ],
  "regimes": [
    {
      "id": "canada",
      "label": "Canada",
      "match_countries": ["Canada"],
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
          "source_ids": ["travel_gc_ca_eta"]
        },
        {
          "id": "entry_docs",
          "kind": "regime_checklist",
          "authority": "check",
          "for_nationalities": ["US"],
          "remediation_days": 3,
          "buffer_days": 7,
          "deadline_mode": "first_regime_entry",
          "title": "Verify Canada entry documents for this cruise",
          "detail_template": "US citizens are generally eTA-exempt; cruise/boat arrivals often do not need eTA. Confirm on official IRCC pages for your documents. Not legal advice. Official: {source_url}",
          "source_ids": ["travel_gc_ca_eta"]
        }
      ]
    },
    {
      "id": "schengen",
      "label": "Schengen Area",
      "match_countries": ["Portugal", "Spain"],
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
          "source_ids": ["eu_ees"]
        },
        {
          "id": "passport_issue_date_needed",
          "kind": "passport_issue_date_needed",
          "authority": "check",
          "params": { "when": "issued_on_missing_and_rule_needs_it" },
          "remediation_days": 7,
          "buffer_days": 7,
          "deadline_mode": "first_regime_entry",
          "title": "Record passport issue date for Schengen checks",
          "source_ids": ["eu_ees"]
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
          "source_ids": ["eu_ees"]
        },
        {
          "id": "etias",
          "kind": "travel_auth",
          "auth_code": "ETIAS",
          "authority": "unknown",
          "for_nationalities": ["US"],
          "params": {
            "enforcement_note": "Scheduled last quarter 2026; enforcement reported not strict until spring 2027. Verify before this sailing."
          },
          "remediation_days": 14,
          "buffer_days": 14,
          "deadline_mode": "first_regime_entry",
          "title": "Verify ETIAS status before Schengen entry",
          "source_ids": ["eu_etias"]
        }
      ]
    },
    {
      "id": "gibraltar",
      "label": "Gibraltar",
      "match_countries": ["UK territory", "Gibraltar"],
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
          "source_ids": ["gibraltar_border"]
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
      "traveler_slot": "system"
    }
  ]
}
```

**Optional later (not Escape US cruise):** a `CA_eTA` check with `for_nationalities` excluding `US`, and `arrival_modes: ["air"]` only — structure reserved; omit from active Escape pack rows until needed.

**Country matching:** normalize `days.country` with a small pure map in `entry_rules_lib.js`:

| Fixture / seed string | Regime match keys |
|---|---|
| `Canada` | canada |
| `Portugal` | schengen |
| `Spain` | schengen |
| `UK territory` | gibraltar |
| `Gibraltar` | gibraltar |
| `USA` / empty / sea | no regime |

Empty official URL on a source must **not** throw; `detail` still says verify. Gibraltar may ship with an empty official URL until a curator adds a government page (Q1 resolved).

**DAY_DEFS coverage assertion (required pure test):** for every Escape `DAY_DEFS` row, `normalizeCountry(day.country)` must either map to a known regime key **or** be intentionally empty/sea/`USA` (no regime). A rename of `UK territory` / `Gibraltar` / port country strings that drops Gibraltar or Schengen silently is a gate failure. Pin the exact fixture strings in the test.

Melilla is a later Escape port also in Schengen; we do **not** add a second entry regime for it in Brief 03 (Q3 resolved). First Schengen entry remains Ponta Delgada only. No Melilla branch in hooks. Melilla days that normalize to `schengen` only extend `lastExitDate` for the existing Schengen visit — they must not create a second regime visit.

### Escape coverage matrix (locked)

| Concern | In Brief 03? | Authority | How it appears |
|---|---|---|---|
| Canada passport check | Yes | `check` | `entry` task per party traveler |
| Canada entry-docs verify (US cruise) | Yes | `check` | Confirm IRCC rules; **does not claim eTA required** |
| Canada eTA as “US needs eTA” | **No** | — | Forbidden for US + cruise; pure test asserts absence |
| Schengen passport validity checklist | Yes | `check` | Always emit until confirmed; titles do **not** imply failure |
| Passport issue date missing | Yes | `check` | Distinct checkId `passport_issue_date_needed` when needed |
| First Schengen entry = Ponta Delgada | Yes (days data) | data | Deadline = first Portugal day |
| EES biometrics awareness | Yes | `check` | Process checklist |
| ETIAS | Yes | `unknown` | Verify-before-sail; no required/not-required claim |
| Gibraltar non-Schengen entry | Yes | `check` | Separate regime; empty official URL OK until curator fills |
| Melilla as second Schengen “entry regime” | No | — | Same Schengen visit; first entry stays Ponta Delgada only |
| Full visa matrix non-US | Structure only | — | Pack supports `for_nationalities`; Escape party is US |
| Automated government refresh | No | — | Manual pack bump |

### Traveler set for entry prompts (locked)

`buildEntryPrompts` and cron/seed **must not** iterate every traveler in the database against every trip.

**Trip party set — pinned algorithm for `selectTripParty(trip, travelers, scopes, opts)`:**

```
inputs:
  trip            // has id, scope (trip primary scope id)
  travelers[]     // all traveler records under consideration
  scopes[]        // scope records (need id, members[], optional trip relation)
  opts.allowlistTravelerIds?  // optional explicit ids (seed/ops)

algorithm:
  1. Resolve tripScope = scopes.find(s => asId(s.id) === asId(trip.scope || trip.scope_id))
     memberUserIds = set(asId(u) for u in (tripScope.members || []))

  2. If opts.allowlistTravelerIds is a non-empty array:
       party = travelers whose asId(t.id) is in allowlistTravelerIds
       // Production Escape seed (reservation 65851725): allowlist = Kelby + Jill only
       // Still drop any allowlisted traveler whose traveler.user is NOT in memberUserIds
       // when tripScope is available (belt-and-suspenders against bad seed constants)
       return party

  3. Else (cron / general path) — include traveler T iff BOTH:
       (a) asId(T.user) is in memberUserIds
       (b) travelerScopeId = asId(T.scope || T.scope_id) is either
             - asId(tripScope.id), OR
             - asId(S.id) for some scope S where asId(S.trip) === asId(trip.id)
       return that filtered list

  4. Never include fixture outsider / users outside tripScope.members.
     Empty party → buildEntryPrompts returns [] (no throw).
```

**Documents:** only documents belonging to party travelers are considered for passport linkage.

**Brief 02 note:** `buildPassportTripPrompts(plain, plainDocs)` currently uses every passport; **Brief 03 does not expand that bug.** Entry uses the party filter. Optional follow-up (out of Brief 03 scope unless cheap): filter passport trip prompts the same way — **recommend same party filter in PR3 for passport expand** so FCM does not fan out on outsider passports. If implementer touches that function, apply the same party filter; if not, leave a one-line TODO is **forbidden** — either filter in PR3 or leave untouched with no silent partial fix. **Locked for PR3:** apply the same party filter when calling `buildPassportTripPrompts` (pass filtered docs only).

**Tests:**

- Pure: outsider traveler id in input travelers array but not in party filter input → zero entry keys for that traveler.
- Integration: after reference-trip seed + eval, no `entry:` concern for outsider.

### Deriving regimes from a trip

```js
/**
 * @param {object[]} days  { date, country, kind }
 * @param {object} pack
 * @returns {object[]} regimeVisits { regimeId, firstEntryDate, lastExitDate, countries[] }
 */
function resolveRegimeVisits(days, pack)
```

Algorithm:

1. Sort days by `date`.
2. For each day with a country, map to zero or more regimes via `match_countries` / `normalizeCountry`.
3. For each regime, `firstEntryDate` = earliest day date; `lastExitDate` = latest day date.
4. Sea days with empty country contribute nothing.

Escape fixture expected visits (from `DAY_DEFS`):

| Regime | firstEntryDate | lastExitDate |
|---|---|---|
| canada | 2026-09-28 (Halifax) | 2026-09-29 |
| schengen | 2026-10-04 (Ponta Delgada) | 2026-10-12 (Barcelona) |
| gibraltar | 2026-10-07 | 2026-10-07 |

### Building entry prompts

```js
/**
 * Pure. No DB, no network, no clock. Does NOT take today.
 * @param {object} tripPlain  { id, start, end, scope_id }
 * @param {object[]} days
 * @param {object[]} partyTravelers  already filtered trip party
 * @param {object[]} documents  passports/visas for party only
 * @param {object} pack
 * @returns {object[]} prompts for evaluate() trip.prompts
 */
function buildEntryPrompts(tripPlain, days, partyTravelers, documents, pack)
```

For each party traveler × each matching check (after nationality / mode filters):

| Field | Value |
|---|---|
| `concern_key` | see BNF below |
| `deadline` | from `deadline_mode` |
| `remediation_days` / `buffer_days` | from rule |
| `title` | from rule (specific, in-app; never implies failure unless fitness truly failed and product wants a stronger title later — v1 always neutral for always-emit) |
| `module` | `"entry"` |
| `source` | **`"entry"` required** on every entry prompt |
| `traveler_id` | traveler id (`system` meta uses null traveler) |
| `document_id` | passport id when passport-related and found |
| `scope_id` | **personal scope** of traveler’s passport document when known; else traveler.scope; else trip.scope |
| `authority` | from rule (`check` \| `likely` \| `unknown`) |
| `pack_version` | `pack.pack_version` |
| `detail` | filled from `detail_template` + first source URL (empty URL OK) |
| `offset_days` | 0 |

**Deadline modes:**

| Mode | Deadline |
|---|---|
| `first_regime_entry` | regime first entry date |
| `trip_start` | trip.start |
| `trip_end` | trip.end |
| `trip_start_minus_days` | `addDays(trip.start, -deadline_offset_days)` |
| `area_exit` | regime last exit (rule param, not usual task deadline) |

### Passport validity math (locked)

Product intent: passport must remain valid **through** Schengen area exit day under `beyond_days: 0` (valid on exit day is OK).

Let `exit = lastExitDate`, `beyond = params.beyond_days` (0 for Escape).

**Failure (fitness failed)** when:

```
expires_on < addDays(exit, beyond)
```

With `beyond === 0`: fails only if `expires_on < exit` (i.e. expires **before** exit day).  
If `expires_on === exit`, passport is treated as still valid that day → **does not** count as fitness failure.

**Issued-within rule:** if `issued_within_years` is set and `issued_on` is present:

```
issued_on < addYears(firstEntryDate, -issued_within_years)  → fitness failed for issue-age
```

(Implement `addYears` in pure date helpers carefully; tests pin examples.)

**Emit mode `always_until_confirmed` (locked for Schengen passport_beyond_exit):**

- Always emit the checklist prompt until the task is confirmed/dismissed.
- Title: **"Confirm Schengen passport rules for this sailing"** — must **not** say “Passport fails Schengen.”
- Optional future: second stronger title only when fitness failed — **not in v1**.

**v1 emit vs fitness (locked — do not misread):** for `emit_mode: "always_until_confirmed"`, **`buildEntryPrompts` ignores `passportMeetsRule.ok`.** Fitness failure does **not** suppress the prompt and does **not** change the title in v1. `passportMeetsRule` exists so pure tests can pin the math and so a later brief can fork a stronger title; implementers must not gate Schengen `passport_beyond_exit` emission on `ok`.

**Missing `issued_on`:** emit separate prompt with checkId `passport_issue_date_needed` (not a suffix on another key).

**Dual tasks with Brief 02:** standing/trip `watch:` passport expiry prompts may also exist. Accepted for Brief 03. Titles stay distinct (`Passport validity for this sailing` vs Schengen confirm / Canada passport).

### concern_key BNF (all allowed shapes)

`tasks.concern_key` max **200** characters (migration 003). Budget is ample for ids below.

```
concern_key =
    watch_key
  | entry_regime_key
  | entry_meta_key

watch_key =
  "watch:" documentId ":" offsetDigits
  ; existing Brief 02 — unchanged

entry_regime_key =
  "entry:" tripId ":" regimeId ":" checkId ":" travelerId
  ; regimeId, checkId = [a-z0-9_]+
  ; travelerId = PocketBase id

entry_meta_key =
  "entry:" tripId ":meta:" metaCheckId ":" subject
  ; metaCheckId = "nationality_needed" | "pre_departure_verify" | …
  ; subject = travelerId | "system"
```

| Shape | Example |
|---|---|
| Regime check | `entry:{trip}:canada:entry_docs:{travKelby}` |
| Regime passport | `entry:{trip}:schengen:passport_beyond_exit:{travJill}` |
| Issue date | `entry:{trip}:schengen:passport_issue_date_needed:{travJill}` |
| EES | `entry:{trip}:schengen:ees:{travKelby}` |
| ETIAS | `entry:{trip}:schengen:etias:{travKelby}` |
| Gibraltar | `entry:{trip}:gibraltar:entry_rules:{travKelby}` |
| Nationality missing | `entry:{trip}:meta:nationality_needed:{travClint}` |
| Pre-departure verify | `entry:{trip}:meta:pre_departure_verify:system` |

**Helpers:**

```js
function entryConcernKey(tripId, regimeId, checkId, travelerId) {
  return "entry:" + asId(tripId) + ":" + regimeId + ":" + checkId + ":" + asId(travelerId)
}
function entryMetaConcernKey(tripId, metaCheckId, subject) {
  return "entry:" + asId(tripId) + ":meta:" + metaCheckId + ":" + String(subject)
}
```

**Collapse rules:**

| Pair | Same key? | Result |
|---|---|---|
| Standing passport watch vs entry Schengen validity | No | Two tasks if both due (accepted) |
| Trip passport prompts vs standing watch | Yes (`watch:`) | Unchanged Brief 02 |
| Two entry checks same five-tuple | Yes | Dedup in evaluate |
| Confirm/dismiss | Existing state | `upsertTask` skips `confirmed`/`dismissed` |

### Integration with evaluate / cron / seed

**Shared pure pipeline (required):** both cron and seed call the same function so concern sets match.

```js
// e.g. in entry_rules_lib.js or reminders_lib.js
function buildTripPromptBundle(tripPlain, days, partyTravelers, partyDocuments, pack) {
  var relative = buildRelativeTripPrompts(tripPlain)
  var passport = buildPassportTripPrompts(tripPlain, partyDocuments)
  var entry = buildEntryPrompts(tripPlain, days, partyTravelers, partyDocuments, pack)
  return relative.concat(passport).concat(entry)
}
```

Prompt concat order locked: **relative → passport → entry**. Absolute Escape payment/dining prompts remain seed-only data arrays concatenated **before** or **after** the bundle consistently in seed only (they are not from the pure relative builder). Seed:

```js
prompts: absolutePrompts.concat(buildTripPromptBundle(...))
```

Cron has no absolute Escape array (correct — those stay seed/data). Integration test: for Escape fixture **entry + relative + passport** concern_key sets, seed ⊆ eval (or equal for non-absolute keys). Absolute keys may exist only on seed path unless later moved to data tables.

**`evaluate` trip loop changes (required in PR3):**

```js
// BEFORE (today):
// source: "trip"
// scope_id: asId(trip.scope_id || trip.scope || pr.scope_id)

// AFTER:
source: pr.source || "trip",
scope_id: asId(pr.scope_id || trip.scope_id || trip.scope) || null,
// copy metadata when present:
authority: pr.authority,
pack_version: pr.pack_version,
detail: pr.detail,
```

Also: if `pr.concern_key` starts with `entry:` and `pr.source` is missing, treat as implementer bug — pure unit test fails when `buildEntryPrompts` omits `source: "entry"`. Evaluate may **defensively** set `source: "entry"` when `concern_key` starts with `entry:`, but builders must still set it.

**Scope precedence regression (required):** relative and passport prompts that do **not** set `pr.scope_id` must still resolve to the same scope as Brief 02 after this flip (trip scope when `trip.scope_id || trip.scope` is set). Entry is the path that sets `pr.scope_id` for personal document scopes.

**Notice → task pass-through (required, not optional):**

| Field | `evaluate` notice | `noticeToTaskFields` | `applyNoticeToRecord` |
|---|---|---|---|
| `authority` | yes | yes | yes |
| `pack_version` | yes | yes | yes |
| `detail` | yes | yes | yes |
| `source` | yes | yes | yes |
| `concern_key` | yes | yes | yes |

Integration assert: after eval, `tasks.detail` contains official URL string (or empty-source placeholder text) for at least one Canada/Schengen entry task.

```mermaid
sequenceDiagram
  participant Cron as cron 06:15 UTC
  participant EvalLib as reminders_eval_lib
  participant Bundle as buildTripPromptBundle
  participant Pure as reminders_lib.evaluate
  participant Tasks as tasks collection
  participant FCM as deliver-notices.mjs

  Cron->>EvalLib: runEvaluation(app)
  EvalLib->>EvalLib: load docs, travelers, trips, days, scopes
  EvalLib->>EvalLib: party filter per trip
  EvalLib->>Bundle: buildTripPromptBundle(...)
  Bundle-->>EvalLib: prompts[]
  EvalLib->>Pure: evaluate(today, docs, trips with prompts)
  Pure-->>EvalLib: notices[] with authority/pack_version/detail
  EvalLib->>Tasks: upsert by concern_key filter
  Note over FCM: separate schedule ~06:30
  FCM->>Tasks: due/sent + shouldResend
  FCM->>FCM: generic push only
```

### Schema changes

#### Migration `005_entry_requirements.js`

**1. `travelers`**

| Field | Type | Notes |
|---|---|---|
| `nationality` | text, max 2 | ISO 3166-1 alpha-2, uppercase; optional |

**2. `documents`**

| Field | Type | Notes |
|---|---|---|
| `issued_on` | date, optional | Schengen issue-age rule |
| `issuing_country` | text, max 2, optional | Passport issuing country |

**3. `tasks` — mutate existing SelectField `source` (do not add a second field)**

```js
// pseudo — PocketBase JS migration
const tasks = app.findCollectionByNameOrId("tasks")
const sourceField = tasks.fields.getByName("source") // or iterate fields
// SelectField values become:
sourceField.values = ["trip", "watch", "entry"]
// add new fields:
tasks.fields.add(new SelectField({
  name: "authority",
  required: false,
  maxSelect: 1,
  values: ["check", "likely", "unknown"],
}))
tasks.fields.add(new TextField({ name: "pack_version", required: false, max: 32 }))
tasks.fields.add(new TextField({ name: "detail", required: false, max: 1000 }))
app.save(tasks)
```

Gate: create task with `source: "entry"` succeeds; invalid source value rejected by PB.

**`detail` length:** max **1000** must fit the longest Escape template (disclaimer + official URL + regime note). PR1/PR4 pure or seed smoke test: filled `detail` for Canada entry_docs, Schengen passport confirm, and ETIAS each length <= 1000. If a real template overflows, raise max in migration 005 (document the new max here) — do not silently truncate.

**Down migration:**

- If any row has `source = "entry"`, **refuse down** (throw) or rewrite those rows to `trip` first — prefer **throw** so ops does not orphan silently.
- Then set values back to `["trip","watch"]` and remove new fields.

**4. Access contract inventory**

Update `docs/access-control-contract.md` §5 notes for `travelers`, `documents`, `tasks` as above.

No new collections in v1.

#### Confirm / dismiss semantics for entry

Reuse task `state`: `confirmed` | `dismissed` (+ `dismiss_reason`).

**Stamp `documents.last_confirmed_on` (locked):**

Primary condition is **concern_key**, not source alone:

```js
// reminders_deliver.pb.js — onRecordUpdateRequest for tasks
if (state === "confirmed" && docId) {
  var ckey = String(e.record.get("concern_key") || "")
  if (ckey.indexOf("watch:") === 0) {
    // stamp last_confirmed_on — covers standing watches AND trip passport
    // prompts that reuse watch: keys with source "trip"
  }
  // entry:* never stamps
}
```

**Do not** use `source === "watch"` as the sole gate. Trip-collapsed passport tasks have `source=trip` and `concern_key=watch:…` and **must still stamp**.

**Regression tests (required):**

1. Confirm task `source=trip`, `concern_key=watch:d1:365`, with document → `last_confirmed_on` set.
2. Confirm task `source=entry`, `concern_key=entry:…:passport_beyond_exit:…`, with document → `last_confirmed_on` **unchanged**.

### Seed layout

#### Traveler nationality (reference fixture)

- **Production Escape seed (locked, Q2):** Kelby and Jill both have `nationality: "US"`.
- Tests and fixtures: same — Kelby/Jill `nationality: "US"` for Escape party paths (Canada entry_docs / no eTA-required, ETIAS verify, etc.).
- Clint/Dawnell: absent from production party (Kelby+Jill only); pure tests may include them to assert `nationality_needed` when nationality is missing.

#### Escape entry seed

One entrypoint: extend `tools/seed-escape-deadlines.mjs` to:

1. Load pack; load trip `65851725`, days, party travelers, documents.
2. `absolutePrompts.concat(buildTripPromptBundle(...))`.
3. `evaluate` + upsert.

Absolute Escape payment/dining dates stay data-only in that script.  
`trip_meta_checks.pre_departure_verify` comes from pack via `buildEntryPrompts` (or a tiny pure helper). If pack scheduling is awkward, A1-style absolute seed row may supply the same meta concern_key — prefer pack.

**System meta task ownership (locked for `pre_departure_verify`):**

| Field | Value |
|---|---|
| `concern_key` | `entry:{trip}:meta:pre_departure_verify:system` |
| `traveler_id` | null |
| `document_id` | null |
| `scope_id` | **trip primary scope** (`trip.scope`) |
| FCM / delivery | Same deliver path as other due tasks on that scope. **Ops before real FCM:** only Kelby `push_tokens` on `:8091` (see Security). This meta task is a curator re-check for Kelby — it must not fan out to Jill or outsiders. |
| Confirm stamp | Never stamps documents (`entry:` prefix). |

#### Provenance optional

Admin may write pack sources into T5 `sources`/`facts`. Not required for engine. Clients use task `detail`.

### Offline contract (explicit)

| Asset | On device when offline | When pack changes after download |
|---|---|---|
| Entry **tasks** | Synced rows | Cron re-eval updates non-terminal tasks; confirmed/dismissed preserved |
| Rule pack | **Not required on device for v1** | Next release / future sync |
| Official URLs | In task `detail` at emit time | May go stale; title still says verify |
| Authority / pack_version | On task | Re-eval refreshes open tasks |

**Guarantee:** “If you synced after the last pre-departure eval, you hold the checklist offline.”  
**Not guaranteed:** “Offline device re-derives entry law without tasks.”

Build Brief 03 must state: **v1 offline = last synced entry tasks, not on-device re-eval.**

### Update path

| When | Who | What |
|---|---|---|
| Ongoing | Curator (Kelby) | Bump pack JSON + JS twin; PR; gate green; deploy hooks to SERVER-2019 `:8091` |
| Daily | Cron | Re-eval; upsert open entry tasks |
| ~14 days before start | Meta task | `entry:{trip}:meta:pre_departure_verify:system` |
| Policy shock | Human | Pack bump same day; seed or cron |

No automated scraper.

### Money

| Item | Brief 03 |
|---|---|
| Paid visa aggregators | **No** |
| Paid government API | **No** |
| Firebase | Existing Brief 02 |
| Curator browsing official pages | Free |

---

## API / Interface Changes

### Pure library surface — contracts (required)

File: `pb/pb_hooks/entry_rules_lib.js`

| Export | Inputs | Output | Throws |
|---|---|---|---|
| `loadPack()` | none (embedded module) | pack object | If missing `pack_version` or `regimes` array |
| `normalizeCountry(str)` | country string | regime match key or `""` | never |
| `resolveRegimeVisits(days, pack)` | days[], pack | visits[] | if pack invalid (or rely on loadPack) |
| `selectTripParty(trip, travelers, scopes, opts)` | trip + all travelers + scope records + optional seed allowlist | partyTravelers[] | never (empty party → no entry prompts) |
| `buildEntryPrompts(trip, days, partyTravelers, documents, pack)` | filtered party only | prompts[] each with `source:"entry"`, concern_key, authority, pack_version, detail, scope_id | never for empty party; may throw if trip id missing |
| `buildTripPromptBundle(...)` | same + uses reminders_lib builders | relative+passport+entry prompts | propagates |
| `entryConcernKey(...)` | ids | string | never |
| `entryMetaConcernKey(...)` | ids | string | never |
| `passportMeetsRule(doc, ruleParams, visit)` | passport fields + rule + visit dates | `{ ok: boolean, reasons: string[] }` | never on missing dates (`ok: true` for fitness, missing handled by separate check emit) |
| `ACTIVE_PACK_VERSION` | — | string | — |

**Fire-date filtering remains solely in `evaluate`.** `buildEntryPrompts` always returns full prompt set for the trip; seed/cron pass `today` only into `evaluate`.

### Changes to `reminders_lib.js` (required)

1. Trip loop: `source: pr.source || "trip"`.
2. Trip loop: `scope_id: asId(pr.scope_id || trip.scope_id || trip.scope)`.
3. Copy `authority`, `pack_version`, `detail` from prompt onto notice when present.
4. `noticeToTaskFields`: write those three fields onto the task field bag.
5. Unit tests: mixed prompt sources; `entry:` key without `source:"entry"` from builder fails builder tests; evaluate defensive path covered.

### Changes to `reminders_eval_lib.js` (required)

- Load `days`, group by trip.
- Load scopes/members for party filter.
- Filter documents to party.
- `plain.prompts = buildTripPromptBundle(...)` (no Escape hardcodes).
- `applyNoticeToRecord` sets authority, pack_version, detail.

### Confirm stamp — `reminders_deliver.pb.js` (required)

- Gate: `ckey.indexOf("watch:") === 0` only (see above).
- Regression tests for trip-watch stamp and entry non-stamp.

### FCM strings (all files)

Set generic body to `"Something needs your attention"` in:

- `tools/deliver-notices.mjs`
- `tools/fcm-send.mjs`
- `tools/finish-fcm.mjs`
- `README.md` (any documented example body)

Privacy tests: payload must not contain nationality codes, country names from tasks, or ISO dates from passport fields.

**When:** land FCM string change in **PR3** (with engine wire) so entry tasks never push “A document needs attention.” PR5 still owns brief doc + full file audit.

### Client (future)

Lists tasks with `module == "entry"`; shows `detail` + disclaimer. No new routes in v1.

---

## Data Model Changes

```mermaid
erDiagram
  trips ||--o{ days : has
  trips ||--o{ tasks : "entry tasks"
  travelers ||--o{ documents : holds
  travelers ||--o{ tasks : "per-person entry"
  documents ||--o{ tasks : "optional link"
  travelers {
    string nationality
  }
  documents {
    date expires_on
    date issued_on
    string issuing_country
  }
  tasks {
    string source "trip|watch|entry"
    string concern_key
    string authority
    string pack_version
    string detail
    date fire_date
    string state
  }
```

### Migration strategy

1. `005_entry_requirements.js` with SelectField mutation pattern above.
2. Gate fresh data dir.
3. Production: migrate on `:8091`; seed party nationalities + entry tasks.
4. Down: refuse if any `source=entry` rows remain.

### Seed / fixture updates

| File | Change |
|---|---|
| `tests/fixtures/reference-trip-data.js` | Nationality constants; stable `DAY_DEFS` |
| `tests/fixtures/reference-trip.js` | Write `nationality`; party membership unchanged |
| `tools/seed-escape-deadlines.mjs` | Shared bundle + party allowlist Kelby/Jill |
| `data/entry_rules/...` | Pack |
| `docs/access-control-contract.md` | Inventory |

---

## Alternatives Considered

### A1 — Manual Escape seed only (no pack)

**Reject** as sole approach. Hybrid allowed: pack structure + Escape-only regimes in v1 (locked path). A1 may still supply `pre_departure_verify` as an absolute seed row if pack meta scheduling is awkward — same `entry:…:meta:pre_departure_verify:system` key.

### A2 — Commercial visa API

**Reject** (money, network, liability).

### A3 — Scrape government pages

**Reject** (fragility, ToS, not pure).

### A4 — Separate entry checklist collection

**Reject** (forks engine).

### A5 — T5 facts + client eval

**Defer** post-Escape (T5 not client-readable).

---

## Security & Privacy Considerations

| Threat / concern | Severity | Mitigation |
|---|---|---|
| Nationality personal data | Medium | T1 travelers; never in FCM |
| Passport issue date | Medium | T2 documents; never in FCM |
| Lock-screen destination leak | Medium | Generic FCM only |
| Wrong-scope entry tasks | Medium | Party filter + `pr.scope_id` precedence |
| FCM to non-Kelby | High (owner) | **Ops checklist before real FCM:** zero non-Kelby `push_tokens` on `:8091`. Entry multiplies per-traveler tasks — more important than Brief 02. Delivery allowlist out of Brief 03. |
| False “you need eTA” | High product | Pack forbids US eTA claim on cruise; tests |

---

## Observability

| Signal | Where |
|---|---|
| Cron log | notices written; optional count `source=entry` |
| Tasks | filter `source = "entry"`; inspect `pack_version` |
| notice_log | delivery outcomes |
| Gate | PASS line with full assertion counts |

---

## Rollout Plan

1. PR stack with green `tools\verify.ps1`.
2. Deploy migrations + hooks to SERVER-2019 **8091** only.
3. Seed party nationalities + entry tasks.
4. **Before real FCM:** confirm no non-Kelby `push_tokens` on production.
5. Dry-run deliver, then Kelby-only push.
6. Human pack verify via meta task ~14 days pre-sail.

**Rollback:** prior hooks; leave or delete `source=entry` tasks; migration down only if no entry rows.

### Risk register

| Risk | Severity | Mitigation |
|---|---|---|
| ETIAS flips required | High | `unknown` + meta recheck + pack bump |
| Wrong day.country | Medium | DAY_DEFS tests + normalize map |
| Entry confirm stamps watch | Medium | concern_key `watch:` gate + regression tests |
| Dual passport noise | Low | Accepted; distinct titles |
| Pack/JS drift | Medium | Gate equality |
| All-travelers fan-out | High | Party filter + outsider test |
| Paid API creep | High | Design forbids |

---

## Test Plan

### Pure — `tests/entry/entry_rules.test.js`

| Case | Expect |
|---|---|
| Escape `DAY_DEFS` → canada, schengen, gibraltar | firstEntry 2026-09-28, 2026-10-04, 2026-10-07 |
| US + sea/cruise itinerary | **no** concern with checkId implying CA eTA required; **has** `canada:entry_docs` and `canada:passport_valid` |
| US traveler → EES, ETIAS, Gibraltar present | keys exist |
| Missing nationality | `entry:…:meta:nationality_needed:…` |
| Outsider not in party | zero entry keys for outsider |
| Passport expires before exit | `passportMeetsRule.ok === false` |
| Passport expires **on** exit day | `ok === true` (beyond_days 0) |
| Always-emit Schengen title | neutral “Confirm…”, not “fails” |
| Always-emit ignores fitness | Schengen `passport_beyond_exit` still emitted when `passportMeetsRule.ok === false`; title unchanged |
| DAY_DEFS country coverage | every Escape day country maps or is intentionally no-regime; Gibraltar/Schengen not dropped by rename |
| Longest detail <= 1000 | Canada entry_docs, Schengen confirm, ETIAS filled detail |
| Missing issued_on | `passport_issue_date_needed` key |
| `for_nationalities` excludes | check omitted |
| ETIAS authority | `unknown` |
| Empty Gibraltar URL | no throw; detail still set |
| loadPack missing version | throws |
| buildEntryPrompts omits source | builder test fails |
| evaluate mixed sources | trip vs entry preserved |
| entry: key forces source entry | defensive + builder |
| Metadata on notice | authority, pack_version, detail present |
| Collapse duplicate entry keys | one notice |
| Entry + watch keys both survive | both present |
| concern_key length | each example &lt; 200 |

### Integration

| Case | Expect |
|---|---|
| Seed + eval entry tasks | `source=entry`, detail non-empty when URL present |
| Upsert by concern_key filter | no duplicate open rows (not a UNIQUE index claim) |
| Seed entry keys ⊆ cron/eval keys for non-absolute | shared bundle |
| confirmed entry not reopened | |
| Confirm trip+watch: stamps document | |
| Confirm entry+document: does not stamp | |
| Outsider no entry tasks | |
| create source=entry OK after migration | |
| FCM helpers generic string; no nationality in payload | |
| Relative/passport scope unchanged when `pr.scope_id` omitted | same scope as Brief 02 after precedence flip |
| Meta `pre_departure_verify` | `scope_id` = trip scope; concern subject `system` |
| Pack/JS twin drift | `verify.ps1` fails (sync-entry-pack or equality) |

### Access / gate

- Isolation suite still passes.
- Migrations **5/5**; collections fully ruled (still 30 if no new collections).
- `verify.ps1` includes `tests/entry/**` and pack equality check.

---

## Open Questions

| # | Status | Locked answer |
|---|---|---|
| **Q1** Gibraltar official URL | **Resolved** | Empty official URL is OK for PR1; curator may fill later. The pack can list a government webpage for Gibraltar; we ship without one until someone adds it. |
| **Q2** Production nationality | **Resolved** | Kelby and Jill are both **US** for the production Escape seed (and matching fixtures/tests for that party). |
| **Q3** Melilla | **Resolved** | Ignore Melilla special casing in v1. Melilla is a later Escape port also in Schengen; we do not add a second entry regime for it in Brief 03. First Schengen entry remains Ponta Delgada only. |
| Q4 FCM string | Resolved earlier | `"Something needs your attention"` all sources; land in PR3 |
| Q5 Schengen always-emit | Resolved earlier | Always until confirmed; neutral title |
| Q6 Client pack sync | Deferred | Tasks suffice for Escape; out of Brief 03 |

No open product questions remain for Brief 03 transcription.

---

## References

| Doc / code | Why |
|---|---|
| `docs/product-spec.md` §4, §9.3–9.7, §17.3 | Product requirements; Escape fixture |
| `docs/build-brief-02-documents-and-reminders.md` §8 | Defers visa/entry sourcing |
| `docs/access-control-contract.md` §4–7 | T1–T5; §7.2 facts T5 |
| `docs/HANDOFF.md` | Build order; Escape ports |
| `pb/pb_hooks/reminders_lib.js` | evaluate; watch keys; scope/source today |
| `pb/pb_hooks/reminders_eval_lib.js` | Cron; applyNoticeToRecord; upsert |
| `pb/pb_hooks/reminders_deliver.pb.js` | Confirm stamp path |
| `pb/pb_hooks/reminders.pb.js` | Cron `15 6 * * *` |
| `pb/pb_migrations/003_reminders.js` | source select; concern_key max 200; non-unique index |
| `tools/seed-escape-deadlines.mjs` | Absolute dates as data |
| `tools/deliver-notices.mjs`, `fcm-send.mjs`, `finish-fcm.mjs` | FCM body strings |
| `tools/verify.ps1` | Gate |
| `tests/fixtures/reference-trip-data.js` | `DAY_DEFS` |
| IRCC eTA eligibility | US exempt; land/sea eTA rules |

Architecture claims in Background were re-verified against the tree for this revision.

---

## PR Plan

### PR1 — Entry rule pack + pure library (no migration)

| | |
|---|---|
| **Title** | Add curated entry-rule pack and pure `entry_rules_lib` |
| **Files** | `data/entry_rules/packs/2026.08.1.json`, `data/entry_rules/README.md`, `pb/pb_hooks/entry_rules_pack.js`, `pb/pb_hooks/entry_rules_lib.js`, `tests/entry/entry_rules.test.js`, `tools/verify.ps1`, **`tools/sync-entry-pack.mjs` (required)** |
| **Depends on** | None |
| **Description** | Escape regimes with **corrected Canada rules** (no US eTA-required). Implement party-aware `buildEntryPrompts`, pinned `selectTripParty` algorithm, regime visits, BNF helpers, `passportMeetsRule` (tests only for always-emit checks — emit ignores `ok` in v1). Pure tests use `DAY_DEFS` only (no live PB), including DAY_DEFS country-coverage and detail-length smoke. Assert US+cruise does not emit eTA-required. **Gate must fail on JSON/JS pack drift.** Migrations still 4/4. |

### PR2 — Schema migration 005

| | |
|---|---|
| **Title** | Migration 005 entry fields on travelers, documents, tasks |
| **Files** | `pb/pb_migrations/005_entry_requirements.js`, `docs/access-control-contract.md` |
| **Depends on** | Prefer after PR1 |
| **Description** | Mutate `source` SelectField values to include `entry`; add authority/pack_version/detail; nationality; issued_on. Down refuses if entry rows exist. Gate 5/5 migrations. |

### PR3 — Engine wire + scope/source/metadata + stamp + FCM string

| | |
|---|---|
| **Title** | Wire entry prompts into evaluate/cron; fix stamp and FCM copy |
| **Files** | `reminders_lib.js`, `reminders_eval_lib.js`, `reminders_deliver.pb.js`, `reminders_util.js` as needed, `tools/deliver-notices.mjs`, `tools/fcm-send.mjs`, `tools/finish-fcm.mjs`, `README.md`, tests |
| **Depends on** | PR1, PR2 |
| **Description** | `buildTripPromptBundle`; party filter; `pr.scope_id` precedence; required metadata pass-through; stamp gate on `watch:` only; passport expand uses party docs; meta `pre_departure_verify` uses trip scope. **Cross-cutting UX:** FCM body/title becomes `"Something needs your attention"` for **every** source (trip/watch/entry), not entry-only — call this out in the PR description; it rewrites Brief 02 lock-screen copy. Assert relative/passport prompts that omit `pr.scope_id` still resolve to the same scopes as Brief 02. Full regression tests for Issues 3–6. |

### PR4 — Escape seed + fixtures

| | |
|---|---|
| **Title** | Seed Escape entry tasks; fixture nationality; party allowlist |
| **Files** | `tests/fixtures/reference-trip-data.js`, `reference-trip.js`, `tools/seed-escape-deadlines.mjs` |
| **Depends on** | PR3 |
| **Description** | Production party Kelby+Jill with `nationality: "US"` for both; shared bundle with cron; meta `pre_departure_verify` with trip `scope_id` and subject `system`; seed ⊆ eval for non-absolute keys. |

### PR5 — Build Brief 03 + gate polish + ops checklist

| | |
|---|---|
| **Title** | Build Brief 03 work order; verify polish; FCM ops checklist |
| **Files** | `docs/build-brief-03-entry-requirements.md`, `tools/verify.ps1`, `docs/HANDOFF.md` optional; audit remaining FCM strings |
| **Depends on** | PR3, PR4 |
| **Description** | Transcribe this design. State v1 offline = synced tasks. Rollout: no non-Kelby tokens before real FCM. One-line PASS. |

```mermaid
flowchart LR
  PR1[PR1 pack + pure]
  PR2[PR2 migration 005]
  PR3[PR3 engine + FCM]
  PR4[PR4 Escape seed]
  PR5[PR5 brief + ops]
  PR1 --> PR3
  PR2 --> PR3
  PR3 --> PR4
  PR3 --> PR5
  PR4 --> PR5
```

### Definition of done

- Gate green: migrations 5/5, collections ruled, entry pure + integration pass.
- Escape seed: Canada (passport + entry_docs, **not** false eTA), Schengen (confirm rules, EES, ETIAS verify), Gibraltar, nationality meta when needed.
- Party filter: outsider has no entry tasks.
- Metadata on tasks; stamp regressions green.
- FCM generic; no nationality/country/dates in payload.
- No paid APIs; no scrapers; no temp cruft.

---

*End of design document.*
