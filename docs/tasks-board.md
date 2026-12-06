# Master Tasks Board: TripPlanner Shipping & Release

| Field | Value |
|---|---|
| **Document** | Master Engineering Tasks & Inventory Board (Jira-Board Equivalent) |
| **Project** | TripPlanner — Android (API 33+) + Windows Desktop (Qt 6.8 / C++20 / QML), PocketBase, Offline-First |
| **Voyage Scope** | Norwegian Escape Transatlantic Crossing: New York -> Barcelona (2026-09-26 -> 2026-10-12) |
| **Travelers** | Kelby, Jill, Clint, Dawnell |
| **Status** | Living Inventory / Active Sprint |
| **Last Updated** | 2026-09-10 |

---

## Executive Board Summary

This board is the authoritative inventory of all remaining development, testing, infrastructure, and release tasks required to ship TripPlanner for the September 26, 2026 sailing. 

Every task on this board maps directly to an approved or adversarially reviewed product specification, design brief, architectural decision record (K-decision), or quality gate.

```
+----------------------------------------------------------------------------------------------------+
|                                      TRIPPLANNER RELEASE BOARD                                     |
+---------------------+---------------------+---------------------+----------------------------------+
| BACKLOG / READY     | IN PROGRESS         | IN CODE REVIEW      | DONE / VERIFIED                  |
| (Specs locked)      | (Assigned/Drafting) | (PR Open / Gates)   | (Merged & Tested)                |
+---------------------+---------------------+---------------------+----------------------------------+
| TASK-20-01..05 (InTown)                   | TASK-CORE-01 (Scope)| TASK-CORE-02 (MoneyViewModel)    |
| TASK-21-01..04 (Money UI)                 |                     | TASK-CORE-03 (PrepareViewModel)  |
| TASK-22-01..04 (Prepare UI)               |                     | TASK-CORE-04 (WriteQueue Remote) |
| TASK-23-01..03 (Emergency/Phrasebook UI)  |                     | TASK-CORE-05 (PlanViewModel)     |
| TASK-24-01..04 (Onboarding UI)            |                     | TASK-CORE-06 (RouteMetrics)      |
| TASK-25-01..04 (Android K-8)              |                     | TASK-CORE-07 (PortAgentDir)      |
| TASK-26-01..04 (Server Prod)              |                     | TASK-CORE-08 (CurrencyConverter) |
| TASK-27-01..03 (VoyageStats UI)           |                     | TASK-CORE-09 (LuggageBalance)    |
|                                           |                     | TASK-CORE-10 (ShipClockHorizon)  |
|                                           |                     | TASK-CORE-11 (PortClimateAdv)    |
|                                           |                     | TASK-CORE-12 (PortPhrasebook)    |
|                                           |                     | TASK-CORE-13 (OccasionFilter)    |
|                                           |                     | TASK-CORE-14 (VoyageStatsService)|
+---------------------+---------------------+---------------------+----------------------------------+
```

---

## Spec & Document Index

| Spec Key | Document Link | Title & Scope | Review Status |
|---|---|---|---|
| **Brief 20** | [`docs/design-brief-20-in-town.md`](file:///D:/Projects/TripPlanner/docs/design-brief-20-in-town.md) | In Town: Group Itinerary, Place Windows, Shortlist Scoring & Activity Ballots | User Approved (Cursor) |
| **Brief 21** | [`docs/design-brief-21-money.md`](file:///D:/Projects/TripPlanner/docs/design-brief-21-money.md) | Money Destination & Cash Planner UI, Envelopes, Tip Calculator | Adversarially Reviewed (`review-brief-21-22.md`) |
| **Brief 22** | [`docs/design-brief-22-prepare-entry.md`](file:///D:/Projects/TripPlanner/docs/design-brief-22-prepare-entry.md) | Prepare Destination & Pre-Trip Readiness UI (Passport, ETA/Schengen, Luggage) | Adversarially Reviewed (`review-brief-21-22.md`) |
| **Brief 23** | [`docs/design-brief-23-port-emergency-phrasebook.md`](file:///D:/Projects/TripPlanner/docs/design-brief-23-port-emergency-phrasebook.md) | Port Emergency Directory & Offline Phrasebook Drawer (112/999/911, Port Agents) | Adversarially Reviewed (`review-brief-23-24.md`) |
| **Brief 24** | [`docs/design-brief-24-device-onboarding.md`](file:///D:/Projects/TripPlanner/docs/design-brief-24-device-onboarding.md) | Device Onboarding, 4-Word EFF Invite Redemption & Traveler Pairing | Adversarially Reviewed (`review-brief-23-24.md`) |
| **Brief 25** | [`docs/design-brief-25-android-release-k8.md`](file:///D:/Projects/TripPlanner/docs/design-brief-25-android-release-k8.md) | Android Release Packaging & Physical Device Verification (K-8, API 33+, Keystore) | Adversarially Reviewed (`review-brief-25-26-27.md`) |
| **Brief 26** | [`docs/design-brief-26-server-prod-readiness.md`](file:///D:/Projects/TripPlanner/docs/design-brief-26-server-prod-readiness.md) | Production Server Deployment, Migrations 017-021 & Voyage Seeding | Adversarially Reviewed (`review-brief-25-26-27.md`) |
| **Brief 27** | [`docs/design-brief-27-voyage-stats-memories.md`](file:///D:/Projects/TripPlanner/docs/design-brief-27-voyage-stats-memories.md) | Voyage Statistics & Memories Retrospective UI (Nautical Miles, Countries Visited) | Adversarially Reviewed (`review-brief-25-26-27.md`) |
| **App Spec** | [`docs/app-spec.md`](file:///D:/Projects/TripPlanner/docs/app-spec.md) | TripPlanner Full Application Specification | Authoritative Spec |
| **Product Spec** | [`docs/product-spec.md`](file:///D:/Projects/TripPlanner/docs/product-spec.md) | TripPlanner Product Requirements & Business Rules | Authoritative Spec |
| **ACL Contract** | [`docs/access-control-contract.md`](file:///D:/Projects/TripPlanner/docs/access-control-contract.md) | Offline Access Control, Scope Isolation, Sync Tokens | Authoritative Contract |

---

## 1. Epics & Work Packages

```
Epic EP-01: In Town Activity Selection & Balloting (Brief 20)
Epic EP-02: Money Destination & Cash Planner UI (Brief 21)
Epic EP-03: Prepare & Pre-Trip Readiness UI (Brief 22)
Epic EP-04: Port Emergency Directory & Phrasebook Drawer (Brief 23)
Epic EP-05: Device Onboarding & First-Run Pairing (Brief 24)
Epic EP-06: Android Release Packaging & Device Verification [K-8] (Brief 25)
Epic EP-07: Production Server Readiness & Seeding [K-4, K-5] (Brief 26)
Epic EP-08: Voyage Statistics & Memories Retrospective (Brief 27)
Epic EP-09: Verified C++ Core Services (Foundation Complete)
```

---

### Epic EP-01: In Town Activity Selection & Balloting
*Governing Spec*: [`docs/design-brief-20-in-town.md`](file:///D:/Projects/TripPlanner/docs/design-brief-20-in-town.md)  
*Status*: Ready for Implementation  
*Scope*: Socratic interview, place window calculation, candidate generation channel, voting ballots, shortlist scoring, commit to trip diary.

| Issue ID | Priority | Summary | Target Components | Spec Reference | Status |
|---|---|---|---|---|---|
| **TASK-20-01** | P1 | Implement `InTownFit` and `assembleInTown` kit logic for place window aggregation | `kit/InTownFit.h`, `kit/InTownFit.cpp`, `kit/tests/tst_intown_fit.cpp` | [Brief 20 §K23, K24](file:///D:/Projects/TripPlanner/docs/design-brief-20-in-town.md#L41-L50) | BACKLOG |
| **TASK-20-02** | P1 | Implement Socratic interview preference store & persona vector calculation | `client/intown/InterviewModel.h`, `client/intown/InterviewModel.cpp` | [Brief 20 §K1..K8](file:///D:/Projects/TripPlanner/docs/design-brief-20-in-town.md#L65-L120) | BACKLOG |
| **TASK-20-03** | P1 | Implement Host AI channel integration for shortlist candidate generation | `host/intown/InTownCandidateChannel.cpp`, `host/tools/` | [Brief 20 §K10..K18](file:///D:/Projects/TripPlanner/docs/design-brief-20-in-town.md#L130-L190) | BACKLOG |
| **TASK-20-04** | P2 | Implement `InTownBallotModel` for traveler voting & rank order aggregation | `client/intown/InTownBallotModel.h`, `client/intown/InTownBallotModel.cpp` | [Brief 20 §K28..K32](file:///D:/Projects/TripPlanner/docs/design-brief-20-in-town.md#L280-L330) | BACKLOG |
| **TASK-20-05** | P2 | Implement QML UI overlay `InTownOverlay.qml` & integration with `PortsScreen.qml` | `client/intown/InTownOverlay.qml`, `client/ports/PortsScreen.qml` | [Brief 20 §K35..K44, PR Plan](file:///D:/Projects/TripPlanner/docs/design-brief-20-in-town.md#L400-L510) | BACKLOG |

---

### Epic EP-02: Money Destination & Cash Planner UI
*Governing Spec*: [`docs/design-brief-21-money.md`](file:///D:/Projects/TripPlanner/docs/design-brief-21-money.md)  
*Review Report*: `_work/logs/2026-09-10/review-brief-21-22.md`  
*Status*: Ready for Implementation  
*Scope*: Top-level Money screen, navigation registration (`nav.money`), currency cash envelopes, offline conversion quick card, tip calculator card.

| Issue ID | Priority | Summary | Target Components | Spec Reference | Status |
|---|---|---|---|---|---|
| **TASK-21-01** | P1 | Register Money destination in `DestinationCatalogue.cpp` & `nav.money` action | `kit/DestinationCatalogue.cpp`, `client/tools/word_budget_check.py` | [Brief 21 §K1, K2](file:///D:/Projects/TripPlanner/docs/design-brief-21-money.md#L45-L75) | BACKLOG |
| **TASK-21-02** | P1 | Create `MoneyScreen.qml` with Port Cash Envelopes List (EUR/GBP/CAD) | `client/money/MoneyScreen.qml`, `client/money/EnvelopeCard.qml` | [Brief 21 §K3, K4](file:///D:/Projects/TripPlanner/docs/design-brief-21-money.md#L80-L135) | BACKLOG |
| **TASK-21-03** | P2 | Create Quick Conversion Calculator Card (EUR/USD, GBP/USD, CAD/USD) | `client/money/ConversionCard.qml` | [Brief 21 §K5, K6](file:///D:/Projects/TripPlanner/docs/design-brief-21-money.md#L140-L185) | BACKLOG |
| **TASK-21-04** | P2 | Create Local Tipping Etiquette Calculator Card (taxi rounding vs dining service) | `client/money/TipCalculatorCard.qml` | [Brief 21 §K7, K8](file:///D:/Projects/TripPlanner/docs/design-brief-21-money.md#L190-L240) | BACKLOG |

---

### Epic EP-03: Prepare & Pre-Trip Readiness UI
*Governing Spec*: [`docs/design-brief-22-prepare-entry.md`](file:///D:/Projects/TripPlanner/docs/design-brief-22-prepare-entry.md)  
*Review Report*: `_work/logs/2026-09-10/review-brief-21-22.md`  
*Status*: Ready for Implementation  
*Scope*: Segmented view in Prepare destination, Entry Requirements Checklist (passport 6-mo rule, Schengen 90/180, Canada eTA, UK Gibraltar), Luggage Allowance & Weigh-In card, October Port Climate Layering card.

| Issue ID | Priority | Summary | Target Components | Spec Reference | Status |
|---|---|---|---|---|---|
| **TASK-22-01** | P1 | Add segmented control to `PrepareScreen.qml` (Pack List vs Readiness) | `client/prepare/PrepareScreen.qml` | [Brief 22 §K1, K2](file:///D:/Projects/TripPlanner/docs/design-brief-22-prepare-entry.md#L45-L80) | BACKLOG |
| **TASK-22-02** | P1 | Create Entry Requirements Checklist Card with passport expiry validator | `client/prepare/EntryRequirementsCard.qml` | [Brief 22 §K3, K4](file:///D:/Projects/TripPlanner/docs/design-brief-22-prepare-entry.md#L85-L140) | BACKLOG |
| **TASK-22-03** | P2 | Create Luggage Allowance & Weight Balancer Card (23kg checked, carry-on) | `client/prepare/LuggageBalancerCard.qml` | [Brief 22 §K5, K6](file:///D:/Projects/TripPlanner/docs/design-brief-22-prepare-entry.md#L145-L195) | BACKLOG |
| **TASK-22-04** | P2 | Create October Port Climate & Clothing Layering Advisory Card | `client/prepare/ClimateAdvisoryCard.qml` | [Brief 22 §K7, K8](file:///D:/Projects/TripPlanner/docs/design-brief-22-prepare-entry.md#L200-L250) | BACKLOG |

---

### Epic EP-04: Port Emergency Directory & Phrasebook Drawer
*Governing Spec*: [`docs/design-brief-23-port-emergency-phrasebook.md`](file:///D:/Projects/TripPlanner/docs/design-brief-23-port-emergency-phrasebook.md)  
*Review Report*: `_work/logs/2026-09-10/review-brief-23-24.md`  
*Status*: Ready for Implementation  
*Scope*: Emergency dialer integration (112 Spain/Portugal, 999 Gibraltar, 911 Canada/US), offline port agent address & phone book, localized offline phrasebook drawer (Spanish, Portuguese, French, English).

| Issue ID | Priority | Summary | Target Components | Spec Reference | Status |
|---|---|---|---|---|---|
| **TASK-23-01** | P1 | Add Emergency Action Sheet entry point in `PortsScreen.qml` & `TodayScreen.qml` | `client/ports/PortsScreen.qml`, `client/today/TodayScreen.qml` | [Brief 23 §K1, K2](file:///D:/Projects/TripPlanner/docs/design-brief-23-port-emergency-phrasebook.md#L40-L85) | BACKLOG |
| **TASK-23-02** | P1 | Create `PortEmergencySheet.qml` with 1-tap dialer for local 112/999 and agent phone | `client/ports/PortEmergencySheet.qml` | [Brief 23 §K3, K4](file:///D:/Projects/TripPlanner/docs/design-brief-23-port-emergency-phrasebook.md#L90-L150) | BACKLOG |
| **TASK-23-03** | P2 | Create `PortPhrasebookDrawer.qml` for offline dining, directions & emergency phrases | `client/ports/PortPhrasebookDrawer.qml` | [Brief 23 §K5..K8](file:///D:/Projects/TripPlanner/docs/design-brief-23-port-emergency-phrasebook.md#L155-L230) | BACKLOG |

---

### Epic EP-05: Device Onboarding & First-Run Pairing
*Governing Spec*: [`docs/design-brief-24-device-onboarding.md`](file:///D:/Projects/TripPlanner/docs/design-brief-24-device-onboarding.md)  
*Review Report*: `_work/logs/2026-09-10/review-brief-23-24.md`  
*Status*: Ready for Implementation  
*Scope*: First-run detection, 4-word EFF invite phrase entry UI (`river-nacho-gulp-plywood`), redemption via `DeviceRegisterChannel` to `/api/tp/register`, lowercase platform enum (`"android"`, `"desktop"`), credential storage in `QSettings`.

| Issue ID | Priority | Summary | Target Components | Spec Reference | Status |
|---|---|---|---|---|---|
| **TASK-24-01** | P1 | Implement `OnboardingCoordinator` & first-run credential probe | `client/onboarding/OnboardingCoordinator.h`, `client/onboarding/OnboardingCoordinator.cpp` | [Brief 24 §K1, K2](file:///D:/Projects/TripPlanner/docs/design-brief-24-device-onboarding.md#L45-L95) | BACKLOG |
| **TASK-24-02** | P1 | Create `OnboardingOverlay.qml` with 4-word EFF passphrase input field | `client/onboarding/OnboardingOverlay.qml` | [Brief 24 §K3, K4](file:///D:/Projects/TripPlanner/docs/design-brief-24-device-onboarding.md#L100-L160) | BACKLOG |
| **TASK-24-03** | P1 | Wire `DeviceRegisterChannel` with lowercase platform string & offline error states | `host/DeviceRegisterChannel.cpp`, `client/onboarding/` | [Brief 24 §K5, K6](file:///D:/Projects/TripPlanner/docs/design-brief-24-device-onboarding.md#L165-L215) | BACKLOG |
| **TASK-24-04** | P2 | Add headless CLI bootstrap flag `--invite-phrase <phrase>` for testing & CI | `app/main.cpp`, `client/onboarding/` | [Brief 24 §K9, PR Plan](file:///D:/Projects/TripPlanner/docs/design-brief-24-device-onboarding.md#L240-L280) | BACKLOG |

---

### Epic EP-06: Android Release Packaging & Device Verification [K-8]
*Governing Spec*: [`docs/design-brief-25-android-release-k8.md`](file:///D:/Projects/TripPlanner/docs/design-brief-25-android-release-k8.md)  
*Review Report*: `_work/logs/2026-09-10/review-brief-25-26-27.md`  
*Status*: Ready for Implementation  
*Scope*: Keystore release signing, Gradle build configuration, API 33+ permissions (`READ_MEDIA_IMAGES`), ONNX Runtime offline library loading (`clip_vision_int8.onnx`), physical device verification on phone (`TP_ANDROID_SERIAL`).

| Issue ID | Priority | Summary | Target Components | Spec Reference | Status |
|---|---|---|---|---|---|
| **TASK-25-01** | P1 | Update `build-android.ps1` to produce 4-byte zipaligned & signed release APK | `app/tools/build-android.ps1`, `app/android/build.gradle` | [Brief 25 §K1..K3](file:///D:/Projects/TripPlanner/docs/design-brief-25-android-release-k8.md#L50-L110) | BACKLOG |
| **TASK-25-02** | P1 | Update `AndroidManifest.xml` & C++ runtime permissions for Android 13+ (API 33+) | `app/android/AndroidManifest.xml`, `client/memories/AndroidLibraryScanner.cpp` | [Brief 25 §K4, K5](file:///D:/Projects/TripPlanner/docs/design-brief-25-android-release-k8.md#L115-L170) | BACKLOG |
| **TASK-25-03** | P1 | Verify ONNX Runtime dynamic library bundling and offline model loading | `app/android/build.gradle`, `app/CMakeLists.txt` | [Brief 25 §K6, K7](file:///D:/Projects/TripPlanner/docs/design-brief-25-android-release-k8.md#L175-L220) | BACKLOG |
| **TASK-25-04** | P2 | Execute physical device verification run on ARM64 test phone (Close K-8) | Physical hardware via ADB | [Brief 25 §K8..K10, PR Plan](file:///D:/Projects/TripPlanner/docs/design-brief-25-android-release-k8.md#L225-L310) | BACKLOG |

---

### Epic EP-07: Production Server Readiness & Seeding [K-4, K-5]
*Governing Spec*: [`docs/design-brief-26-server-prod-readiness.md`](file:///D:/Projects/TripPlanner/docs/design-brief-26-server-prod-readiness.md)  
*Review Report*: `_work/logs/2026-09-10/review-brief-25-26-27.md`  
*Status*: Ready for Execution  
*Scope*: PocketBase 0.39.5 on SERVER-2019 (`100.102.12.105:8091`), migrations 017-021 verification, deployment of `pb_hooks/`, seeding full Escape 17-day timeline + walk manifest data, traveler accounts & 4-word invite creation.

| Issue ID | Priority | Summary | Target Components | Spec Reference | Status |
|---|---|---|---|---|---|
| **TASK-26-01** | P1 | Verify PocketBase migrations 017-021 on production `data.db` (Local RDP run) | `SERVER-2019:D:\PocketBase\pb_migrations\` | [Brief 26 §K1, K2](file:///D:/Projects/TripPlanner/docs/design-brief-26-server-prod-readiness.md#L45-L95) | BACKLOG |
| **TASK-26-02** | P1 | Deploy verified `pb_hooks/` to SERVER-2019 & restart service | `SERVER-2019:D:\PocketBase\pb_hooks\` | [Brief 26 §K3, K4](file:///D:/Projects/TripPlanner/docs/design-brief-26-server-prod-readiness.md#L100-L145) | BACKLOG |
| **TASK-26-03** | P1 | Run Norwegian Escape 17-day timeline seed script against production database | `host/tools/seed_escape_timeline.py` | [Brief 26 §K5, K6](file:///D:/Projects/TripPlanner/docs/design-brief-26-server-prod-readiness.md#L150-L200) | BACKLOG |
| **TASK-26-04** | P1 | Seed traveler accounts (Kelby, Jill, Clint, Dawnell) & generate 4-word invite tokens | `host/tools/seed_travelers.py` | [Brief 26 §K7, K8](file:///D:/Projects/TripPlanner/docs/design-brief-26-server-prod-readiness.md#L205-L255) | BACKLOG |

---

### Epic EP-08: Voyage Statistics & Memories Retrospective
*Governing Spec*: [`docs/design-brief-27-voyage-stats-memories.md`](file:///D:/Projects/TripPlanner/docs/design-brief-27-voyage-stats-memories.md)  
*Review Report*: `_work/logs/2026-09-10/review-brief-25-26-27.md`  
*Status*: Ready for Implementation  
*Scope*: Voyage stats card in Memories destination, displaying total nautical miles (3,950+ NM), unique countries (5), sea vs port days breakdown, western/eastern geographic extremes.

| Issue ID | Priority | Summary | Target Components | Spec Reference | Status |
|---|---|---|---|---|---|
| **TASK-27-01** | P1 | Wire `VoyageStatsService` into `MemoriesViewModel` and `app/SessionAttach.cpp` | `client/memories/MemoriesViewModel.h`, `app/SessionAttach.cpp` | [Brief 27 §K1..K3](file:///D:/Projects/TripPlanner/docs/design-brief-27-voyage-stats-memories.md#L40-L90) | BACKLOG |
| **TASK-27-02** | P1 | Create `VoyageStatsCard.qml` showing nautical miles, countries, and day split | `client/memories/VoyageStatsCard.qml` | [Brief 27 §K4..K7](file:///D:/Projects/TripPlanner/docs/design-brief-27-voyage-stats-memories.md#L95-L165) | BACKLOG |
| **TASK-27-03** | P2 | Integrate `VoyageStatsCard` into `MemoriesScreen.qml` with word budget compliance | `client/memories/MemoriesScreen.qml`, `client/tools/word_budget_check.py` | [Brief 27 §K8..K10, PR Plan](file:///D:/Projects/TripPlanner/docs/design-brief-27-voyage-stats-memories.md#L170-L240) | BACKLOG |

---

### Epic EP-09: Verified C++ Core Services (Completed Foundation)
*Status*: Completed & Unit-Tested  
*Scope*: C++ logic, calculation engines, and synchronization primitives completed in previous sprints.

| Issue ID | Summary | Components Implemented | Unit Test Suite | Status |
|---|---|---|---|---|
| **TASK-CORE-01** | Wire `scopeLabel` in `FrameViewModel` to observe active trip | `client/FrameViewModel.h`, `client/FrameViewModel.cpp` | `client/tests/tst_models.cpp` | IN REVIEW |
| **TASK-CORE-02** | Money / Cash Planner core currency grouping ViewModel | `client/money/MoneyViewModel.h`, `client/money/MoneyViewModel.cpp` | `client/tests/tst_money_view_model.cpp` | DONE |
| **TASK-CORE-03** | Prepare & Entry Requirements 6-month passport engine | `client/prepare/PrepareViewModel.h`, `client/prepare/PrepareViewModel.cpp` | `client/tests/tst_prepare_view_model.cpp` | DONE |
| **TASK-CORE-04** | Inbound remote sync merge & watermark in `WriteQueue` | `client/sync/WriteQueue.h`, `client/sync/WriteQueue.cpp` | `client/tests/tst_write_queue.cpp` | DONE |
| **TASK-CORE-05** | Plan & Itinerary destination ViewModel | `client/plan/PlanViewModel.h`, `client/plan/PlanViewModel.cpp` | `client/tests/tst_plan_view_model.cpp` | DONE |
| **TASK-CORE-06** | Route metrics & Haversine walk/taxi service | `features/leave-by/RouteMetricsService.h`, `RouteMetricsService.cpp` | `features/leave-by/tests/tst_route_metrics.cpp` | DONE |
| **TASK-CORE-07** | Port agent offline directory & 112/999 contacts | `client/PortAgentDirectory.h`, `client/PortAgentDirectory.cpp` | `client/tests/tst_port_agent_directory.cpp` | DONE |
| **TASK-CORE-08** | Offline currency converter & tipping etiquette | `client/CurrencyConverterService.h`, `CurrencyConverterService.cpp` | `client/tests/tst_currency_converter.cpp` | DONE |
| **TASK-CORE-09** | Luggage allowance weight & balance calculator | `client/prepare/LuggageBalanceCalculator.h`, `LuggageBalanceCalculator.cpp` | `client/tests/tst_luggage_balance.cpp` | DONE |
| **TASK-CORE-10** | Ship clock horizon & Atlantic timezone change adviser | `client/ShipClockHorizonService.h`, `ShipClockHorizonService.cpp` | `client/tests/tst_ship_clock_horizon.cpp` | DONE |
| **TASK-CORE-11** | October port climate baselines & clothing adviser | `client/prepare/PortClimateAdvisoryService.h`, `PortClimateAdvisoryService.cpp` | `client/tests/tst_port_climate_advisory.cpp` | DONE |
| **TASK-CORE-12** | Offline port phrasebook service (ES, PT, FR, EN) | `client/PortPhrasebookService.h`, `PortPhrasebookService.cpp` | `client/tests/tst_port_phrasebook.cpp` | DONE |
| **TASK-CORE-13** | Schedule occasion category filter & next occasion | `features/today/OccasionFilterService.h`, `OccasionFilterService.cpp` | `features/today/tests/tst_occasion_filter.cpp` | DONE |
| **TASK-CORE-14** | Voyage nautical miles & country summary engine | `client/memories/VoyageStatsService.h`, `VoyageStatsService.cpp` | `client/tests/tst_voyage_stats.cpp` | DONE |

---

## 2. Sprint Execution Plan

The remaining work is divided into 4 sequential execution waves:

### Wave 1: First-Run & Infrastructure Readiness (Target: T-12 Days)
- **Focus**: Enable devices to onboard and connect to production backend.
- **Tasks**:
  1. `TASK-26-01` to `TASK-26-04`: Production server migrations, seeding, and invite generation.
  2. `TASK-24-01` to `TASK-24-04`: Device onboarding UI & 4-word invite redemption.
  3. `TASK-25-01` to `TASK-25-04`: Android release packaging & physical ARM64 device verification (K-8).

### Wave 2: Shore & Transit Essentials (Target: T-8 Days)
- **Focus**: Critical ashore utilities when cellular coverage is absent or expensive.
- **Tasks**:
  1. `TASK-23-01` to `TASK-23-03`: Port Emergency sheet & offline phrasebook drawer.
  2. `TASK-21-01` to `TASK-21-04`: Money destination, cash envelope tracking & tip calculator.
  3. `TASK-22-01` to `TASK-22-04`: Prepare checklist, passport validity, and luggage balance.

### Wave 3: Group In-Town Planning (Target: T-4 Days)
- **Focus**: Collaborative decision making for port days and Barcelona stay.
- **Tasks**:
  1. `TASK-20-01` to `TASK-20-05`: In Town place-window grouping, Socratic interview, host shortlist generation, and ballot voting.

### Wave 4: Retrospective & Polish (Target: T-1 Day)
- **Focus**: Voyage memories, visual polish, and strict word budget enforcement.
- **Tasks**:
  1. `TASK-27-01` to `TASK-27-03`: Voyage statistics card & nautical milestone retrospective.
  2. Final run of `tools/verify.ps1`, `tools/verify-ui.ps1`, and `client/tools/word_budget_check.py`.

---

## 3. Definition of Done & Quality Gates

Every task must satisfy the following criteria before moving to **DONE**:
1. **Spec Alignment**: Strict adherence to the corresponding design brief K-table and PR plan.
2. **Behavioral Testing**: Unit test written and verified green before landing changes.
3. **Gate Compliance**:
   - `powershell -NoProfile -ExecutionPolicy Bypass -File tools/verify.ps1` passes with zero errors.
   - `powershell -NoProfile -ExecutionPolicy Bypass -File tools/verify-ui.ps1` passes with zero errors.
   - `python client/tools/word_budget_check.py` reports <= 24 words visible on chrome surfaces.
4. **Offline Guarantee**: Zero dependency on runtime internet access for core viewing and editing; all remote operations gracefully degrade with clear status indicators.\n