# Design: Brief 27 — Voyage Statistics & Memories Retrospective UI

| Field | Value |
|---|---|
| **Document** | Product & UI Spec for Build Brief 27 — Voyage Statistics & Memories Retrospective UI |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner UI & retrospective design (for Kelby) |
| **Date** | 2026-09-10 |
| **Status** | Draft |
| **Depends on** | Brief 18 (Memories), `client/memories/VoyageStatsService.h`, `client/memories/MemoriesViewModel.h`, `client/qml/MemoriesScreen.qml`, `client/ITripRepository.h`, `client/Skin.h`, `client/tools/word_budget_check.py`. |
| **Immediate use** | Top-level summary card or retrospective sheet on the Memories tab (`Destinations.tabs[3]`). |
| **Numbering** | This brief is **27**. Cross-brief references use the full form, for example **Brief 18 K1** or **Brief 06 K7**. |

---

## Overview

TripPlanner is an offline-first companion for the Norwegian Escape transatlantic crossing (New York to Barcelona, 2026-09-26 to 2026-10-12). While the Today and Leave-by tabs focus on immediate tactical decisions ashore, the Memories tab serves as the reflective journal of the trip.

In previous waves, `VoyageStatsService` was implemented (`client/memories/VoyageStatsService.cpp`) and verified against the 17-day Escape itinerary (`client/tests/tst_voyage_stats.cpp`). The service calculates:
- Total nautical miles sailed across all voyage legs using haversine port coordinates (>3,000 nm).
- Unique countries visited (5: USA, Canada, Portugal, UK territory, Spain).
- Voyage duration (17 days).
- Balance of port calls vs. sea days (9 port days, 6 sea days, embark, disembark).
- Geographical span: most western port (New York, -74.0060°) to most eastern port (Palma de Mallorca, +2.6288°).

However, `MemoriesScreen.qml` currently renders only a list of local captures (`MemoryRowView`) and the trash management view. The calculated voyage statistics have no user interface representation.

This brief specifies:
1. **Integration of `VoyageStatsService` into `MemoriesViewModel`**.
2. **`VoyageStatsCard.qml`**: A journal-styled summary card embedded at the top of the Memories tab.
3. **Word budget and honesty rules**: Conformance to `CHROME_BUDGET` with all strings originating from C++.
4. **Multi-skin visual presentation**: High-contrast rendering across all five application skins.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **`VoyageStatsCard.qml` anchored at the top of the Memories tab.** Placed above the capture list in `MemoriesScreen.qml`. Visible whenever `Memories.voyageStatsAvailable && !Memories.trashOpen`, decoupled from whether any local photos/videos exist (`hasItems`). | Allows travelers on Day 1 to immediately see the 17-day voyage scope even before importing or capturing local media. |
| **K2** | **Zero business logic in QML.** All calculations, formatting, pluralizations, and empty-state detections reside in `VoyageStatsService` and `MemoriesViewModel`. | Brief 06 K7 / Brief 18 K15 invariant: QML computes nothing. |
| **K3** | **Honest empty when days are unpopulated.** If `days` is empty or holds 0 port/sea days, the card is hidden completely (`voyageStatsAvailable == false`). No placeholder distances or dummy ports are ever rendered. | Brief 06 K12 and app-spec §12 honesty rule: never invent fixture data or fake statistics. |
| **K4** | **Repository injection via `ArtworkSession::attachTo(MemoriesViewModel*)`.** `MemoriesViewModel` receives `ITripRepository*` through the Brief 14 K26 cross-attach seam in `app/SessionAttach.cpp` (`pointMemoriesAt`). When repository data refreshes, stats are recalculated. | Conforms to repo cross-attach contract; prevents ad-hoc singleton wiring in `app/main.cpp`. |
| **K5** | **Word budget contract & token registration.** All card labels and values are exposed as ViewModel properties (`voyageHeaderTitle`, `voyageDistanceLine`, `metricSailedLabel`, etc.). All binds must be registered in `client/tools/word_budget_check.py` (`CHROME` and `CONTENT`). Zero QML text literals added. | Prevents UI bloat, guarantees `CHROME_BUDGET = 23` compliance, and prevents unknown bind gate failures. |
| **K6** | **Formatted nautical miles string.** Distance is formatted with comma separation and unit in C++: e.g., `"3,412 nm"` or `"—”` if `totalDistanceNauticalMiles <= 0`. | Nautical miles are the maritime standard for ocean crossings. |
| **K7** | **Geographical extreme ports presentation.** Rendered as `"New York → Palma de Mallorca"` or `"Span unknown"` if coordinates are absent. | Highlights the transatlantic nature of the voyage. |
| **K8** | **Adaptive card sizing.** Height adapts to mobile screens (`Theme.sp` typography, compact 2x2 metric grid on phone portrait, single horizontal row on wide desktop). | Ensures responsiveness on both physical Android phones (K-8) and desktop builds. |
| **K9** | **Full skin support using valid palette tokens.** Background uses `Skin.card`, borders use `Skin.rule`, primary metrics and title use `Skin.ink`, and secondary metric captions use `Skin.muted`. Screen ground uses `Skin.kraft`. Never invent non-existent tokens like `Skin.surface` or `Skin.border`. Tested across Classic, Dawn, Dusk, Ocean, and Minimal skins. | Prevents QML property lookup failures and preserves WCAG AA contrast during skin cycling (**Ctrl+T**). |
| **K10** | **Retrospective tap interaction.** In v1, tapping the voyage stats card triggers navigation to the Ports tab (`Destinations.tabs[2]`), where detailed day-by-day port schedules and call windows reside. | Avoids redundant itinerary state machine duplication inside the Memories tab while preserving progressive disclosure. |

---

## UI Design & Component Hierarchy

### Visual Structure
```text
+-------------------------------------------------------------+
|                      MEMORIES TAB                           |
|  [Enroll / Search]                               [Trash (0)]|
|                                                             |
|  +-------------------------------------------------------+  |
|  | VOYAGE RETROSPECTIVE                                  |  |
|  |                                                       |  |
|  |   3,412 nm           5 countries        17 days       |  |
|  |   Sailed             Visited            Transatlantic |  |
|  |                                                       |  |
|  |   9 Port Calls · 6 Sea Days                           |  |
|  |   Span: New York → Palma de Mallorca                  |  |
|  +-------------------------------------------------------+  |
|                                                             |
|  Sunday, Oct 4 — Ponta Delgada                              |
|  [Photo Thumbnail] Sete Cidades Crater Lake                 |
|  [Photo Thumbnail] Pineapple Plantation                     |
|                                                             |
|  Saturday, Oct 3 — At Sea (Atlantic Crossing)               |
|  [Voice Note] Waves on Promenade Deck                       |
+-------------------------------------------------------------+
```

### Component Breakdown
1. **`client/qml/VoyageStatsCard.qml`**:
   - Encapsulated item with `Rectangle` container using `color: Skin.card`, `border.color: Skin.rule`, `border.width: 1`, and `radius: Skin.radiusCard`.
   - Header title: `Memories.voyageHeaderTitle` (`color: Skin.ink`, `font.family: Skin.fontSans`).
   - Four primary metrics in a 2x2 grid (mobile) or 1x4 row (desktop):
     - **Distance**: `Memories.voyageDistanceLine` (e.g., `"3,412 nm"`), caption: `Memories.metricSailedLabel` (`"Sailed"`).
     - **Countries**: `Memories.voyageCountriesLine` (e.g., `"5"`), caption: `Memories.metricCountriesLabel` (`"Countries"`).
     - **Days**: `Memories.voyageDurationLine` (e.g., `"17 days"`), caption: `Memories.metricDaysLabel` (`"Transatlantic"`).
     - **Ports / Sea**: `Memories.voyagePortSeaLine` (e.g., `"9 ports · 6 sea"`), caption: `Memories.metricPortsLabel` (`"Calls & Sea"`).
   - Bottom summary strip:
     - Geographical span: `Memories.voyageSpanLine` (`"New York → Palma de Mallorca"`).

2. **Embedding in `client/qml/MemoriesScreen.qml`**:
   - Positioned at the top of the content column above the captures list.
   - `visible: Memories.voyageStatsAvailable && !Memories.trashOpen`.
   - **Decoupled from `showingEmpty`**: If `!Memories.hasItems`, the empty notice (`Memories.emptyLine` — `"Nothing captured."`) is rendered in the area below the card, ensuring the stats card remains visible when days are populated.


---

## C++ & QML Property Bindings

### ViewModel Additions (`client/memories/MemoriesViewModel.h`)

```cpp
// Properties exposed to QML
Q_PROPERTY(bool voyageStatsAvailable READ voyageStatsAvailable NOTIFY voyageStatsChanged)
Q_PROPERTY(QString voyageDistanceLine READ voyageDistanceLine NOTIFY voyageStatsChanged)
Q_PROPERTY(QString voyageCountriesLine READ voyageCountriesLine NOTIFY voyageStatsChanged)
Q_PROPERTY(QString voyageDurationLine READ voyageDurationLine NOTIFY voyageStatsChanged)
Q_PROPERTY(QString voyagePortSeaLine READ voyagePortSeaLine NOTIFY voyageStatsChanged)
Q_PROPERTY(QString voyageSpanLine READ voyageSpanLine NOTIFY voyageStatsChanged)
Q_PROPERTY(QString voyageHeaderTitle READ voyageHeaderTitle CONSTANT)
Q_PROPERTY(QString metricSailedLabel READ metricSailedLabel CONSTANT)
Q_PROPERTY(QString metricCountriesLabel READ metricCountriesLabel CONSTANT)
Q_PROPERTY(QString metricDaysLabel READ metricDaysLabel CONSTANT)
Q_PROPERTY(QString metricPortsLabel READ metricPortsLabel CONSTANT)

// Public API
void setTripRepository(ITripRepository *repo);
bool voyageStatsAvailable() const { return m_voyageStatsAvailable; }
QString voyageDistanceLine() const { return m_voyageDistanceLine; }
QString voyageCountriesLine() const { return m_voyageCountriesLine; }
QString voyageDurationLine() const { return m_voyageDurationLine; }
QString voyagePortSeaLine() const { return m_voyagePortSeaLine; }
QString voyageSpanLine() const { return m_voyageSpanLine; }
QString voyageHeaderTitle() const { return QStringLiteral("Voyage Retrospective"); }
QString metricSailedLabel() const { return QStringLiteral("Sailed"); }
QString metricCountriesLabel() const { return QStringLiteral("Countries"); }
QString metricDaysLabel() const { return QStringLiteral("Transatlantic"); }
QString metricPortsLabel() const { return QStringLiteral("Calls & Sea"); }

private:
void updateVoyageStats();

ITripRepository *m_repo{nullptr};
VoyageStatsService m_statsService;
bool m_voyageStatsAvailable{false};
QString m_voyageDistanceLine;
QString m_voyageCountriesLine;
QString m_voyageDurationLine;
QString m_voyagePortSeaLine;
QString m_voyageSpanLine;
```

### Implementation Logic (`client/memories/MemoriesViewModel.cpp`)

```cpp
void MemoriesViewModel::updateVoyageStats()
{
    if (!m_repo) {
        m_voyageStatsAvailable = false;
        emit voyageStatsChanged();
        return;
    }

    const auto days = m_repo->days();
    if (days.isEmpty()) {
        m_voyageStatsAvailable = false;
        emit voyageStatsChanged();
        return;
    }

    VoyageStats stats = m_statsService.calculateStats(days);
    if (stats.voyageDurationDays == 0) {
        m_voyageStatsAvailable = false;
        emit voyageStatsChanged();
        return;
    }

    m_voyageStatsAvailable = true;
    if (stats.totalDistanceNauticalMiles <= 0) {
        m_voyageDistanceLine = QStringLiteral("—");
    } else {
        m_voyageDistanceLine = QStringLiteral("%1 nm").arg(QLocale().toString(stats.totalDistanceNauticalMiles));
    }
    m_voyageCountriesLine = QString::number(stats.uniqueCountriesCount);
    m_voyageDurationLine = QStringLiteral("%1 days").arg(stats.voyageDurationDays);
    m_voyagePortSeaLine = QStringLiteral("%1 ports · %2 sea").arg(stats.portDaysCount).arg(stats.seaDaysCount);

    if (!stats.mostWesternPort.isEmpty() && !stats.mostEasternPort.isEmpty() && stats.mostWesternPort != stats.mostEasternPort) {
        m_voyageSpanLine = QStringLiteral("%1 → %2").arg(stats.mostWesternPort, stats.mostEasternPort);
    } else {
        m_voyageSpanLine.clear();
    }

    emit voyageStatsChanged();
}
```

---

## Word Budget & Skin Contrast Verification

### Word Budget Ledger
The word budget script `client/tools/word_budget_check.py` checks that static QML chrome literals do not exceed `CHROME_BUDGET` (current ceiling: 23 words). It also checks that every bound property is registered in `ALLOWED = CHROME | CONTENT`.

All strings in `VoyageStatsCard.qml` are bound properties and registered in `client/tools/word_budget_check.py`:
- Registered in `CHROME`:
  - `Memories.voyageHeaderTitle`
  - `Memories.metricSailedLabel`
  - `Memories.metricCountriesLabel`
  - `Memories.metricDaysLabel`
  - `Memories.metricPortsLabel`
- Registered in `CONTENT`:
  - `Memories.voyageDistanceLine`
  - `Memories.voyageCountriesLine`
  - `Memories.voyageDurationLine`
  - `Memories.voyagePortSeaLine`
  - `Memories.voyageSpanLine`
- **Literal QML strings added:** 0 words.
- Budget impact: 0 words against `CHROME_BUDGET`.

### Skin Contrast
Every element must meet WCAG AA contrast (4.5:1 for normal text, 3.0:1 for large metrics):
- **Card on Ground**: `Skin.card` on `Skin.kraft`.
- **Ink on Card**: `Skin.ink` on `Skin.card` (metrics and title).
- **Muted on Card**: `Skin.muted` on `Skin.card` (metric captions).
- **Rule on Card**: `Skin.rule` on `Skin.card` (subtle border).
- Evaluated and gated across all five skins: Classic, Dawn, Dusk, Ocean, Minimal.

---

## PR Plan

### PR 1 — ViewModel Stats Properties & Cross-Attach Wiring
- **Title:** `brief-27/voyage-stats PR 1 - viewmodel bindings and cross-attach wiring for voyage stats`
- **Files:** `client/memories/MemoriesViewModel.h`, `client/memories/MemoriesViewModel.cpp`, `app/SessionAttach.cpp`, `client/tests/tst_memories_chrome.cpp`.
- **Changes:** Wire `ITripRepository` into `MemoriesViewModel` via `pointMemoriesAt` in `app/SessionAttach.cpp`, integrate `VoyageStatsService`, implement distance formatting (`—` when 0), and expose reactive properties with unit test coverage in `tst_memories_chrome.cpp`.

### PR 2 — VoyageStatsCard QML Component
- **Title:** `brief-27/voyage-stats PR 2 - voyage stats card component`
- **Files:** `client/qml/VoyageStatsCard.qml`, `client/CMakeLists.txt`.
- **Changes:** Create standalone responsive card using `Skin.card`, `Skin.rule`, `Skin.ink`, and `Skin.muted`. Register `qml/VoyageStatsCard.qml` under `TripPlannerMemories` `QML_FILES` in `client/CMakeLists.txt`.

### PR 3 — MemoriesScreen Integration & Word Budget Verification
- **Title:** `brief-27/voyage-stats PR 3 - memories screen integration and chrome verification`
- **Files:** `client/qml/MemoriesScreen.qml`, `client/tools/word_budget_check.py`.
- **Changes:** Embed `VoyageStatsCard` at the top of `MemoriesScreen.qml`, decoupled from `showingEmpty` so the card renders whenever `voyageStatsAvailable && !trashOpen`. Register new binds in `word_budget_check.py` and ensure the word budget gate passes.

### PR 4 — Look-Lock Presentation & Visual Contrast Pin
- **Title:** `brief-27/voyage-stats PR 4 - look-lock presentation and skin contrast tests`
- **Files:** `app/main.cpp`, `client/tests/tst_memories_chrome.cpp`.
- **Changes:** Verify `--page memories` displays the stats card in look-lock mode using fixture days. Add contrast assertions across all five skins.
