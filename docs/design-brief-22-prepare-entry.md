# Design: Brief 22 — Prepare & Pre-Trip Readiness UI

| Field | Value |
|---|---|
| **Document** | Product & Technical Design Specification for Build Brief 22 — Prepare & Pre-Trip Readiness UI |
| **Project** | TripPlanner — Android + Windows (Qt 6.11 / QML / C++), offline-first |
| **Author** | TripPlanner design team (for Kelby) |
| **Date** | 2026-09-10 |
| **Status** | Draft — Proposed for execution |
| **Depends on** | `docs/app-spec.md` §2.8, §3.1, §4.1, §5.4, §8.1–§8.5; `client/prepare/PrepareViewModel.h`; `client/prepare/LuggageBalanceCalculator.h`; `client/prepare/PortClimateAdvisoryService.h`; Brief 17 (Pack) |
| **Immediate use** | Destination `prepare`, `--page readiness`, segmented view inside Prepare |
| **Numbering** | This brief is **22**. References to other briefs use standard notation (**Brief 17 K1**, **Brief 21 K1**). Key decisions here are **Brief 22 K1–K10**. |

---

## Overview

Prepare is the third destination in TripPlanner (app-spec §4.1: *"What must I do before we sail? — Task inbox, documents, entry requirements, health and medication, packing, wardrobe"*).

In Brief 17, packing checklist functionality was built under `client/qml/PackScreen.qml`. However, pre-trip readiness encompasses three critical preparations prior to embarkation:
1. **Entry Requirements & Passport Validity**: Checking 6-month passport validity against the trip end date (Norwegian Escape disembarks in Barcelona on 2026-10-12, requiring passport validity through at least 2027-04-12), Schengen 90/180 rules, Canada eTA rules (and US citizen exemption), and UK Gibraltar rules.
2. **Luggage Allowance & Weigh-In**: Balancing checked bags (airline 23 kg / 50 lb limit) and carry-on bags (10 kg / 22 lb limit) with visual capacity/overweight bars and metric/imperial unit conversion.
3. **Port Weather & Layering Advisory**: Providing October climate baselines across the transatlantic itinerary (temperatures, precipitation probabilities, wind speeds) and recommending apparel layering (shells, fleeces, base layers) to guide packing and day readiness.

The C++ core engines for these are already implemented:
- `PrepareViewModel` (`client/prepare/PrepareViewModel.h` / `.cpp`)
- `LuggageBalanceCalculator` (`client/prepare/LuggageBalanceCalculator.h` / `.cpp`)
- `PortClimateAdvisoryService` (`client/prepare/PortClimateAdvisoryService.h` / `.cpp`)

**What this brief delivers:**
The complete UI for Pre-Trip Readiness, integrated cleanly into the Prepare destination via a top segmented view (`Pack` | `Readiness`) or deep-link `--page readiness`, featuring:
- Country-by-country Entry Requirements Checklist with traveler status faces and 6-month validity countdown.
- Luggage Weigh-in & Balance Card with visual capacity bar, weight toggle, and overweight warning.
- Port Climate & Layering Rail showing October weather baselines and recommended garments for every port call.
- Complete compliance with `verify-ui.ps1` (word budget ≤ 40 words visible at rest, 99% line coverage, responsive width matrix).

---

## Background and motivation

### Who it is for, and when it appears

Kelby, Jill, Clint, and Dawnell preparing for Norwegian Escape (2026-09-26 → 2026-10-12, New York → Barcelona).

During the weeks leading up to departure (and on the flights to New York), travelers face three high-consequence failure modes:
1. **Passport Expiry Disaster**: An airline gate agent denying boarding because a passport expires within 6 months of European Schengen departure (must be valid through at least 2027-04-12).
2. **Airport Repack / Overweight Fees**: Arriving at JFK or Delta/Norwegian check-in with a 54 lb bag, paying $100+ penalty or frantically repacking bags on the terminal floor.
3. **Weather Surprise Ashore**: Arriving in Halifax in late September with only summer clothes during a 45°F (8°C) rainstorm, or having no wind protection on the cliffs of Ponta Delgada.

### Current state

| Piece | State | Location |
|---|---|---|
| C++ Readiness Engine | `PrepareViewModel` evaluates passport 6-month rule against `tripEnd`, Schengen rules, Canada eTA, and Gibraltar rules. Exposes `requirementModel`. | `client/prepare/PrepareViewModel.h`, `client/prepare/PrepareViewModel.cpp` |
| C++ Luggage Calculator | `LuggageBalanceCalculator` calculates bag tare, item weights, limits, remaining allowance, and kg/lb conversions. | `client/prepare/LuggageBalanceCalculator.h`, `client/prepare/LuggageBalanceCalculator.cpp` |
| C++ Climate Service | `PortClimateAdvisoryService` provides October temp baselines, rain probability, wind speed, and layer recommendations. | `client/prepare/PortClimateAdvisoryService.h`, `client/prepare/PortClimateAdvisoryService.cpp` |
| QML Prepare Destination | **PackScreen.qml only.** Currently, `DestinationCatalogue.cpp` binds tab `pack` (`page: "pack"`) to destination `prepare`. No readiness screen exists. | `client/qml/PackScreen.qml`, `kit/DestinationCatalogue.cpp:75–81` |
| Shell Navigation | No way to view entry requirements, luggage balance, or climate advice from the UI. `--page readiness` is unrecognised. | `app/qml/AppFrame.qml` |

### Pain this brief closes

1. Closes the gap between the implemented C++ readiness rules and the visual user interface.
2. Replaces anxiety-inducing government embassy websites with a clear, at-a-glance traveler status card per country.
3. Provides an interactive weigh-in tool before bags are zipped and loaded into the car.
4. Directly informs the wardrobe and packing decisions by surfacing port-by-port October climate realities.

### What this is not

- Not an online visa application agent or government API submission client.
- Not a live digital Bluetooth scale driver.
- Not an hourly live radar or satellite weather app (uses curated historical climate baselines for planning).

---

## Goals and non-goals

### Goals

1. Integrate Pre-Trip Readiness into the Prepare destination (`prepare`) alongside Packing, with seamless switching via a top segmented control (`Pack` | `Ready`) and overlay `--page readiness`.
2. Build the **Entry Requirements Checklist Card** (app-spec §8.3) displaying one card per country, traveler face chips with status glyphs (`✓` / `⚠` / `—`), 6-month passport validity check against 2026-10-12, and 2-word chips (`biometrics on arrival`, `eTA exempt`, `Schengen 90/180`).
3. Build the **Luggage Allowance & Weigh-in Card** displaying checked vs carry-on visual weight bars, overweight warning states, remaining capacity numerals, and a metric/imperial (`kg` ⇄ `lb`) toggle.
4. Build the **Port Weather & Layering Card** displaying a horizontal swipeable rail of the 8 port calls, showing October temperature bands, rain probability badge, wind speed, and apparel layer chips.
5. Obey the three-layer UI pattern: The Answer large and visible, `?` for 1-sentence explanations, tap-to-expand for evidence.
6. Enforce strict word budget (≤ 40 words visible at rest) and verify 100% compliance with `verify-ui.ps1`.

### Non-goals

- No live web calls to embassy websites or live weather APIs (offline-first).
- No OCR scanning of passport photo pages in this brief.
- No editing of government visa regulations by non-owner travelers.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **Prepare houses both Pack and Readiness under a unified container while preserving `PackScreen.qml`.** Destination `prepare` maps to `PrepareScreen.qml` which houses a segmented control (`Pack` · `Readiness`). `PackScreen.qml` remains intact to preserve 100% test compatibility with `tst_pack_screen.qml`. Tab `pack` in `DestinationCatalogue.cpp` remains the base tab; an overlay `readiness` (`overTab: "pack"`) is registered. Launching with `--page readiness` sets initial view to `readiness`. | Preserves existing Brief 17 packing workflows and test suite while cleanly fulfilling app-spec §4.1's multi-module definition of Prepare. |
| **K2** | **Passport 6-Month Rule & Scope Isolation (`access-control-contract.md` §7.3).** Under access control template T2, passports live in personal scopes or couple Scope B. On Kelby's device (Scope B), passport validity against trip end + 6 months (`2027-04-12`) is evaluated for Kelby & Jill. Party-wide clearance for Clint & Dawnell is tracked via the shared Scope A `tasks` entry requirement reminders (`status: "action_needed"` or `"confirmed"`), never via direct cross-scope passport document snooping. | Prevents access-control boundary violations and adheres to legal privacy partitions between staterooms. |
| **K3** | **Country requirement cards ordered chronologically by itinerary.** USA (origin) → Canada (Halifax, Sydney) → Portugal (Ponta Delgada, Funchal) → UK / Gibraltar → Spain (Malaga, Cartagena, Palma, Barcelona). | Matches traveler mental model of the voyage progression. |
| **K4** | **US Citizen Canada eTA exemption clearly marked as `exempt`.** `PrepareViewModel` marks US nationality as `status: "exempt"`, rendering a quiet neutral chip `eTA exempt` rather than alarming travelers with an action task. | Prevents travelers from needlessly paying Canadian visa processing fees. |
| **K5** | **Luggage Weigh-In visual balance bars via QObject wrapper.** Wrap `LuggageBalanceCalculator` as a `QObject` singleton `LuggageCalc` (`QML_NAMED_ELEMENT(LuggageCalc)`) with `Q_INVOKABLE` methods and properties (`checkedWeight`, `carryOnWeight`, `checkedLimit`, `carryOnLimit`). Visual bars fill left-to-right; turn `Skin.warn` at 90% capacity and `Skin.alert` when overweight. Toggle switch for `kg` / `lb` conversions. | Eliminates non-QObject C++ binding defects and instantly visualizes spare packing margin without mental unit arithmetic. |
| **K6** | **Port Climate horizontal rail with layering chips and Q_GADGET binding.** `struct PortClimate` is exposed as a `Q_GADGET` with `Q_PROPERTY`s (or `QVariantMap`), and `PortClimateAdvisoryService` is exposed as a `QObject` (`QML_NAMED_ELEMENT(ClimateAdvisory)`). Uses October baselines: min/max temp, rain probability, wind speed, and 2-word layer glyph chips (`🧥 rain shell`, `🧣 fleece`, `👕 base layer`). | Fixes non-QObject service architecture, connecting itinerary weather to the packing checklist without network calls. |
| **K7** | **The Three Layers (app-spec §2.8 & §5.1).** The Answer is always the largest element (e.g. `✓ Valid`, `18.2 kg`, `Halifax 8°–15°C`). All explanatory sentences and remediation deadlines live strictly behind the `?` glyph popovers. No standing explanation sentences on the screen at rest. | Enforces strict compliance with app-spec §5.1: "The reason never stands on the screen." |
| **K8** | **Zero network link (`tp_forbid_network`).** All calculations and climate baselines are baked into client C++ and kit data packs. No runtime HTTP calls. | The app remains 100% functional at sea or in foreign airports with no mobile service. |
| **K9** | **Word budget enforcement (≤ 40 words visible at rest) and `word_budget_check.py` mechanical gate.** Standing paragraphs and arithmetic are banned. Conditions are represented as 2-word chips (`eTA exempt`, `Schengen 90/180`). At-rest word count drops to ~18 words (well under the 40-word cap). All `Prepare.*`, `LuggageCalc.*`, and `ClimateAdvisory.*` binds are whitelisted in `CHROME`/`CONTENT` sets in `client/tools/word_budget_check.py`. | Satisfies app-spec §2.8 and `verify-ui.ps1` automated word gate. |
| **K10** | **Responsive 3-width layout and look-lock testing.** Compact (<600dp: vertical stack with horizontal climate rail), Medium (600–1039dp: 2-column grid), Expanded (≥1040dp: 3-column dashboard). Look-lock determinism enabled via `--look-lock` with `readiness-fixture.json`. | Satisfies app-spec §3.1 and `verify-ui.ps1` automated gate checks. |
| **K11** | **Design tokens and 5-skin contrast rules (`contrast_check.py`).** All visual elements use `TripPlanner.Skin` tokens (`Skin.ink`, `Skin.kraft`, `Skin.card`, `Skin.navy`, `Skin.muted`, `Skin.penRed`, `Skin.rule`, `Skin.ok`, `Skin.warn`, `Skin.alert`). In `plain` skin, color alone must not carry meaning (every status pairs a glyph and number/word). All foreground/background combinations pass the 4.5:1 body / 3:1 large text contrast floor across all five skins (`programme`, `port`, `deck`, `night_ashore`, `plain`). | Guarantees sunlight legibility on piers and passes the automated contrast gate. |

---

## Proposed design

### Architecture & Data Flow

```
+-------------------------------------------------------------+
|                      ITripRepository                        |
|        (Supplies days, ports, dates, traveler profiles)     |
+------------------------------+------------------------------+
                               |
            +------------------+------------------+
            |                                     |
            v                                     v
+-----------------------------+     +-----------------------------+
|      PrepareViewModel       |     |  PortClimateAdvisoryService |
|  - RequirementListModel:    |     |  - climateForPort(port)     |
|    [ Country, Type, Status, |     |  - recommendedLayers(port)  |
|      Deadline, Details ]    |     +--------------+--------------+
+--------------+--------------+                    |
               |                                   |
               |     +-----------------------------+
               |     |
               v     v
+-------------------------------------------------------------+
|                    PrepareScreen.qml                        |
|   Segmented Switch: [ Pack ]  |  [ Readiness ]              |
|                                                             |
|   [Readiness Sub-View]:                                     |
|   1. EntryRequirementsCard                                 |
|      - Passport 6-month validity bar vs 2027-04-12          |
|      - Country cards (Canada eTA, Schengen, Gibraltar)      |
|   2. LuggageWeighInCard                                     |
|      - LuggageBalanceCalculator (checked & carry-on)        |
|      - kg / lb toggle, overweight alert                     |
|   3. PortClimateRail                                        |
|      - October temp bands, rain prob %, layer chips         |
+-------------------------------------------------------------+
```

### UI Wireframe

#### Compact Layout (< 600 dp) — Phone Portrait

```
┌────────────────────────────────────────────────────────┐
│ ⚓ Escape · Day 1                        [Scope B ▾] 🔔 │
├────────────────────────────────────────────────────────┤
│        [ Pack (24) ]       [ • Readiness ]             │
│                                                        │
│  ENTRY REQUIREMENTS                             ?      │
│  ┌──────────────────────────────────────────────────┐  │
│  │ 📘 PASSPORTS                     ✓ Valid         │  │
│  │    (👤)✓      (👤)✓                              │  │
│  │    Kelby      Jill                               │  │
│  ├──────────────────────────────────────────────────┤  │
│  │ 🇨🇦 CANADA                        [ eTA exempt ]  │  │
│  ├──────────────────────────────────────────────────┤  │
│  │ 🇵🇹 / 🇪🇸 SCHENGEN                 [ 90/180 rule ] │  │
│  ├──────────────────────────────────────────────────┤  │
│  │ 🇬🇮 GIBRALTAR                     [ UK border ]   │  │
│  └──────────────────────────────────────────────────┘  │
│                                                        │
│  LUGGAGE WEIGH-IN                      [ kg │ lb ]     │
│  ┌──────────────────────────────────────────────────┐  │
│  │  CHECKED BAG (Kelby)                18.2 kg  ?   │  │
│  │  ▓▓▓▓▓▓▓▓▓▓▓▓▓▓░░░░                              │  │
│  │                                                  │  │
│  │  CARRY-ON BAG                        7.4 kg  ?   │  │
│  │  ▓▓▓▓▓▓▓▓▓▓▓░░░░░░░                              │  │
│  └──────────────────────────────────────────────────┘  │
│                                                        │
│  PORT CLIMATE & LAYERING                        ?      │
│  ┌──────────┐ ┌──────────┐ ┌──────────┐ ┌──────────┐   │
│  │ Halifax  │ │ Sydney   │ │ Ponta Del│ │ Barcelona│   │
│  │ 8°–15°C  │ │ 7°–14°C  │ │ 16°–21°C │ │ 17°–23°C │   │
│  │ 🌧️ 55%   │ │ 🌧️ 40%   │ │ 💨 25kmh │ │ ☀️ 15%   │   │
│  │ 🧥 shell │ │ 🧥 shell │ │ 🧣 fleece│ │ 👕 base  │   │
│  └──────────┘ └──────────┘ └──────────┘ └──────────┘   │
│                                                        │
├────────────────────────────────────────────────────────┤
│  Today    Ports   [Prepare]   Money    Memories        │
└────────────────────────────────────────────────────────┘
```

#### Medium / Expanded Layout (≥ 600 dp) — Two-Column Grid

```
┌──────────────────────────────────────┬──────────────────────────────────────┐
│  ENTRY REQUIREMENTS              ?   │  LUGGAGE WEIGH-IN        [ kg │ lb ] │
│                                      │                                      │
│  📘 PASSPORTS                ✓ Valid │  CHECKED BAG (Kelby)        18.2 kg  │
│  (👤)✓   (👤)✓                       │  ▓▓▓▓▓▓▓▓▓▓▓▓▓▓░░░░                  │
│  Kelby   Jill                        │                                      │
│                                      │  CARRY-ON BAG                7.4 kg  │
│  🇨🇦 CANADA              [ eTA exempt]│  ▓▓▓▓▓▓▓▓▓▓▓░░░░░░░                  │
│                                      ├──────────────────────────────────────┤
│  🇵🇹 / 🇪🇸 SCHENGEN      [ 90/180 rule]│  PORT CLIMATE & LAYERING         ?   │
│                                      │                                      │
│  🇬🇮 GIBRALTAR          [  UK border ]│  Halifax    8°–15°C  🌧️ 55%  🧥 shell │
│                                      │  Sydney     7°–14°C  🌧️ 40%  🧥 shell │
│                                      │  Ponta Del 16°–21°C  💨 25k   🧣 fleece│
│                                      │  Barcelona 17°–23°C  ☀️ 15%   👕 base  │
└──────────────────────────────────────┴──────────────────────────────────────┘
```

### QML Property Bindings Contract

| Component | QML Property | Bound C++ Property / Invokable | Purpose |
|---|---|---|---|
| `PrepareScreen` | `activeSubTab` | Internal property (`"pack"` \| `"readiness"`) | Segmented switch between Pack and Readiness |
| `PrepareScreen` | `emptyLine` | `Prepare.emptyLine` | Standard empty plate text (*"No entry requirements pending"*) |
| `EntryRequirementsCard` | `model` | `Prepare.requirementModel` | Country requirement rows for the active stateroom scope |
| `EntryRequirementsCard` | `statusGlyph` | `status === "valid" ? "✓" : "⚠"` | Traveler clearance icon |
| `EntryRequirementsCard` | `requirementDetails` | `model.details` | Fact observation date and explanation behind `?` tap |
| `LuggageCard` | `checkedWeight` | `LuggageCalc.totalWeightKg("checked")` | Current checked luggage weight |
| `LuggageCard` | `checkedRemaining`| `LuggageCalc.remainingAllowanceKg("checked")` | Remaining luggage margin (behind `?`) |
| `LuggageCard` | `isCheckedOver` | `LuggageCalc.isOverweight("checked")` | Escalates bar color to `Skin.alert` |
| `LuggageCard` | `isMetric` | User toggle (`true` for kg, `false` for lb) | Selects displayed weight unit |
| `ClimateRail` | `ports` | `ITripRepository::days()` port list | Port call sequence |
| `ClimateRail` | `climateData` | `ClimateAdvisory.climateForPort(portName)` | Oct min/max temp, rain %, wind (Q_GADGET) |
| `ClimateRail` | `layerChips` | `ClimateAdvisory.recommendedLayers(portName)` | Recommended garment layer chips |

---

## PR Plan

| PR | Scope | Deliverables | Verification Gates |
|---|---|---|---|
| **PR 1** | **Prepare View Routing & Shell Container** | Retain `PackScreen.qml` intact. Create `PrepareScreen.qml` housing the persistent segmented switch (`Pack` · `Readiness`). Add overlay `readiness` (`overTab: "pack"`) in `kit/DestinationCatalogue.cpp`. Update `AppFrame.qml` to handle `--page readiness` by passing active sub-view to `PrepareScreen`. | `tst_destination_catalogue` PASS; `tst_pack_screen.qml` PASS; `--page pack` and `--page readiness` resolve correctly. |
| **PR 2** | **C++ Expositions & QML Registration** | Wrap `LuggageBalanceCalculator` as a `QObject` singleton `LuggageCalc` (`TripPlanner.Prepare`). Expose `PortClimate` as `Q_GADGET` and `PortClimateAdvisoryService` as `QObject` singleton `ClimateAdvisory`. Enhance `PrepareViewModel` to evaluate active scope travelers and shared entry requirement tasks, adding singleton registration `QML_NAMED_ELEMENT(Prepare)`. | `tst_prepare_view_model` PASS; unit tests for luggage and climate pass; coverage ≥ 99%. |
| **PR 3** | **Entry Requirements Card UI** | Build `client/qml/prepare/EntryRequirementsCard.qml`. Implement traveler face chips, passport validity indicator, 2-word country condition chips, and explanatory `?` popovers. Zero standing sentences. | `tst_prepare_screen.qml` PASS; word budget ≤ 40 words visible at rest; zero gray boxes. |
| **PR 4** | **Luggage Weigh-In & Climate Rail Cards** | Build `LuggageWeighInCard.qml` (visual balance meters, kg/lb toggle, overweight alerts) and `PortClimateRail.qml` (horizontal weather cards, layer chips). All colors bound to `Skin.*` tokens passing contrast checks. | Responsive layout verified (320–1920dp); kg/lb conversion math tests PASS. |
| **PR 5** | **Integration, Look-Lock & Full Gate Sweep** | Assemble full Readiness sub-view. Add `--look-lock` fixture for pre-trip readiness (`readiness-fixture.json`). Whitelist `Prepare.*`, `LuggageCalc.*`, and `ClimateAdvisory.*` binds in `client/tools/word_budget_check.py`. Run complete `verify-ui.ps1`. | `verify-ui.ps1` PASS: all unit tests PASS, coverage ≥ 99%, global chrome budget PASS, screen word count ≤ 40 words, 5 skins contrast PASS. |

---

## Risks and Controls

| Risk | Severity | Control |
|---|---|---|
| Travel regulations change (e.g. EU ETIAS launch date postponed) | Medium | Requirements are labelled with their fact observation date and explicitly marked as offline advisory. `?` popup states: *"Advisory baseline. Confirm current regulations with official consulate resources."* |
| Airline baggage limits differ by ticket class or carrier | Medium | Weight limits default to standard transatlantic economy (23 kg / 50 lb checked, 10 kg / 22 lb carry-on) and provide a discrete limit adjuster behind the `?` sheet. |
| Segmented switch clutters header on narrow mobile screens (<360 dp) | Low | Segmented button uses compact text (`Pack` · `Readiness`) styled with `Skin.fontSans` at 13 sp with 8 dp padding, fitting comfortably even at 320 dp width. |
| Cold-start performance regression on low-end hardware | Low | `PrepareViewModel` and `PortClimateAdvisoryService` evaluate synchronously in < 2 ms from cached repository days with zero network overhead. |
