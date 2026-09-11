# Design: Brief 23 — Port Emergency Directory & Phrasebook Drawer

| Field | Value |
|---|---|
| **Document** | Product spec for Build Brief 23 — Port Emergency Directory & Phrasebook Drawer |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-09-10 |
| **Status** | Draft (rev 1) |
| **Depends on** | `PortAgentDirectory` (`client/PortAgentDirectory.h`), `PortPhrasebookService` (`client/PortPhrasebookService.h`), `PortsViewModel` (`client/PortsViewModel.h`), `PortsScreen.qml`, `TodayScreen.qml`, `TodayViewModel` (`features/today/TodayViewModel.h`), `app-spec.md` §2.4–§2.7, §5.1–§5.6, §14. |
| **Immediate use** | Emergency port agent lookup and phrasebook drawer accessible directly from Ports list rows and the Today ashore screen. |
| **Generation host** | None. Pure on-device static directory and localized phrase tables. Zero network dependencies. |
| **Numbering** | This brief is **23**. Cross-brief references use the full form, for example **Brief 16 K15** or **Brief 13 K1**. |

This document locks the Port Emergency Directory & Phrasebook Drawer as a product. The K table and the PR Plan are the contract. The PR Plan is **Proposed. Not locked for execution.**

---

## Overview

When ashore in a foreign port—whether wandering the alleys of Ponta Delgada, navigating taxi ranks in Motril, or managing an urgent medical need in Barcelona—the four travelers (Kelby, Jill, Clint, Dawnell) require instant, unfailing access to critical shore contacts and essential local communication. 

The backend domain services are already compiled in the client:
1. `PortAgentDirectory`: pre-seeded emergency port agent contacts for all 10 ports (Halifax, Sydney NS, Ponta Delgada, Madeira, Gibraltar, Motril, Melilla, Ibiza, Palma de Mallorca, Barcelona) plus national emergency numbers (112 for Spain/Portugal, 999 for Gibraltar, 911 for Canada/US), with graceful fallback to ship guest services.
2. `PortPhrasebookService`: localized offline emergency, direction, dining, and numeric phrases across Spanish, Portuguese, French, and English, with phonetic pronunciations.

What is missing is the client user interface and interaction model. When a traveler is ashore or inspecting an upcoming port in `PortsScreen.qml` or `TodayScreen.qml`, there must be an unambiguous, zero-latency drawer/sheet (`PortEmergencySheet.qml`) that delivers:
- One-tap dialing for the local port agent and national emergency services (with RFC 3966 sanitization and desktop clipboard fallback).
- One-tap address and phone copying for taxi drivers, emergency services, and messaging family.
- Categorized phrasebook cards with large localized text and phonetic guides across all 10 itinerary ports.
- 100% offline operation with zero network dependencies, working in full airplane mode.

---

## Background and motivation

### Who it is for, and when it appears

The four travelers on the Norwegian Escape (2026-09-26 → 2026-10-12). Ashore, mobile roaming is unreliable, data packages fail or throttle, and stressful emergencies (missed all-aboard deadline, injury, lost passport, taxi misdirection) leave no room for laggy network queries or deep menu digging.

The feature appears in two core contexts:
1. **From `PortsScreen.qml` (Planning & Overview):** Each port row provides an emergency & phrasebook action that opens the drawer for that specific port call.
2. **From `TodayScreen.qml` (Active Day Ashore):** On any land day (where `Today.isLandDay` is true), an ashore emergency action chip sits in the diary header, immediately opening the drawer pre-targeted to today's active port (`Today.portName`).

### Current state

| Component | State in Repository |
|---|---|
| `PortAgentDirectory` | Complete in `client/PortAgentDirectory.{h,cpp}`. Maps port name to `PortAgentContact` (agency name, phone, emergency phone, address, local emergency number). Covered by `client/tests/tst_port_agent_directory.cpp`. |
| `PortPhrasebookService` | In `client/PortPhrasebookService.{h,cpp}`. **Defect:** Currently only contains substring matching for `Barcelona`/`Spain` (es), `Ponta Delgada`/`Portugal` (pt), and `Canada`/`Quebec`/`Halifax` (fr). Missing mappings for `Madeira` (pt) and Spanish ports `Motril`, `Melilla`, `Ibiza`, `Palma de Mallorca` (es), which currently return an empty list. Must be fixed in PR 1 to cover all 10 cruise itinerary ports. |
| `PortsScreen.qml` | Land-day list (`Ports.ports`). Tapping any row calls `Ports.activateRow(index)` via a root `MouseArea` covering the entire row (`anchors.fill: parent`). Adding an accessory action requires explicit hit-test isolation so tapping emergency does not trigger row activation. |
| `TodayScreen.qml` & `TodayViewModel` | Has `hasAshoreRange` and `stampPlace`. Lacks explicit `isLandDay` and `portName` properties. Must expose these reactive properties in PR 1 / PR 3 so QML can bind the ashore header chip. |
| `app-spec.md` §2.5 | Elevation standard: Flat, Panel, and **Sheet** (modal rising from bottom edge on phone, centered on wide layouts, with a 16 dp scrim at 60% opacity). |
| `app-spec.md` §2.4, §2.7 | Touch target minimum 48×48 dp; primary emergency action 56 dp tall. Glare-resistant contrast standards across all five skins (Programme, Port, Deck, Night ashore, Plain). |
| Word budget | Enforced globally by `client/tools/word_budget_check.py` (`CHROME_BUDGET = 23`, `LITERAL_WORD_CAP = 12`). Ephemeral modal sheet binds must be declared in `CONTENT` or `ALLOWED`, and static QML literals kept out of scanned chrome. |

### Pain this brief closes

1. **Panic in foreign ports:** A traveler who misses the pier or needs urgent medical help cannot wait for web searches or roaming cell data.
2. **Taxi miscommunication:** Directing a local driver to the commercial cruise berth or port agent address without native language skills or phonetic aids risks missing the ship's departure.
3. **Hidden emergency info:** Cruisers typically rely on paper daily dailies left in staterooms; when left behind in a bag or lost on land, emergency contacts disappear.
4. **Disjointed services:** Existing C++ services (`PortAgentDirectory` and `PortPhrasebookService`) have zero QML exposure, leaving working code unutilized.

### What this is not

- Not an online translation tool (no Google Translate API, no live LLM generation, no speech synthesis).
- Not a live map or GPS navigation tool (Brief 13 K1).
- Not a replacement for the primary Ports tab list or Today diary.
- Not a server-side PocketBase collection; all contacts and phrases are statically verified client-side facts.
- Not the traveler personal medical emergency card (`app-spec.md` §1441), which is scoped to traveler profile data.

---

## Goals and non-goals

### Goals

1. **PortEmergencySheet QML Component:** A bottom modal sheet conforming to `app-spec.md` §2.5 (16 dp scrim, 60% opacity, 4 dp corner radius, drag/tap to dismiss).
2. **Unified C++ ViewModel (`PortEmergencyViewModel`):** Exposes typed port agent details and filtered phrasebook collections cleanly to QML without importing network headers.
3. **One-Tap Native Actions with Desktop Fallback:** Direct `tel:` URL scheme launching via RFC 3966 sanitized numbers (`QDesktopServices::openUrl()`), with graceful automatic copy-to-clipboard on desktop or if telephony invocation fails.
4. **One-Tap Clipboard Copying:** Dedicated copy actions for both the agency address and phone numbers with tactile visual feedback.
5. **Complete Itinerary Coverage:** Ensure all 10 Norwegian Escape ports resolve to correct contact details and localized phrasebooks (Portuguese for Madeira and Ponta Delgada; Spanish for Motril, Melilla, Ibiza, Palma, Barcelona; English for Gibraltar, Halifax, Sydney).
6. **Two Non-Conflicting Entry Points:** 
   - Trailing action button on `PortsScreen.qml` rows with isolated hit-testing preventing row-navigation conflicts.
   - Prominent ashore emergency header chip on `TodayScreen.qml` visible on land days (`Today.isLandDay`).
7. **Zero-Latency Offline Guarantee:** Instant (< 50 ms) open with zero network I/O, zero disk reads on open, and 100% functionality with airplane mode active.
8. **Adherence to Five Skins:** Flawless rendering in Programme, high-contrast sunlight readability in Port, dimmed red-accented readability in Night ashore, and plain contrast in Plain.
9. **Word Budget Compliance:** Comply with `client/tools/word_budget_check.py` (`CHROME_BUDGET = 23`) by placing sheet under `client/qml/emergency/` or registering binds in `ALLOWED`/`CONTENT`.

### Non-goals

- No audio playback or TTS engine integration.
- No dynamic download or syncing of additional phrase packs.
- No schema structural modifications to `PhraseEntry` or `PortAgentContact` structs.
- No GPS geofencing to auto-open emergency sheets without explicit user action.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **Modal Bottom Sheet (`PortEmergencySheet.qml`), not a separate page or tab.** The emergency drawer is an ephemeral Sheet overlaying `PortsScreen` or `TodayScreen`. Dismissing returns instantly to the exact scroll position. | Conforms to `app-spec.md` §2.5 elevation rules. Emergency information must be reachable in one tap and dismissed with zero navigation friction. |
| **K2** | **Unified `PortEmergencyViewModel` in `client/`, exposed as QML singleton or property.** Wraps `PortAgentDirectory::contactForPort()` and `PortPhrasebookService::phrasesForPort()` into reactive QML-bindable properties and models. | Keeps QML clean of raw C++ struct manipulation and preserves separation of concerns. Tested via `QSignalSpy` without QML engine dependencies. |
| **K3** | **Explicit hit-testing isolation on `PortsScreen.qml` row, preserving Brief 16 K15.** The row's `MouseArea` width is constrained to `parent.width - 56` dp, reserving the trailing 48×48 dp hit box for the emergency button (`z: 2`). | Brief 16 K15 specifies row-tap goes to Today. Without geometric separation, tapping the emergency icon would trigger row activation and navigate away. |
| **K4** | **Ashore header chip on `TodayScreen.qml` active only on land days (`Today.isLandDay`).** Expose `isLandDay` (bool) and `portName` (QString) on `TodayViewModel`. When true, render a compact chip `⛑ Port info` in the diary header. Sea days suppress this control. | Travelers ashore need immediate access without navigating through the Ports tab. Sea days have no local port agent or foreign language. |
| **K5** | **Two distinct emergency phone tiers: Local National (112/999/911) vs Port Agent.** Local national emergency is styled in prominent alert/status color (`Skin.penRed`); port agent is styled as commercial support. | A medical catastrophe or mugging requires local police/ambulance immediately, whereas a delayed excursion requires the port agent. |
| **K6** | **RFC 3966 sanitized dialing with desktop clipboard fallback.** `dialNumber(rawNumber)` strips whitespace, hyphens, and parentheses, forming `tel:<sanitized>`. On desktop platforms (Windows) or if `openUrl` returns false, it copies the sanitized number to the clipboard and emits `numberCopied()`. | Android API 33+ fails or truncates unsanitized `tel:` URLs with spaces. Windows machines rarely have `tel:` protocol handlers registered; failing silently in an emergency is unacceptable. |
| **K7** | **Address and Phone copy actions with tactile visual feedback.** Tapping copy copies text to system clipboard via `QGuiApplication::clipboard()` and flashes a brief "Copied" indicator (800 ms). | Essential for handing a phone to a taxi driver, showing an address to police, or pasting into messaging apps. |
| **K8** | **Phrasebook presentation uses three-line micro-cards.** Line 1: English (small, `Skin.muted`); Line 2: Translated (large, `Skin.ink`, bold, font size 18 dp); Line 3: Phonetic (italicized, `Skin.muted`). | Primary emphasis must be on the local text so a traveler can show the phone screen to a local speaker at arm's length. |
| **K9** | **Minimum touch targets: 56 dp for emergency call actions, 48 dp for tabs and copy buttons.** | Follows `app-spec.md` §2.4 and §2.7. Critical under outdoor glare and high stress with one-handed phone operation. |
| **K10** | **Strict 100% offline static guarantee.** No network requests, no PocketBase queries, no SQLite lookups. All data is compiled into the binary. | Cell service in port terminals and remote coastal areas is notoriously unstable or expensive. |
| **K11** | **All 10 cruise itinerary ports resolved in phrasebook.** `PortPhrasebookService` port-to-language mapping is updated to resolve: Madeira → Portuguese (`pt`); Motril, Melilla, Ibiza, Palma de Mallorca → Spanish (`es`); Ponta Delgada → Portuguese (`pt`); Barcelona → Spanish (`es`); Halifax, Sydney NS → English/French (`en`/`fr`); Gibraltar → English (`en`). | Previously, 5 of the 10 itinerary ports returned 0 phrases due to overly narrow substring checks. |

---

## Detailed Design & Architecture

### 1. Component Hierarchy

```
AppFrame.qml
 ├── PortsScreen.qml
 │    ├── ListView (portsList)
 │    │    └── delegate: PortRowItem
 │    │         ├── Column (name, dateLine, window) -> onClicked: Ports.activateRow()
 │    │         └── Item (emergencyBtn, 48x48 dp)  -> onClicked: portEmergencySheet.openForPort(name)
 │    └── PortEmergencySheet (id: portEmergencySheet)
 │
 └── TodayScreen.qml
      ├── Row (headerActions)
      │    └── AshoreEmergencyChip (visible: isLandDay) -> onClicked: todayEmergencySheet.openForPort(todayPortName)
      └── PortEmergencySheet (id: todayEmergencySheet)
```

### 2. Sheet Visual Layout & Elevation

The sheet slides up from the bottom edge on phones (occupying up to 85% of screen height) and centers as a 400 dp wide modal dialog on desktop viewports.

```
┌────────────────────────────────────────────────────────┐
│  ══════════════════ [Drag Handle] ══════════════════  │
│                                                        │
│  PONTA DELGADA                     [✕ Close]           │
│  Portugal · Local Emergency: 112                      │
│                                                        │
│  ┌──────────────────────────────────────────────────┐  │
│  │ 🚨 DIAL LOCAL EMERGENCY: 112         [ CALL ]   │  │  <- 56 dp tall, Skin.penRed
│  └──────────────────────────────────────────────────┘  │
│                                                        │
│  PORT AGENT CONTACT                                    │
│  Bensaude Shipping                                     │
│  Phone: +351 296 205 100               [ CALL ]        │
│  Address: Largo Vasco Bensaude 13       [ COPY ]        │
│                                                        │
│  ────────────────────────────────────────────────────  │
│                                                        │
│  PHRASEBOOK (Portuguese)                               │
│  [ All ]  [ Emergency ]  [ Directions ]  [ Dining ]    │  <- Horizontal pill filters
│                                                        │
│  ┌──────────────────────────────────────────────────┐  │
│  │ Where is the hospital/pharmacy?                  │  │
│  │ Onde fica o hospital/farmácia?                   │  │  <- 18 dp bold
│  │ Ohn-deh fee-kah oo os-pee-tahl/far-mah-see-ah?   │  │
│  └──────────────────────────────────────────────────┘  │
│  ┌──────────────────────────────────────────────────┐  │
│  │ Where is the cruise port?                        │  │
│  │ Onde fica o porto de cruzeiros?                  │  │
│  │ Ohn-deh fee-kah oo por-too deh croo-zay-roos?   │  │
│  └──────────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────────┘
```

### 3. ViewModel Specification (`PortEmergencyViewModel`)

`PortEmergencyViewModel` sits in `client/` and is registered with QML.

```cpp
class PortEmergencyViewModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString portName READ portName NOTIFY portChanged)
    Q_PROPERTY(QString countryName READ countryName NOTIFY portChanged)
    Q_PROPERTY(QString agencyName READ agencyName NOTIFY portChanged)
    Q_PROPERTY(QString phone READ phone NOTIFY portChanged)
    Q_PROPERTY(QString emergencyPhone READ emergencyPhone NOTIFY portChanged)
    Q_PROPERTY(QString address READ address NOTIFY portChanged)
    Q_PROPERTY(QString localEmergencyNumber READ localEmergencyNumber NOTIFY portChanged)
    Q_PROPERTY(QString selectedCategory READ selectedCategory WRITE setSelectedCategory NOTIFY categoryChanged)
    Q_PROPERTY(QVariantList phrases READ phrases NOTIFY phrasesChanged)

public:
    explicit PortEmergencyViewModel(QObject *parent = nullptr);

    Q_INVOKABLE void selectPort(const QString &portName);
    /// Formats number according to RFC 3966 (stripping whitespace, parentheses, and dashes).
    /// Dispatches tel: URI via QDesktopServices::openUrl. If invocation fails or runs on desktop
    /// without telephony handler, automatically copies number to clipboard and emits numberCopied().
    Q_INVOKABLE void dialNumber(const QString &rawNumber);
    Q_INVOKABLE void copyNumber(const QString &rawNumber);
    Q_INVOKABLE void copyAddress();

signals:
    void portChanged();
    void categoryChanged();
    void phrasesChanged();
    void addressCopied();
    void numberCopied();

private:
    QString m_portName;
    PortAgentContact m_contact;
    QString m_selectedCategory;
    PortPhrasebookService m_phraseService;
};
```

### 4. Skin & Glare Adaptations

| Skin | Background / Panel | Primary Dial Accent | Text / Phonetics |
|---|---|---|---|
| **Programme** | `paper/50` `#FAF6EE`, Panel border `gold/500` hairline | `#A31400` (penRed) | `ink/900` body, `muted` phonetics |
| **Port** (sunlight) | Solid white `#FFFFFF`, crisp 2 dp black rules | `#A31400` high contrast | `#000000` text, 18 dp bold translations |
| **Deck** (night) | `navy/900`, dark elevation panel | Gold border `#D4AF37` | `cream/50` text |
| **Night ashore** | Pitch black `#05070B`, low luminance | Warm muted red `#B34A2F` | `#C9BFAE` subdued cream |
| **Plain** | Minimal monochrome `#FFFFFF` | `#000000` border & button | High legibility black & white |

---

## PR Plan

The implementation is broken down into three verified pull requests:

```
┌─────────────────────────────────────────────────────────┐
│ PR 1: C++ Service Fixes, ViewModels & Unit Tests        │
│ - Fix PortPhrasebookService language mapping (all 10 ports)
│ - Implement PortEmergencyViewModel (dial, copy, model)  │
│ - Expose Today.isLandDay and Today.portName on TodayVM  │
│ - Comprehensive test suite (tst_port_emergency_vm)      │
└────────────────────────────┬────────────────────────────┘
                             │
┌────────────────────────────▼────────────────────────────┐
│ PR 2: QML PortEmergencySheet & Phrase Components        │
│ - PortEmergencySheet.qml bottom-drawer under emergency/ │
│ - Category pill selector and phrase card delegates      │
│ - Five-skin styling and 56 dp call button ergonomics    │
└────────────────────────────┬────────────────────────────┘
                             │
┌────────────────────────────▼────────────────────────────┐
│ PR 3: Entry Point Wiring & Word Budget Verification     │
│ - PortsScreen.qml hit-test isolation (width reservation)│
│ - TodayScreen.qml ashore emergency chip integration     │
│ - Register binds in word_budget_check.py (pass CHROME)  │
└─────────────────────────────────────────────────────────┘
```

### PR 1: C++ Service Fixes, ViewModels & Unit Tests

- **Files to create/touch:**
  - `client/PortPhrasebookService.cpp` (extend language mapping to cover Madeira -> pt; Motril, Melilla, Ibiza, Palma -> es)
  - `client/PortEmergencyViewModel.h` (new)
  - `client/PortEmergencyViewModel.cpp` (new)
  - `features/today/TodayViewModel.h` (add `isLandDay`, `portName` Q_PROPERTYs)
  - `features/today/TodayViewModel.cpp` (compute `isLandDay` from day kind)
  - `client/CMakeLists.txt` (register new files and QML types)
  - `client/tests/tst_port_emergency_vm.cpp` (new)
  - `client/tests/tst_port_phrasebook.cpp` (add tests for Madeira, Motril, Melilla, Ibiza, Palma)
  - `client/tests/CMakeLists.txt`
- **Scope:**
  - Extend `PortPhrasebookService::phrasesForPort` to recognize all 10 itinerary ports.
  - Implement `PortEmergencyViewModel` bridging `PortAgentDirectory` and `PortPhrasebookService`.
  - Implement RFC 3966 phone sanitization (`+34 93 442 33 44` -> `tel:+34934423344`) and clipboard fallback for desktop.
  - Expose `copyAddress()` and `copyNumber()`.
  - Expose `Today.isLandDay` and `Today.portName` on `TodayViewModel`.
- **Unit Tests:**
  - `testPortSelection()`: Verify selecting "Barcelona", "Ponta Delgada", and "Halifax" loads correct agency and emergency numbers (112, 112, 911).
  - `testAllTenPortsLanguageMapping()`: Verify Madeira yields Portuguese, Motril/Melilla/Ibiza/Palma yield Spanish, Ponta Delgada yields Portuguese, Barcelona yields Spanish, Halifax/Sydney NS yield English/French, Gibraltar yields English.
  - `testCategoryFiltering()`: Verify selecting "Dining" yields "La cuenta, por favor" in Barcelona and "A conta, por favor" in Ponta Delgada.
  - `testNumberSanitizationAndDesktopFallback()`: Ensure whitespace and dashes in `+34 958 60 12 11` are sanitized, and dialer failure triggers clipboard copy.
  - `testUnknownPortFallback()`: Selecting "Sea Day" returns "Ship Guest Services" with empty emergency phrasebook without crashing.

### PR 2: QML PortEmergencySheet & Phrase Components

- **Files to create/touch:**
  - `client/qml/emergency/PortEmergencySheet.qml` (new - isolated directory to keep standing chrome count clean)
  - `client/qml/emergency/PhraseCardDelegate.qml` (new)
  - `client/CMakeLists.txt` (register QML resources)
- **Scope:**
  - Implement the modal popup sheet with background scrim, rounded top corners, and smooth expand animation.
  - Emergency call button (56 dp height, distinct red tone `Skin.penRed`).
  - Category pill filter bar (`All`, `Emergency`, `Directions`, `Dining`, `Numbers`).
  - Phrase card list with large translated typography (18 dp bold) and italicized phonetics.
  - Clipboard copy notification toast/feedback for address and phone copying.

### PR 3: Entry Point Wiring & Word Budget Verification

- **Files to touch:**
  - `client/qml/PortsScreen.qml` (add emergency accessory button with isolated hit-testing, reserving trailing 56 dp)
  - `features/today/qml/TodayScreen.qml` (add ashore emergency chip in diary header bound to `Today.isLandDay`)
  - `client/tools/word_budget_check.py` (register any newly bound properties under `CONTENT` or `ALLOWED`)
- **Scope:**
  - Constrain `PortsScreen.qml` row `MouseArea` to `parent.width - 56` dp, placing emergency button at `z: 2` on the trailing edge. Verify tapping emergency does not trigger `Ports.activateRow()`.
  - Mount header chip in `TodayScreen.qml` with visibility bound to `Today.isLandDay`, opening sheet pre-targeted to `Today.portName`.
  - Update `word_budget_check.py` to allow `Today.isLandDay`, `Today.portName`, and `Today.portInfoLabel`. Ensure total at-rest words remain strictly under `CHROME_BUDGET = 23`.
  - Verify interaction on both Android touch and desktop mouse click/hover.

---

## Verification Evidence & Quality Gates

1. **Automated Unit Tests:**
   ```bash
   ctest --output-on-failure -R "tst_port_emergency_vm|tst_port_agent_directory|tst_port_phrasebook"
   ```
2. **Word Budget Gate:**
   ```bash
   python client/tools/word_budget_check.py
   ```
   Must output `PASS word-budget` with total words $\le 23$.
3. **Airplane Mode & Itinerary Port Verification:**
   - Launch application on Android target with Wi-Fi and Cellular radios toggled OFF.
   - Tap emergency icon in Ports tab for Gibraltar: confirm "MH Bland", "999".
   - Tap emergency icon for Madeira: confirm "Blandy Shipping", "112", Portuguese phrasebook.
   - Tap emergency icon for Motril: confirm "Motril Port Agency", "112", Spanish phrasebook.
   - Confirm tap to initiate call invokes native dialer with sanitized digits.
   - On Windows desktop, confirm tapping dial or copy places number/address on the clipboard with visual confirmation.
