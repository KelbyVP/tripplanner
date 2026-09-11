# Design: Brief 21 — Money Destination & Cash Planner UI

| Field | Value |
|---|---|
| **Document** | Product & Technical Design Specification for Build Brief 21 — Money Destination & Cash Planner UI |
| **Project** | TripPlanner — Android + Windows (Qt 6.11 / QML / C++), offline-first |
| **Author** | TripPlanner design team (for Kelby) |
| **Date** | 2026-09-10 |
| **Status** | Draft — Proposed for execution |
| **Depends on** | `docs/app-spec.md` §3.2, §3.4, §4.1, §9.1–§9.3; `docs/product-spec.md` §6.3; `kit/DestinationCatalogue.h`; `client/money/money_view_model.h`; `client/CurrencyConverterService.h`; Brief 16 (Ports), Brief 17 (Pack) |
| **Immediate use** | Destination `money`, tab `money`, shortcut `Ctrl+4`, `--page money` |
| **Numbering** | This brief is **21**. References to other briefs use standard notation (**Brief 16 K15**, **Brief 19 K4**). Key decisions here are **Brief 21 K1–K10**. |

---

## Overview

Money is the fourth destination in TripPlanner (app-spec §4.1: *"What will it cost and what has it cost? — Budget, cash plan, expenses, packages, settle-up"*).

The C++ core calculation engines are already implemented:
1. `MoneyViewModel` (`client/money/money_view_model.h` / `.cpp`): groups ports by currency (EUR, GBP, CAD, USD), calculates port-day counts and estimated cash envelope targets (CAD $120/port day, EUR €75/port day, GBP £100/port day).
2. `CurrencyConverterService` (`client/CurrencyConverterService.h` / `.cpp`): offline triangular currency conversions across USD, EUR, GBP, and country-specific tipping etiquette suggestions (`taxi`, `dining`).

**What this brief delivers:**
The complete user interface and application shell integration for Money:
- Registering `money` in `DestinationCatalogue.cpp` as the fifth navigation tab (`id: "money"`, `destination: "money"`, `ordinal: 4`, shortcut `Ctrl+4`).
- Drawing the Money destination icon primitive in `JillBottomNav` / `NavIcon.qml`.
- Building `MoneyScreen.qml` with three primary cards:
  1. **Port Cash Envelope Breakdown Card** (app-spec §9.2: currency target hero numeral, country/port chips, four advice glyph chips, and expandable stacked breakdown bar).
  2. **Exchange Rate Quick Calculator Card** (offline bidirectional converter between USD, EUR, GBP, CAD).
  3. **Tipping Etiquette Calculator Card** (category selector for taxi/dining, live tip computation, cultural etiquette disclosure).
- Ensuring 100% compliance with `verify-ui.ps1` (word budget ≤ 40 words visible at rest, 99% line coverage floor, width matrix, look-lock support).

---

## Background and motivation

### Who it is for, and when it appears

Kelby, Jill, Clint, and Dawnell on the Norwegian Escape (2026-09-26 → 2026-10-12, New York → Barcelona), calling at ports in the United States (USD), Canada (CAD: Halifax, Sydney NS), Portugal (EUR: Ponta Delgada, Funchal), the United Kingdom / Gibraltar (GBP: Gibraltar), and Spain (EUR: Malaga, Cartagena, Palma, Barcelona).

Before and during port days ashore, travelers need instant answers to three practical questions:
1. *"How much local cash do we need to take off the ship today, and what denominations matter?"*
2. *"How much is this 45 Euro souvenir or taxi fare in US Dollars?"*
3. *"Do we tip the taxi driver or waiter in Spain or Gibraltar, and how much?"*

### Current state

| Piece | State | Location |
|---|---|---|
| Destination table | `money` is in `destinations()` (ordinal 4), but **absent from `tabs()`**. `tabForDestination("money")` returns empty. | `kit/DestinationCatalogue.cpp:35–38`, `kit/DestinationCatalogue.cpp:78–85` |
| Shortcuts | `Ctrl+4` triggers `Actions.destinationFor("nav.money")`, but navigation fails silently because no tab exists in `tabs()`. | `app/qml/AppFrame.qml:97–100`, `kit/ActionCatalogue.cpp:31` |
| Bottom Nav | `JillBottomNav` iterates `Destinations.tabs` (currently 4 tabs: Today, Ports, Pack, Memories). `NavIcon.qml` has no case for `money`. | `app/qml/components/NavIcon.qml` |
| C++ View Model | `MoneyViewModel` is fully implemented and tested. Exposes `totalGbp`, `totalEur`, `hasForeignCashNeeds`, `currencyPlans`. | `client/money/money_view_model.h`, `client/tests/tst_money_view_model.cpp` |
| C++ Converter | `CurrencyConverterService` is fully implemented and tested. Exposes `convert()` and `suggestedTip()`. | `client/CurrencyConverterService.h`, `client/tests/tst_currency_converter.cpp` |
| QML Screen | **Missing.** No `MoneyScreen.qml` exists. `--page money` fails with `unknownPageMessage`. | `client/qml/` |
| CMake Target | `TripPlannerMoney` is a static library, but not registered as a QML module; not linked into `TripPlannerApp`. | `client/CMakeLists.txt:107–114`, `app/CMakeLists.txt:284–289` |

### Pain this brief closes

1. Travelers are currently forced to mental-math exchange rates or use cellular roaming apps while ashore in Ponta Delgada or Cadiz.
2. Tipping culture in Europe (round up small change) differs dramatically from North America (18–20% on card), causing travelers to over-tip or carry awkward amounts of coin.
3. The app currently has a gap in the app-spec §4.1 primary navigation: `Ctrl+4` does nothing, and Money has no UI presence.

### What this is not

- Not a live forex tracker or network scraper. Exchange rates are offline baselines pinned in C++ (app-spec §13.1, `tp_forbid_network`).
- Not a banking integration, credit card sync, or Plaid link.
- Not a merchant point-of-sale terminal or payment processor.
- Not an open ledger for general accounting.

---

## Goals and non-goals

### Goals

1. Wire `money` into `DestinationCatalogue.cpp` as the fifth tab (index 3, preceding `memories` at index 4), unlocking `Ctrl+4` and `--page money`.
2. Draw a clean, primitive-based banknote/coin icon in `NavIcon.qml` for `money`.
3. Create `client/qml/MoneyScreen.qml` conforming to the three-layer pattern (The Answer, `?`, Evidence) and word budget (≤ 40 words at rest).
4. Build the **Port Cash Envelope Card** displaying the currency target ("€180"), port list ("Ponta Delgada, Funchal, Malaga..."), day counts ("👤👤 · 6 days"), 4 glyph chips (`💶 small notes`, `🏦 order early`, `💳 restaurants`, `🪙 round up`), and expandable breakdown bar.
5. Build the **Exchange Rate Quick Calculator Card** with bidirectional USD ↔ EUR/GBP/CAD conversions.
6. Build the **Tipping Etiquette Calculator Card** with service category selection (`taxi`, `dining`) and cultural etiquette disclosure.
7. Support all three layout widths (<600dp compact, 600–1039dp medium, ≥1040dp wide) and look-lock deterministic snapshots.

### Non-goals

- No live HTTP exchange rate updates (offline static rates suffice for cruise planning).
- No expense receipt capture or photo OCR in this brief (deferred to Brief 23 / Expenses module).
- No multi-currency group debt settlement matrix (deferred to Settle-Up module).

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **Money is the fifth tab in `DestinationCatalogue.cpp`, placed at index 3.** Tabs order becomes: `today` (0), `ports` (1), `pack` (2), `money` (3), `memories` (4). `DestinationCatalogue::tabForDestination("money")` returns `"money"`. | Exactly matches app-spec §3.2 wide layout order and §3.4 `Ctrl+1`..`Ctrl+5` sequence. Ends the stub state. |
| **K2** | **QML module `TripPlanner.Money`, home `client/money/`.** Register `TripPlannerMoney` via `qt_add_qml_module` with `URI TripPlanner.Money`. Expose `MoneyViewModel` as QML singleton `Money` (`QML_NAMED_ELEMENT(Money)`, `QML_SINGLETON`). Enhance `MoneyViewModel::recompute()` to populate `portDays`, align symbol property as `currencySymbol`, filter out zero-cash USD from foreign card list, and calculate the 4-part breakdown (`tours`, `taxis`, `tips`, `reserve`). Expose `CurrencyConverterService` as QML singleton `CurrencyConverter` (`QML_NAMED_ELEMENT(CurrencyConverter)`), adding `etiquetteRule(curr, cat)` for the `?` disclosure. `tp_forbid_network` remains strictly enforced. | Follows `TripPlanner.Pack` and `TripPlanner.Ports` architectural precedent. Eliminates model divergence while preserving strict offline sandbox. |
| **K3** | **Three-layer UI hierarchy (app-spec §2.8).** Layer 1: The Answer in Display type ("€180" or "$1.10 = €1.00"). Layer 2: Quiet `?` glyph for 1-sentence explanation. Layer 3: Tap-to-expand in-place breakdown (stacked bar segments for tours, taxis, tips, reserve). | Prevents the screen from looking like an accounting spreadsheet. Answer is instantly legible at a glance. |
| **K4** | **Cash Envelope Card swiping currency rail.** Horizontal swipeable cards grouped by foreign currency (`EUR`, `GBP`, `CAD`). Shows currency symbol, target cash amount, participating ports, traveler count, and 4 glyph chips. | Direct implementation of app-spec §9.2 wireframe. |
| **K5** | **The Four Glyph Chips are fixed visual indicators.** `💶 small notes`, `🏦 order early`, `💳 restaurants`, `🪙 round up`. Tap on any chip opens its 1-sentence guidance under `?`. | Replaces paragraphs of text with 2-word chips, keeping at-rest word count well under the 40-word cap. |
| **K6** | **Offline static conversion rates including CAD.** Pinned rates in `CurrencyConverterService`: 1.00 USD = 0.909 EUR (1 EUR = 1.10 USD); 1.00 USD = 0.80 GBP (1 GBP = 1.25 USD); 1.00 USD = 1.35 CAD (1 CAD = 0.74 USD). Triangular conversions route via USD baseline. No network calls. | Fixes missing CAD rates in `CurrencyConverterService.cpp`. Cruise ships at sea lack reliable internet; offline baselines provide predictable travel budgeting without roaming charges. |
| **K7** | **Primitive geometric icon in `NavIcon.qml`.** Rectangular banknote with rounded corners and centered inner coin circle (`icon.dest === "money"`). Drawn strictly with `Rectangle` primitives. | Avoids platform font tofu / missing emoji boxes. Renders consistently across Windows, Android, and Linux. |
| **K8** | **Word budget enforcement and `word_budget_check.py` mechanical gate.** Satisfies app-spec §2.8 (≤ 40 words visible at rest on screen). In addition, mechanically integrates with `client/tools/word_budget_check.py`: increment `CHROME_BUDGET` from 23 to 24 to budget the new `"Money"` tab in `DestinationCatalogue::tabs()`. Whitelist all new `Money.*` and `CurrencyConverter.*` binds in `CHROME` / `CONTENT`. Forbid unbudgeted raw `text: "..."` literals in `MoneyScreen.qml` by driving labels through ViewModels or visual glyphs. Empty copy: `Money.emptyLine` (**"No foreign cash needed"**). | Satisfies both app-spec §2.8 screen word ceiling and `verify-ui.ps1` automated gate check without red regressions. |
| **K9** | **Responsive 3-width layout.** Compact (<600dp): single scrollable column. Medium (600–1039dp): 2-column card layout (Cash plan left, Calculators right). Expanded (≥1040dp): 3-pane integration. | Satisfies app-spec §3.1 breakpoint requirements. |
| **K10** | **TDD first with coverage floor ≥ 99%.** Every new QML property and C++ method is exercised in tests before PR merge. Look-lock fixture injected via `--look-lock` flag. | Adheres to `CLAUDE.md` and Practicum operational rules. |
| **K11** | **Scope isolation and access control contract (`access-control-contract.md` §3.3 / line 312).** Cash planning and expense reconciliation default to couple Scope B (Kelby & Jill), not shared trip Scope A. Each couple/stateroom manages their own cash envelope and expenses; group settle-up aggregates across scopes per access control template T1/T2. Top bar reflects active scope (`Scope B`). | Prevents cross-stateroom budget data leakage and adheres to authoritative access control rules. |
| **K12** | **Design tokens and 5-skin contrast rules (`contrast_check.py`).** All visual elements bind to `TripPlanner.Skin` tokens (`Skin.ink`, `Skin.kraft`, `Skin.card`, `Skin.navy`, `Skin.muted`, `Skin.penRed`, `Skin.rule`, `Skin.ok`, `Skin.warn`, `Skin.alert`). In `plain` skin, color alone must not carry meaning (every status pairs a glyph and number/word). All foreground/background combinations pass the 4.5:1 body / 3:1 large text contrast floor across all five skins (`programme`, `port`, `deck`, `night_ashore`, `plain`). | Guarantees sunlight legibility on piers and passes the automated contrast gate. |

---

## Proposed design

### Architecture & Data Flow

```
+-------------------------------------------------------------+
|                      ITripRepository                        |
|   (Provides DayRow list: country, kind, portName, date)     |
+------------------------------+------------------------------+
                               |
                               v notifier().changed
+-------------------------------------------------------------+
|                      MoneyViewModel                         |
|   (QML Singleton: Money)                                    |
|   - totalEur, totalGbp, hasForeignCashNeeds                 |
|   - currencyPlans: QVariantList                             |
|       [ { currencyCode: "EUR", symbol: "€",                 |
|           estimatedAmount: 450, portDays: 6,                |
|           portNames: ["Ponta Delgada", "Funchal", ...],     |
|           breakdown: { tours: 220, taxis: 110, tips: 60,    |
|                        reserve: 60 } } ]                    |
+------------------------------+------------------------------+
                               |
                               +------------------------+
                               |                        |
                               v                        v
+-------------------------------------+   +------------------------------------+
|          MoneyScreen.qml            |   |     CurrencyConverterService       |
|  - Cash Envelope Breakdown Card     |   |   (QML Singleton: CurrencyConverter|
|  - Exchange Rate Calculator Card    |<--+   - convert(amount, from, to)      |
|  - Tipping Etiquette Card           |   |   - suggestedTip(amt, curr, cat)   |
+-------------------------------------+   +------------------------------------+
```

### UI Wireframe

#### Compact Layout (< 600 dp) — Phone Portrait

```
┌────────────────────────────────────────────────────────┐
│ ⚓ Escape · Day 6                        [Scope B ▾] 🔔 │
├────────────────────────────────────────────────────────┤
│  MONEY & CASH ASHORE                                   │
│                                                        │
│  ┌──────────────────────────────────────────────────┐  │
│  │  PORT CASH ENVELOPES                         ?   │  │
│  │                                                  │  │
│  │   [ 🇵🇹 / 🇪🇸 EUR ]   🇬🇧 GBP       🇨🇦 CAD          │  │
│  │                                                  │  │
│  │         €450                                     │  │
│  │      👤👤 · 6 port days                           │  │
│  │      Ponta Delgada · Funchal · Malaga · Palma   │  │
│  │                                                  │  │
│  │   💶 small notes        🏦 order early           │  │
│  │   💳 cards common       🪙 round up              │  │
│  │                                                  │  │
│  │   ▓▓▓▓▓▓▓▓▓▓▓▓▓▓░░░░░░░░  tap to expand split    │  │
│  │   [ Tours €220 │ Taxis €110 │ Tips €60 │ Rsv €60]│  │
│  └──────────────────────────────────────────────────┘  │
│                                                        │
│  ┌──────────────────────────────────────────────────┐  │
│  │  EXCHANGE RATE                               ?   │  │
│  │   $100.00 USD  =  €90.91 EUR                     │  │
│  │   [ 10 ] [ 50 ] [ 100 ] [ 250 ]    [ ⇄ Swap ]    │  │
│  │   Rate: 1 USD = 0.909 EUR (offline baseline)     │  │
│  └──────────────────────────────────────────────────┘  │
│                                                        │
│  ┌──────────────────────────────────────────────────┐  │
│  │  TIPPING ETIQUETTE                           ?   │  │
│  │   Bill: € 35.00                                  │  │
│  │   [ Taxi 🚖 ]   [ Dining 🍽️ ]                     │  │
│  │                                                  │  │
│  │   Tip:  € 2.00  (Round up to €37.00)             │  │
│  │   "Round up to nearest 1–2 Euro in Spain/Portugal"│  │
│  └──────────────────────────────────────────────────┘  │
│                                                        │
├────────────────────────────────────────────────────────┤
│  Today    Ports    Pack    [Money]    Memories         │
└────────────────────────────────────────────────────────┘
```

#### Medium / Expanded Layout (≥ 600 dp) — Two-Column Grid

```
┌──────────────────────────────────────┬──────────────────────────────────────┐
│  PORT CASH ENVELOPES             ?   │  EXCHANGE CALCULATOR             ?   │
│                                      │                                      │
│  [ EUR ]   GBP    CAD                │   100.00 USD  =  90.91 EUR           │
│                                      │   [ 10 ] [ 50 ] [ 100 ] [ ⇄ ]        │
│        €450                          │                                      │
│     👤👤 · 6 port days               ├──────────────────────────────────────┤
│     Ponta Delgada, Funchal, Malaga   │  TIPPING ETIQUETTE               ?   │
│                                      │                                      │
│   💶 small notes   🏦 order early    │   Bill: € 50.00                      │
│   💳 card common   🪙 round up       │   Service: [ Taxi ] [ Dining ]       │
│                                      │   Suggested Tip: € 5.00 (10%)        │
│   ▓▓▓▓▓▓▓▓▓▓▓▓▓▓░░░░░░░░ (expanded)  │   "10% for good table service;       │
│   Tours €220 · Taxis €110 · Tips €60 │    discretionary, never mandatory"   │
└──────────────────────────────────────┴──────────────────────────────────────┘
```

### QML Property Bindings Contract

| Component | QML Property | Bound C++ Property / Invokable | Purpose |
|---|---|---|---|
| `MoneyScreen` | `showingEmpty` | `!Money.hasForeignCashNeeds` | True if itinerary has no non-USD ports |
| `MoneyScreen` | `emptyLine` | `Money.emptyLine` | Standard 4-word empty copy: *"No foreign cash needed"* |
| `CashEnvelopeCard` | `currencyPlans` | `Money.currencyPlans` | Foreign plans (filtered, non-USD) |
| `CashEnvelopeCard` | `activeTarget` | `plan.estimatedAmount` | Big hero numeral (e.g. `€450`) |
| `CashEnvelopeCard` | `currencySymbol` | `plan.currencySymbol` | Currency glyph (`€`, `£`, `$`) |
| `CashEnvelopeCard` | `portSummary` | `plan.portNames.join(" · ")` | Ports using this currency |
| `CashEnvelopeCard` | `dayCountText` | `plan.portDays + " port days"` | Day count text |
| `CashEnvelopeCard` | `breakdown` | `plan.breakdown` | Map of `{tours, taxis, tips, reserve}` |
| `ConverterCard` | `convertedAmount` | `CurrencyConverter.convert(amt, from, to)` | Converted currency figure (supports USD, EUR, GBP, CAD) |
| `TipCard` | `suggestedTip` | `CurrencyConverter.suggestedTip(amt, curr, cat)`| Recommended tip amount |
| `TipCard` | `etiquetteWhy` | `CurrencyConverter.etiquetteRule(curr, cat)` | Cultural explanation string behind `?` |
| `NavIcon` | `dest === "money"` | Banknote/coin `Rectangle` geometry | Visual navigation icon |

---

## PR Plan

| PR | Scope | Deliverables | Verification Gates |
|---|---|---|---|
| **PR 1** | **Catalogue & Shell Wiring** | Add `money` tab to `kit/DestinationCatalogue.cpp` (`ordinal: 4`, `destination: "money"`). Add `Ctrl+4` (`nav.money`) test in `tst_destination_catalogue.cpp`. Add `money` primitive in `NavIcon.qml`. Wire `AppFrame.qml` to instantiate `moneyPage` loader on `modelData.page === "money"`, and call `Money.refresh()` on tab activate. | `tst_destination_catalogue` PASS; `tst_shell.qml` PASS; nav bar renders 5 tabs cleanly at 320–1920dp. |
| **PR 2** | **C++ Models Extension & QML Module** | Register `TripPlannerMoney` QML module (`URI TripPlanner.Money`) in `client/CMakeLists.txt` and `app/CMakeLists.txt`. Enhance `MoneyViewModel`: add `portDays` and 4-part `breakdown` struct to `currencyPlans`, filter non-foreign USD from plans list, add `emptyLine` getter, and register `QML_NAMED_ELEMENT(Money)` singleton. Enhance `CurrencyConverterService`: add CAD exchange rates (1.35) and `etiquetteRule(curr, cat)` invokable; register `QML_NAMED_ELEMENT(CurrencyConverter)` singleton. | `tst_money_view_model` PASS; `tst_currency_converter` PASS; 99% coverage maintained. |
| **PR 3** | **Port Cash Envelope Card UI** | Implement `client/qml/money/CashEnvelopeCard.qml`. Support swiping between EUR, GBP, CAD. Implement four glyph chips and tap-to-expand stacked split bar (`Skin.ink`, `Skin.card`, `Skin.rule`). | `tst_money_screen.qml` PASS; word budget check PASS; zero gray boxes. |
| **PR 4** | **Exchange Rate & Tip Calculator Cards** | Implement `ExchangeRateCard.qml` and `TipCalculatorCard.qml`. Wire to `CurrencyConverterService`. Support quick steppers, category toggles, and `?` etiquette explanations. All colors from `Skin.*` tokens passing 4.5:1 / 3:1 contrast floor. | Unit tests for conversions and UI steppers; responsive layout verified. |
| **PR 5** | **Integration, Look-Lock & Full Gate Sweep** | Assemble full `MoneyScreen.qml`. Increment `CHROME_BUDGET` from 23 to 24 in `client/tools/word_budget_check.py` for tab `"Money"`; add `Money.*` and `CurrencyConverter.*` binds to `CHROME`/`CONTENT`. Add `--look-lock` fixture for Money (`money-fixture.json`). Run complete `verify-ui.ps1`. | `verify-ui.ps1` PASS: all unit tests PASS, line coverage ≥ 99%, global chrome words = 24 ≤ 24, screen words ≤ 40 words, 5-skin contrast PASS. |

---

## Risks and Controls

| Risk | Severity | Control |
|---|---|---|
| Currency conversion rates fluctuate wildly | Medium | Rates are explicitly labelled as offline baselines for planning purposes. `?` popup clearly states: *"Offline baseline rate. Verify live quotes before commercial exchanges."* |
| Adding 5th tab cramps bottom nav on small phone screens (320 dp) | High | `JillBottomNav` width matrix asserts column widths at 200% font scaling. `NavIcon` dimensions are fixed at 22x20 dp with 12 sp text, verified via `app/tests/qml-matrix/tst_width_matrix.qml`. |
| Word budget check fails due to calculator labels | Medium | Inputs use currency symbols ($ / € / £) and category glyphs (🚖 / 🍽️) instead of verbose word labels. Adheres to app-spec §2.8: *"Field labels are banned where the value carries its own meaning."* |
| Unsynced or empty repository crashes view model | Low | `MoneyViewModel` safely handles null repository and empty day lists, emitting empty plans and showing the drawn empty plate: *"No foreign cash needed"*. |
