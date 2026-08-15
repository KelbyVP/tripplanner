# Design: Brief 16 — Ports Tab

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 16 — Ports tab (fixture item 12) |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-08-14 |
| **Status** | Draft — rev 4 (architecture pass against TDD 01: repository seam, asynchronous transport, descriptor) |
| **Depends on** | Briefs 01–05 and 06 / 06b / 09 in tree. Brief 10 day identity. Brief 12 ashore window (PR 5 only). **TDD 01 Phase 3 step 3.1** for `ITripRepository`, which `PortsViewModel` depends on, and **step 3.2** for the asynchronous transport. |
| **Immediate use** | Bottom-nav Ports. Replace the stub with a land-day list: name, date, window. |
| **Generation host** | None. This brief writes no image and no sentence. |
| **Numbering** | This brief is **16**. Cross-brief references use the full form, for example **Brief 10 K6** or **Brief 06b K7**. |

This document locks what the Ports tab **is**. It is detailed enough that a build brief can be written largely by transcription.

**Key Decision numbering:** all **K1–K24** below are **Brief 16** decisions.

---

## Overview

Bottom-nav Ports is a stub. `D:\projects\tripplanner\client\qml\Destinations.qml` sets `page: "stub"` and `stubLine: "Port days arrive in a later slice."` `D:\projects\tripplanner\client\qml\AppFrame.qml:67–75` loads `StubScreen` for every non-Today tab. Product-spec §17.3 priority 6 is port plans and excursions. The fixture JSON has 17 days, but this tab has no fixture behind it.

This brief ships a **new screen**. It is not a swap of one JSON field. The screen lists land days: name, date, and (PR 5) the ashore window. The list is a filter of Brief 10’s full-trip snapshot. The miss path is an honest empty plate. The screen never paints fake ports from `D:\projects\tripplanner\client\fixtures\escape_day6.json`.

---

## Background and motivation

### Current state

| Piece | State |
|---|---|
| Destinations | `D:\projects\tripplanner\client\qml\Destinations.qml:6–8`. `id: "ports"`, `label: "Ports"`, stub line of 7 words, `page: "stub"`. |
| Shell | `D:\projects\tripplanner\client\qml\AppFrame.qml:67–75`. Loader is `today` or `stub`. `--page ports` opens the stub. |
| Stub paint | `D:\projects\tripplanner\client\qml\screens\StubScreen.qml`. Title + line + `Today.fixtureBanner`. |
| Nav icon | `D:\projects\tripplanner\client\qml\components\NavIcon.qml:32–45`. Three ruled lines. Keep it. |
| Fixture days | `D:\projects\tripplanner\client\fixtures\escape_day6.json` has 17 `days[]`. Halifax alone has `ashoreRange`. Today walks those rows. Ports does not. |
| Server days | `D:\projects\tripplanner\pb\pb_migrations\002_collections.js:66–80`. T1. No arrival / all-aboard until Brief 12. |
| Server places | Same file `:82–93`. T5. `listRule` is `null`. Brief 05 **K15**. Seed names in `D:\projects\tripplanner\tests\fixtures\reference-trip.js:169–191` do not match `days.port_name`. |
| Escape land days | `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js` `DAY_DEFS`. 9 `port` + 1 `embark` + 1 `disembark` = **11**. |
| Brief 10 (scratch) | `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-d00b31e7.md`. Type `DayIdentityChannel` under `D:\projects\tripplanner\client\src\artwork\`. Method `ensure()`. Cache `<AppData>/TripPlanner/days/last-good.json`. Full trip: `GET days?filter=trip="<id>"&sort=+date&perPage=50`, paginate if `totalPages > 1`. Structs `DayIdentityRow` / `DayIdentitySnapshot`. States `idle \| checking \| ready \| offline \| failed`. Idle with empty `TP_URL` does **not** read last-good (**Brief 10 K6**). |
| Session | `TodayViewModel::create()` at `D:\projects\tripplanner\client\src\TodayViewModel.cpp:147–155` builds its **own** `ArtworkSession`. A second `new ArtworkSession` is a second login. |
| Pager | Today: `selectPrevDay` / `selectNextDay` / `selectLiveDay` only (`TodayViewModel.h:129–131`). Brief 10 adds `FixtureTrip::selectDate` and walks `DayIdentityChannel`. It does **not** add `Today.selectDate` or `DayIdentityChannel::selectDate`. |
| Skin | `D:\projects\tripplanner\client\src\theme\SkinController.h`. Tokens: kraft, card, frame, ink, muted, penRed, stampFill, navy, rule, tape, grain*, ok, warn, alert. **No `gold`.** |
| Word budget | `D:\projects\tripplanner\client\tools\word_budget_check.py`. `CHROME_BUDGET = 23`. Ports stub is 7 stub words. `tst_theme.qml:129` is `test_page_ports_is_stub`. |
| App-spec honesty | `D:\projects\tripplanner\docs\app-spec.md:1554–1555`. A screen with no server behind it does not ship a fake. |

### Pain this brief closes

1. Ports is a disabled lie after this slice exists. The stub line must go.
2. The traveler cannot see the land-day list on the phone. Today shows one day.
3. Agents must not invent port blurbs to fill the gap.
4. A fixture-painted list would be a fake. App-spec §12 forbids it.

### What this is not

`docs\app-spec.md` §7.3 is the **port plan** answer screen. Product-spec §6.2 is that ranking. This brief does not ship that screen. Maps, leave-by math, and vendor booking stay on other briefs.

---

## Goals and non-goals

### Goals

1. **A real Ports destination.** `page: "ports"`. Empty `stubLine`. `AppFrame` loads `PortsScreen`.
2. **A land-day list** with name, date, and optional window.
3. **Honest empty.** No last-good overlay and no live land days → **No ports yet**. Three words. No fake rows.
4. **Last-good list.** A later transport miss does not blank a painted list. An empty `200` does not overwrite Brief 10 last-good.
5. **One data seam.** Read the same `ITripRepository` Today reads. No second days GET. No Network in QML. No concrete channel type in any Ports header.
6. **No fixture ports.** `PortsViewModel` does not read `FixtureTrip::days()`.
7. **Word budget stays a gate.** Drop the 7 stub words. Do not add standing literals.
8. **Tests first.** Every seam gets expected, edge, and error cases.
9. **No blocking call on tab activation.** Paint last-good first, then refresh. The refresh returns at once and delivers by signal (**K10**).

### Non-goals

- Live maps, tiles, routing, or leave-by math (Brief 13).
- Excursion ranking, vendor booking, or independence class.
- Agent- or model-authored blurbs.
- Opening T5 `places`. No reference route.
- New PocketBase collection. No `port_plans`.
- Device registration, SQLite store, full sync, or Windows installer.
- Sea-day rows on this tab.
- The `[ Build the trip ]` empty action from app-spec §5.5.
- A second `ArtworkSession`, `ArtworkSession::instance()` as Ports’ owner, `DayChannel`, `ensureCalendar()`, `calendar.json`, or `client\src\days\`.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **New screen, not a field swap.** Add `PortsScreen.qml`, `PortsViewModel`, and QML singleton `Ports`. Do not bind Ports to `Today.*` or to `escape_day6.json`. | The tab has no fixture. A Today reuse would paint Halifax as the whole trip. |
| **K2** | **List source is scoped `days` (T1) through Brief 10.** Never `places` (T5). | T5 list rules are null. Brief 05 **K15**. |
| **K3** | **A land day is `kind` in `{port, embark, disembark}` with a non-empty `portName`.** Filter `DayIdentityRow` in C++. Sea days never appear, including `Atlantic` / `Atlantic crossing`. | Embark NY and disembark Barcelona are land days. |
| **K4** | **Escape v1 count is 11 land days, not 10.** Product-spec §17.3 "Ten ports" is the bookable-shore priority. | `DAY_DEFS` has 11 land rows. |
| **K5** | **Consume Brief 10 through `ITripRepository`, not through a concrete channel.** `Ports.refresh()` asks the repository for the trip's days. One source, one cache: `<AppData>/TripPlanner/days/last-good.json`. Do not add a second days GET. Do not invent `DayChannel`, `ensureCalendar()`, or `calendar.json`. Whatever Brief 10 ships behind the repository is Brief 10's business: per TDD 01 §4 invariant I3, a client subject type is a **descriptor** on the one `AssetChannel`, never a new class, so this brief must not name a class in a header, a test, or a CMake list. It names the repository. | Brief 10 already lists the full trip (`sort=+date`, `perPage=50`, paginate). A one-row “Ports” list is a fake (app-spec §12). Visible-day-only last-good is a **Brief 10 defect**, not a Brief 16 GET. TDD 01 §5 I2 records that a ViewModel holding a concrete type is the reason no store can be substituted. Naming the repository lets `FixtureRepository`, `LocalStoreRepository`, and a test fake all serve this screen unchanged. |
| **K6** | **Today owns the one `ArtworkSession`. Ports does not.** `TodayViewModel::create()` constructs the session, parents it to the Today singleton (engine lifetime), and calls `configureFromEnvironment()` once. `AppFrame` always constructs Today first: it binds `Today` at frame scope so tab 0’s singleton exists before any Ports Loader. `Ports.create()` never calls `ArtworkSession::instance()` and never `new ArtworkSession`. It takes the one `ITripRepository` from `TodayViewModel::instance()->tripRepository()`. `Ports.refresh()` asks that repository to refresh. Unit tests inject a fake repository. | `ArtworkSession.h` has no `instance()`. QML `create()` order is not fixed. `--page ports` would otherwise leave `TP_URL` unset and paint a fake empty. A second session is a second login. A repository handle also removes the Qt Network type from every Ports header. |
| **K7** | **Window text is `AshoreWindow::format(gangway_open, all_aboard)` (Brief 12).** Omit the third line when the format is empty. Do not fork a formatter. Do not store `ashoreRange` on `DayIdentityRow`. PR 5 needs Brief 10 last-good to pass through `gangway_open` and `all_aboard` (**Brief 12 K9**). | Brief 10 rows have no `currency` and no `ashoreRange`. Brief 12 owns the sentence. |
| **K8** | **Never paint fixture port titles.** Tests fail if `PortsViewModel` reads `FixtureTrip::days()` or `portTitle` for the list. Idle Brief 10 (`TP_URL` empty) does not read last-good (**Brief 10 K6**). Ports then stays empty. That is honest. | App-spec §12. Fixture is Today’s miss path, not this tab’s. |
| **K9** | **Last-good vs live, four cases.** (1) First empty `200`, no cache → empty plate. (2) Later empty `200` after 11 rows → Brief 10 does **not** overwrite last-good (`failed`); Ports keeps 11. (3) Successful non-empty calendar that filters to 0 land days (sea-only) → replace last-good, then honest empty. (4) Status `0` / 401 / 403 after 11 → keep 11. | Matches Brief 10 step 5: empty `200` is `failed`, keep file. A real sea-only itinerary must not keep old ports. |
| **K10** | **Nothing blocks a visible screen.** The transport is asynchronous: a refresh returns at once and delivers by signal (TDD 01 Phase 3 step 3.2). `Ports.refresh()` **paints last-good first, then refreshes.** It never waits on a reply, and it never spins a nested `QEventLoop`. Reuse `ArtworkTransport` / `ArtworkSession`. No Network in QML. `PortsViewModel` has no `QNetwork` include and no repository implementation include. Network stays under `D:\projects\tripplanner\client\src\artwork\` only. Do not add `client\src\days\`. | TDD 01 §4 invariant I2: the interface never waits on a network. `QNetworkArtworkTransport.cpp:42-44` spins a nested `QEventLoop` today, and TDD 01 §5 names that as a direct contradiction of I2. Ports refreshes on tab activation, so a blocking call would freeze the tap that opened the tab. app-spec §5.2 forbids a blocking spinner. **Brief 06b K7**. |
| **K11** | **No new collection. No store. No sync. No registration.** | Shared lock for Briefs 10–18. |
| **K12** | **Agents do not author port copy.** Display `portName` and `country` as stored. Date format is `QLocale::c()` `d MMM` (example `28 Sep`). No blurb. | Product ruling. |
| **K13** | **Disabled-nav honesty.** After PR 1: `stubLine: ""`, `page: "ports"`. Pack and Memories stay stubs. | A live tab must not keep the later-slice line. |
| **K14** | **Empty copy is `No ports yet`.** Three words. App-spec §5.5 plate, no emoji, no Build action. Bind `Ports.emptyLine`. Do not put the words in a QML literal. | Word budget. No trip builder in this brief. |
| **K15** | **One tap sequence.** Tap → `Ports.activateRow(i)` → `rowActivated(QDate)` → `AppFrame` sets `destination = "today"` and calls `Today.selectDate(date)`. `TodayViewModel::selectDate` is a **Brief 16 PR 4 wrapper**: if overlay, `ITripRepository::selectDate(date)` (PR 4 adds that method to the interface); always `FixtureTrip::selectDate(date)`; then `notifyAll()`. `selectDate` reads local state, so it returns at once and never waits on a reply. `activateRow` does not set the tab. No port-detail sheet. | Brief 10 pager uses `FixtureTrip::selectDate` only. Overlay `visible()` stays stale unless the repository also moves. A ViewModel cannot set `AppFrame.destination`. A tap that opened Today must not wait on a network (**K10**). |
| **K16** | **QML computes nothing.** Filter, sort, format, empty, and live-row mark live in C++. | Brief 06 **K7**. |
| **K17** | **Name line is `portName` only.** Country is the muted second token on the date line (`28 Sep · Canada`). Embark / disembark get no extra word. | Word budget. Kind is already in the filter. |
| **K18** | **Auth is the Brief 06b editor member of Scope A.** Same env. This brief does not add a user. | T1 list needs `scope.members`. |
| **K19** | **Ports does not GET and does not paginate.** Brief 10 already lists `perPage=50` and walks `totalPages`. | One channel. One cache file. |
| **K20** | **Live land day is marked `isLive` when `snapshot().liveDate == row.date`.** If liveDate is a sea day, no row is live. Leading mark is `Skin.rule`, 3 px. Not `Skin.gold` (that token does not exist). | `SkinController.h` has `rule`, not `gold`. |
| **K21** | **Test first.** A new behavior starts as a failing test. | `D:\projects\tripplanner\CLAUDE.md`. |
| **K22** | **`--page ports` opens `PortsScreen`.** After PR 1 it must not still be `StubScreen`. | `main.cpp:31–34` + `Destinations.has`. |
| **K23** | **No artwork thumbnails on v1 rows.** | §7.3 photos are later. |
| **K24** | **Word-budget pin, two gates.** Allow-list `Ports.emptyLine`. Pin 3 words in `tst_ports_view_model.cpp`. `word_budget_check.py` `CHROME_BUDGET` stays 23 because the 7-word stub line leaves the count. The 3 ViewModel words do not consume the 23. Row text uses model roles, not `Ports.name` binds. Extend `BIND_RE` to `(Today\|LeaveBy\|Ports)`. | The python gate counts literals + nav + stub only. |

### Naming note

Sections below still write `DayIdentityChannel` where they describe Brief 10 as it stands in
scratch today. Read every Brief 16 call site as **`ITripRepository`** (**K5**, **K6**). Ports
names the interface in its headers, its tests, and its CMake list. It names no channel class. If
Brief 10 ships a class name, that name is Brief 10's private detail behind the interface, and
per TDD 01 §4 invariant I3 it should be a descriptor on the one `AssetChannel` instead.

Read `ensure()` as `refresh()` on the repository, and read it as **asynchronous** (**K10**).

---

## Proposed design

### High-level architecture

```mermaid
flowchart TB
  subgraph server [SERVER-2019 :8091]
    Days["days T1"]
    Places["places T5 — not listed"]
  end

  subgraph session [Today-owned ArtworkSession]
    Transport[ArtworkTransport]
    Id["ITripRepository snapshot + refresh"]
    Cache["AppData/TripPlanner/days/last-good.json"]
  end

  subgraph vm [C++ ViewModels]
    TodayVM[TodayViewModel.create configures]
    PortsVM[PortsViewModel.filter snapshot.days]
  end

  subgraph qml [QML — no Network]
    Dest[Destinations.qml page ports]
    Screen[PortsScreen.qml]
    Today[TodayScreen.qml]
  end

  Days -->|Brief 10 GET trip + sort +date| Transport
  Places -.->|forbidden| Transport
  Transport --> Id
  Id --> Cache
  Cache --> PortsVM
  TodayVM -->|owns and configures| Id
  PortsVM -->|repository from Today.instance| Id
  Dest --> Screen
  PortsVM --> Screen
  Screen -->|rowActivated| TodayVM
  TodayVM -->|selectDate wrapper| Id
  TodayVM -->|FixtureTrip::selectDate| Today
```

### Data flow

```mermaid
sequenceDiagram
  participant Loader as AppFrame Loader current
  participant Ports as PortsViewModel
  participant Day as DayIdentityChannel
  participant T as ArtworkTransport
  participant Disk as days/last-good.json

  Loader->>Ports: current became true → refresh()
  Ports->>Day: snapshot()
  Day-->>Ports: local state, at once
  Ports->>Ports: paint last-good on this frame
  Ports->>Day: refresh()
  Note over Day: returns at once; delivers by signal
  Note over Day: idle if TP_URL empty: no last-good read
  alt configured
    Day->>Disk: load if memory empty
    Disk-->>Ports: snapshotChanged
    Day->>T: GET days filter trip sort +date
    alt 200 non-empty
      T-->>Day: items[]
      Day->>Disk: write last-good
      Day-->>Ports: snapshot ready
      Ports->>Ports: filterLandDays
    else 200 empty
      T-->>Day: items []
      Note over Day: failed — do not overwrite last-good
      Ports->>Ports: keep prior land rows
    else status 0 or 4xx
      T-->>Day: miss
      Note over Ports: keep last-good; if none, empty plate
    end
  else idle
    Note over Ports: empty plate — no fixture
  end
```

### Brief 10 consume API (locked)

Do not fork these types. Read them from `D:\projects\tripplanner\client\src\artwork\DayIdentity.h`.

```cpp
// Brief 10. Ports reads these fields only.
struct DayIdentityRow {
    QString id;
    QDate date;
    QString kind;
    QString portName;
    QString country;
    QString scope;
    QString portTitle;  // do not paint this on Ports
    int dayNumber{0};
    // PR 5 (Brief 12 K9 pass-through; empty until then):
    QString gangwayOpen;
    QString allAboardHhmm;
};

struct DayIdentitySnapshot {
    DayIdentityTrip trip;
    QVector<DayIdentityRow> days;  // full trip
    QDate liveDate;
};

// TDD 01 Phase 3 step 3.1. Ports depends on this interface and on nothing else.
class ITripRepository : public QObject {
    Q_OBJECT
public:
    virtual DayIdentitySnapshot snapshot() const = 0;   // answers at once, from local state
    virtual QString identityState() const = 0;          // idle | checking | ready | offline | failed
    virtual bool hasOverlay() const = 0;
    virtual void refresh() = 0;                         // returns at once; delivers by signal
    // PR 4 adds:
    virtual bool selectDate(const QDate &date) = 0;
signals:
    void snapshotChanged();
    void identityStateChanged();
};
```

`Ports.refresh()` is two statements in this order:

1. `apply(m_trips->snapshot())` - paint last-good now, from local state (**K10**).
2. `m_trips->refresh()` - ask for fresh rows. The call returns at once.

`apply` runs again on `snapshotChanged`. The screen therefore paints on the same frame as the
tab tap, and a slow or dead radio changes nothing about that first paint. There is no blocking
call and no nested event loop anywhere on this path.

Three implementations satisfy the interface, and Ports cannot tell them apart:

| Implementation | Serves |
|---|---|
| `FixtureRepository` | look-lock and the test suite (TDD 01 §6.4) |
| the live implementation Brief 10 registers | the sailing |
| a test fake | every seam case below |

Ports names no channel class. Per TDD 01 §4 invariant I3, whatever Brief 10 puts behind the
repository is a **descriptor** on the one `AssetChannel`, not a class of its own.

If `snapshot().days` has one land row after a `ready` full-trip filter, paint that one row. That is the live calendar. A one-row snapshot that is only the visible day is a Brief 10 bug. Brief 16 tests inject 17 rows and pin 11. They also inject a 1-row Halifax snapshot and pin 1 — they do not invent the other 10.

### Land-day filter (pure)

```cpp
bool isLandDay(const DayIdentityRow &d)
{
    if (d.portName.trimmed().isEmpty())
        return false;
    return d.kind == QLatin1String("port")
        || d.kind == QLatin1String("embark")
        || d.kind == QLatin1String("disembark");
}
```

Brief 10 already sorts by date. If a test inject is unsorted, C++ sorts by `date` then `id`.

Escape expected rows after filter (`DAY_DEFS`):

| Date | kind | portName | country |
|---|---|---|---|
| 2026-09-26 | embark | New York | USA |
| 2026-09-28 | port | Halifax | Canada |
| 2026-09-29 | port | Sydney NS | Canada |
| 2026-10-04 | port | Ponta Delgada | Portugal |
| 2026-10-06 | port | Madeira | Portugal |
| 2026-10-07 | port | Gibraltar | UK territory |
| 2026-10-08 | port | Motril | Spain |
| 2026-10-09 | port | Melilla | Spain |
| 2026-10-10 | port | Ibiza | Spain |
| 2026-10-11 | port | Palma de Mallorca | Spain |
| 2026-10-12 | disembark | Barcelona | Spain |

### Row paint

| Bind | Source | Gate class | Example |
|---|---|---|---|
| `model.name` | `portName` as stored | model role | `Halifax` |
| `model.dateLine` | `d MMM` + optional ` · ` + country | model role | `28 Sep · Canada` |
| `model.window` | `AshoreWindow::format(gangwayOpen, allAboardHhmm)` or empty | model role | `ashore 8:00 – 4:30` |
| `model.isLive` | `snapshot.liveDate == date` | not text | true on 28 Sep when live |

Empty `window` → third `Text` not visible. Empty country → `dateLine` is only `d MMM`.

### `listState` map

QML does not paint `listState`. Tests do.

| `identityState` | land rows | `listState` | Screen |
|---|---|---|---|
| `idle` | — | `empty` | Empty plate. No last-good read. |
| `checking` | 0 | `empty` | Empty plate while first fetch runs. |
| `checking` | >0 | `ready` | Last-good land rows stay up. |
| `ready` | 0 | `empty` | Sea-only (or no land). Honest. |
| `ready` | >0 | `ready` | Filtered list. |
| `offline` | 0 | `empty` | No cache. |
| `offline` | >0 | `offline` | Keep last-good land rows. |
| `failed` | 0 | `empty` | First empty `200` or auth fail, no cache. |
| `failed` | >0 | `ready` | Empty `200` / 4xx after a good list. Keep rows (**K9** case 2). |

### PortsViewModel

Path: `D:\projects\tripplanner\client\src\PortsViewModel.h` and `.cpp`.

Plain `QObject`, `Q_PROPERTY`, `QML_NAMED_ELEMENT(Ports)`, `QML_SINGLETON`, `create()`. No Qt UI types.

```cpp
Q_PROPERTY(QAbstractItemModel *ports READ ports NOTIFY portsChanged)
Q_PROPERTY(bool isEmpty READ isEmpty NOTIFY portsChanged)
Q_PROPERTY(QString emptyLine READ emptyLine CONSTANT)
Q_PROPERTY(QString listState READ listState NOTIFY listStateChanged)

Q_INVOKABLE void refresh();
Q_INVOKABLE void activateRow(int i);
signals:
    void rowActivated(const QDate &date);
```

`emptyLine()` returns `QStringLiteral("No ports yet")`.

`PortRowModel` roles: `name`, `dateLine`, `window`, `isLive`, `date`. Same pattern as `OccasionModel` in `D:\projects\tripplanner\client\src\TodayViewModel.h:18`.

`setTripRepository(ITripRepository *)` is a non-owning seam. It is the **only** data seam on this
ViewModel. `PortsViewModel.h` includes the interface header and no implementation header, so it
compiles without Qt Network.

`setRows(QVector<DayIdentityRow>)` is a PR 2 test seam so the filter ships before Brief 10 lands.

```cpp
// TodayViewModel::create — owns the session (PR 3 keeps this shape)
auto *viewModel = new TodayViewModel(nullptr);
s_instance = viewModel;
auto *session = new ArtworkSession(viewModel); // parent = Today singleton
session->configureFromEnvironment();
viewModel->setTripRepository(session->tripRepository());
// … existing artwork + caption + fixture wiring

// PortsViewModel::create — never new ArtworkSession, never instance()
auto *viewModel = new PortsViewModel(nullptr);
if (TodayViewModel::instance())
    viewModel->setTripRepository(TodayViewModel::instance()->tripRepository());
return viewModel;
```

`TodayViewModel::instance()` is the QML singleton pointer, same pattern as `SkinController::instance()`. AppFrame binds `Today` at frame scope so this pointer is set before `Ports.refresh()`.

### Shell wiring

`D:\projects\tripplanner\client\qml\Destinations.qml` Ports row:

```
{ id: "ports", label: "Ports", stubLine: "", page: "ports" }
```

`D:\projects\tripplanner\client\qml\AppFrame.qml` **extends** the live Loader. It does not replace `everVisited`.

Today is tab 0. The Repeater still does not load TodayScreen on `--page ports` (`active` is `current || everVisited`). AppFrame therefore binds the Today singleton at frame scope so `Today.create()` runs before any Ports `refresh()`:

```
// AppFrame.qml — next to destination / leaveByOpen
readonly property var todayOwner: Today
```

Loader (keep both actions):

```
sourceComponent: pageLoader.modelData.page === "today" ? todayPage
              : pageLoader.modelData.page === "ports" ? portsPage
              : stubPage

onCurrentChanged: {
    if (pageLoader.current)
        pageLoader.everVisited = true
    if (pageLoader.current && pageLoader.modelData.page === "ports")
        Ports.refresh()
}
```

Bind `refresh()` to **`current`**, not `Component.onCompleted`. Keep `everVisited` so a left tab stays loaded. `onCompleted` runs once. Later visits call `refresh()` again.

`PortsScreen` `objectName: "portsScreen"`. No `Today.fixtureBanner`.

### Tap path (PR 4)

One sequence. No second path.

1. Row `MouseArea` calls `Ports.activateRow(index)`.
2. `activateRow`: out of range → no-op. In range → `emit rowActivated(row.date)`.
3. `AppFrame` handler: `frame.destination = "today"`; `Today.selectDate(date)`.
4. `TodayViewModel::selectDate(const QDate &date)` (new, this brief):
   - if `m_identity && m_identity->hasOverlay()` → `m_identity->selectDate(date)`
   - if `m_fixture` → `m_fixture->selectDate(date)`
   - `notifyAll()`
5. PR 4 adds `bool ITripRepository::selectDate(const QDate &)`: match `snapshot().days[i].date`; on hit set selected index and return true; on miss leave index and return false. It reads local state only, so it never blocks.

PR 4 tests pin the repository's `visible().date` **and** `FixtureTrip::data().date`, not only the signal.

### QML layout

`D:\projects\tripplanner\client\qml\screens\PortsScreen.qml`.

- Ground: `Skin.kraft`. `JournalGrain` like Today.
- Empty: centered plate, `Ports.emptyLine`, `Skin.muted`, 14 px sans. No fixture banner.
- List: `ListView` on `Ports.ports`. Row height `Theme.diaryRowHeight` (72) without window, `Theme.diaryCriticalRowHeight` (98) with window.
- Name: `Skin.ink`, sans, 16 px, elide right.
- Date line: `Skin.muted`, 12 px.
- Window: `Skin.ink`, 12 px. Hidden when empty.
- Live row: `Skin.rule` leading edge, 3 px. No extra word.
- Contrast: name and window on kraft must pass `contrast_check.py` on all five skins.

QML stays off `http`, `XMLHttpRequest`, `WebSocket`, and `:8091`.

### CMake and gate

- Add `src/PortsViewModel.cpp` to `TP_SOURCES`.
- Add `qml/screens/PortsScreen.qml` to `QML_FILES`.
- `tst_ports_view_model.cpp` via `tp_add_cpp_test`.
- Add `D:\projects\tripplanner\client\tests\qml\tst_ports_screen.qml`.
- `word_budget_check.py`: add `Ports.emptyLine` to `CHROME`. Extend `BIND_RE`. Prefer model roles for rows.
- `verify-ui.ps1`: Ports C++ stays out of `artwork/` and must not include `QNetwork`. Brief 10 already allows Network in `artwork/`.

### Cache and load

Last-good file is **only** Brief 10’s:

```
<AppData>/TripPlanner/days/last-good.json
```

Ports does not write a second file. Size ~4 KB for 17 days (Brief 10).

Refresh: `current === true` → `Ports.refresh()`. That paints the current snapshot first, then
asks the repository to refresh (**K10**). The call returns at once, so the tab paints on the
frame of the tap. Last-good stays on screen for the whole request. No timer poll. Idle
(`TP_URL` empty) does not read the file.

---

## API / interface changes

### Before

```
Destinations.tabs[1] = { page: "stub", stubLine: "Port days arrive in a later slice." }
AppFrame Loader → StubScreen
TodayViewModel::create() news its own ArtworkSession
No Ports types
```

### After

```
Destinations.tabs[1] = { page: "ports", stubLine: "" }
AppFrame Loader → PortsScreen (objectName portsScreen)
TodayViewModel::instance()                     // PR 3; AppFrame binds Today first
TodayViewModel::tripRepository()               // PR 3 getter; returns ITripRepository *
ArtworkSession owned by Today                  // configure once in Today.create
ITripRepository::snapshot()                    // local state; answers at once
ITripRepository::refresh()                     // returns at once; delivers by signal
ITripRepository::selectDate(QDate)             // PR 4 add
TodayViewModel::selectDate(QDate)              // PR 4 wrapper (named here)
FixtureTrip::selectDate(QDate)                 // Brief 10
```

No PocketBase route change. No migration. Ports does not form the days URL.

---

## Data model changes

**Server: none.**

Do not add `arrival` or `all_aboard` here. Brief 12 owns those fields.

Do not add `port_plans`. Do not change T5 `places` rules.

**Client: ViewModel + screen.** Fixture JSON is unchanged. Do not add a `ports[]` array to `escape_day6.json`.

Brief 10 last-good JSON keeps identity fields now. PR 5 requires the same file to pass through `gangway_open` and `all_aboard` (**Brief 12 K9**). That write is Brief 10 / 12, not a Ports cache.

---

## Alternatives considered

| Alternative | Verdict |
|---|---|
| **A. Paint `escape_day6.json` days as Ports until the channel exists** | **Reject.** App-spec §12. PR 1 ships the empty plate. |
| **B. List T5 `places` through a new reference route** | **Reject.** Contract §7.2. Seed names do not match `port_name`. |
| **C. New `port_plans` collection** | **Reject for v1.** No extra facts. |
| **D. Ship app-spec §7.3 port plan** | **Reject.** Later slice. |
| **E. Include sea days as "At sea" rows** | **Reject.** The tab is Ports. |
| **F. `PortsChannel` or `ensureCalendar()` beside Brief 10** | **Reject.** Second login, second GET, second file. Consume `DayIdentityChannel::ensure()`. Visible-day-only last-good is a Brief 10 defect. |

---

## Security and privacy

- **Auth.** Same editor member as Brief 06b. T1 `listRule` is `AUTH && scope.members`.
- **T5 closed.** Do not list `places`.
- **Cache.** Brief 10 `last-good.json` only. Port names and dates. Do not write the bearer token.
- **No push.** Notification text stays generic.
- **QML.** No URL, no token. The ViewModel never exposes `token()`.
- **PII.** Traveler names do not appear on this tab.

---

## Observability

- `Ports.listState` as mapped above. Tests read it. QML does not paint it.
- Do not add a second log file. Use Brief 10 channel logs if they exist.
- Word-budget and contrast stay FAIL-closed in `verify-ui.ps1`.

---

## Rollout plan

1. **PR 1** replaces the stub with an honest empty screen. No Brief 10 wait.
2. **PR 2** lands the filter behind `setRows`. Device still empty.
3. **PR 3** uses Today’s session. AppFrame binds `Today` first. `Ports.refresh()` calls `ensure()` and filters `snapshot().days`.
4. **PR 4** tap-to-Today via `Today.selectDate` + `DayIdentityChannel::selectDate` + `FixtureTrip::selectDate`.
5. **PR 5** window line via `AshoreWindow::format`. Needs Brief 12 + last-good pass-through.

No feature flag. Do not restore the stub line after PR 1.

Look-lock: `--page ports`. One Programme crop of the empty plate (PR 1). One Programme crop of the 11-row list (PR 3). One crop of the live-row `Skin.rule` mark (PR 3, Halifax when `liveDate` is 2026-09-28).

---

## Test plan

Every case is written first and must fail before the code lands.

### Seam 1 — Destination honesty (PR 1)

| Case | Expect |
|---|---|
| Expected | `Destinations.tabs[1].page === "ports"` and `stubLine === ""`. `--page ports` loads `PortsScreen` (`objectName: "portsScreen"`). `Ports.isEmpty === true`. |
| Edge | Pack and Memories still `page === "stub"` with their stub lines. Rename `test_page_ports_is_stub` to `test_page_ports_opens_empty_screen`. |
| Error | Unknown id still reads as Today. `findNamed(..., "portsScreen")` is non-null. No `StubScreen` title + `Today.fixtureBanner`. |

Files: `D:\projects\tripplanner\client\tests\qml\tst_theme.qml`, `tst_ports_screen.qml`.

### Seam 2 — Empty plate (PR 1)

| Case | Expect |
|---|---|
| Expected | No channel, no rows → `isEmpty === true`, `emptyLine === "No ports yet"` |
| Edge | `tst_ports_view_model.cpp` pins `wordCount(emptyLine()) == 3` |
| Error | QML has no literal `"No ports yet"`. `CHROME_BUDGET` still 23 after the stub drop |

### Seam 3 — Land-day filter (PR 2)

| Case | Expect |
|---|---|
| Expected | Inject 17 `DAY_DEFS` as `DayIdentityRow` → 11 rows. First New York 26 Sep. Last Barcelona 12 Oct |
| Edge | Sea `Atlantic` drops. Empty `portName` drops. `kind: "drive"` drops |
| Error | Unsorted inject sorts by date. Duplicate dates keep both (stable by id) |

### Seam 4 — Format (PR 2)

| Case | Expect |
|---|---|
| Expected | Halifax → name `Halifax`, dateLine `28 Sep · Canada` |
| Edge | Empty country → `28 Sep` only. `Sydney NS` stays `Sydney NS` |
| Error | Invalid `QDate` → row omitted, not a crash |

### Seam 5 — Last-good vs live (PR 3)

| Case | Expect |
|---|---|
| Expected | Fake repository 17 days, `ready` → 11 rows, `listState === "ready"` |
| Edge | Second `refresh()` status 0 → rows stay 11, `listState === "offline"` |
| Edge | `refresh()` returns before the fake delivers. Rows painted at that instant are last-good, not empty |
| Error | `identityState === idle` (empty `TP_URL`) → empty plate, **zero** fixture titles. No `FixtureTrip` include in `PortsViewModel.cpp` |
| Error | `PortsViewModel.h` names no channel class and includes no `QNetwork` header |

### Seam 6 — Empty live vs last-good (PR 3)

| Case | Expect |
|---|---|
| Expected | `200` with only sea days (non-empty items) → Brief 10 replaces last-good → Ports filters to 0 → empty plate |
| Edge | First `200` with 0 items, no cache → empty plate, `listState === "empty"` |
| Error | Later `200` with 0 items after 11 land rows → Brief 10 keeps file → Ports keeps 11, `listState === "ready"`. 401 / 403 after 11 → keep 11. No error paragraph |

### Seam 7 — Tap (PR 4)

| Case | Expect |
|---|---|
| Expected | `activateRow(1)` emits `rowActivated(2026-09-28)`. AppFrame sets `destination === "today"`. `Today.selectDate` moves **both** `DayIdentityChannel::visible().date` and `FixtureTrip::data().date` to 28 Sep |
| Edge | `activateRow(-1)` and `activateRow(99)` are no-ops (no signal) |
| Error | Overlay idle → wrapper still calls `FixtureTrip::selectDate`. Miss date → channel index unchanged; Today occasions empty per Brief 10 |

### Seam 8 — Window (PR 5)

| Case | Expect |
|---|---|
| Expected | Halifax with `gangwayOpen=08:00`, `allAboardHhmm=16:30` → `AshoreWindow::format` → `ashore 8:00 – 4:30` |
| Edge | Other rows empty pair → third line hidden |
| Error | Brief 12 / pass-through absent → name + date only. Gate still green |

### Seam 9 — Network / word / contrast / session

| Case | Expect |
|---|---|
| Expected | `verify-ui.ps1` PASS after each PR |
| Edge | `PortsScreen.qml` matches no `http` / `QNetwork` / `:8091`. `PortsViewModel.cpp` contains neither `new ArtworkSession` nor `ArtworkSession::instance` |
| Error | Unknown bind name fails `word_budget_check.py`. `--page ports` with `TP_URL` set and no prior TodayScreen visit still has a configured channel (AppFrame `todayOwner`) |

---

## Open questions

| # | Item | Blocks | Owner |
|---|---|---|---|
| **Q1** | Brief 10 consume API | **Closed.** Adopt `DayIdentityChannel::ensure()`, `snapshot().days`, `days/last-good.json`. Not a rename. | — |
| **Q2** | NCL arrival / all-aboard numbers | PR 5 only | Brief 12 / Brief 05 Q1 |
| **Q3** | Brief 10 last-good pass-through of `gangway_open` / `all_aboard` | PR 5 only | Brief 10 / Brief 12 K9 |

PR 1–2 do not wait on Brief 10. **PR 3 waits on Brief 10’s full-trip `ensure()`**, not on a name map.

---

## Risks

| Risk | Severity | Mitigation |
|---|---|---|
| Brief 10 ships visible-day-only last-good | High | That is a Brief 10 defect. Brief 16 does not add a GET. Review rejects a one-stop cache sold as the trip. |
| Second `ArtworkSession` or unconfigured `--page ports` | High | **K6**. AppFrame binds `Today` first. Test greps `new ArtworkSession` and `ArtworkSession::instance` out of `PortsViewModel.cpp`. Pin `--page ports` with `TP_URL` set still sees a configured repository. |
| A blocking transport freezes the tab tap | **High** | **K10**. Paint last-good first, then refresh. TDD 01 Phase 3 step 3.2 deletes the nested `QEventLoop`. A test asserts the first paint precedes any reply. |
| `PortsViewModel` binds to a concrete channel and cannot take a store later | **High** | **K5** / **K6**. The only data seam is `ITripRepository`. A grep test fails a channel type in `PortsViewModel.h`. |
| Someone paints fixture `portTitle` | High | Seam 5. No `FixtureTrip` include. Idle → empty plate. |
| Overlay date stale after tap | High | **K15**. PR 4 pins both channel `visible()` and fixture date. |
| Scope creep into §7.3 | Medium | Non-goals. |
| Word-budget regression | Medium | Model roles. Stub drop keeps budget at 23. |
| Artwork-client not a Scope A member | Medium | Empty plate. Not a crash. |

---

## PR Plan

Each PR is independently reviewable and leaves both gates green. Tests land in the same PR as the code, written first. PR 1 and PR 2 do not wait on Brief 10. **PR 3 is blocked until Brief 10 `DayIdentityChannel::ensure()` lists the full trip.**

### PR 1 — Honest Ports destination

- **Title:** Replace the Ports stub with an honest empty screen
- **Files:** `D:\projects\tripplanner\client\qml\Destinations.qml`; `D:\projects\tripplanner\client\qml\AppFrame.qml`; `D:\projects\tripplanner\client\qml\screens\PortsScreen.qml`; `D:\projects\tripplanner\client\src\PortsViewModel.h`; `D:\projects\tripplanner\client\src\PortsViewModel.cpp`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\tst_ports_view_model.cpp`; `D:\projects\tripplanner\client\tests\qml\tst_theme.qml`; `D:\projects\tripplanner\client\tests\qml\tst_ports_screen.qml`; `D:\projects\tripplanner\client\tools\word_budget_check.py`
- **Depends on:** none
- **Changes:** `page: "ports"`, empty `stubLine`. Loader grows `portsPage` with `objectName: "portsScreen"`. ViewModel: `isEmpty` true, `emptyLine` three words. Rename `test_page_ports_is_stub` to `test_page_ports_opens_empty_screen` and find `portsScreen`. Extend `BIND_RE`. Add `Ports.emptyLine` to CHROME. `CHROME_BUDGET` stays 23. No channel. No fixture read.

### PR 2 — Land-day filter and row format

- **Title:** Filter land days and format Ports rows
- **Files:** `D:\projects\tripplanner\client\src\PortsViewModel.h`; `D:\projects\tripplanner\client\src\PortsViewModel.cpp`; `D:\projects\tripplanner\client\tests\tst_ports_view_model.cpp`; `D:\projects\tripplanner\client\tests\qml\tst_ports_screen.qml`
- **Depends on:** PR 1
- **Changes:** Pure `isLandDay` + `formatDateLine` + `setRows`. Inject 17 `DayIdentityRow` values (or a local twin of that struct if Brief 10 headers are not in tree). Pin 11 rows. Production path still empty.

### PR 3 — Bind Brief 10 last-good

- **Title:** Paint Ports from the trip repository snapshot
- **Files:** `D:\projects\tripplanner\client\src\PortsViewModel.cpp`; `D:\projects\tripplanner\client\src\PortsViewModel.h`; `D:\projects\tripplanner\client\src\TodayViewModel.h/.cpp` (`instance()`, `tripRepository()`); `D:\projects\tripplanner\client\qml\AppFrame.qml` (`todayOwner: Today`; extend `onCurrentChanged`); `D:\projects\tripplanner\client\tests\tst_ports_view_model.cpp`; `D:\projects\tripplanner\client\tests\qml\tst_ports_screen.qml`; `D:\projects\tripplanner\client\tests\qml\tst_theme.qml`
- **Depends on:** PR 2, **TDD 01 Phase 3 step 3.1** for `ITripRepository`, **step 3.2** for the asynchronous transport, and Brief 10's full-trip last-good behind that interface
- **Changes:** `setTripRepository` from `TodayViewModel::instance()`. `refresh()` paints `snapshot()` first, then calls `refresh()`; it re-applies on `snapshotChanged`. Fake repository: 17 → 11; status 0 after success keeps 11; idle → empty; empty `200` after 11 keeps 11; sea-only `200` → empty. A test asserts the first paint happens before any reply arrives. No `new ArtworkSession` and no `ArtworkSession::instance()` in Ports. No concrete channel type and no `QNetwork` in `PortsViewModel.h`. No `FixtureTrip` include. `--page ports` with `TP_URL` set: Today is constructed, the repository is configured, the list is not a fake empty. `everVisited` still set.

### PR 4 — Tap a port to open that Today

- **Title:** Open Today on the tapped port date
- **Files:** `D:\projects\tripplanner\client\qml\AppFrame.qml`; `D:\projects\tripplanner\client\qml\screens\PortsScreen.qml`; `D:\projects\tripplanner\client\src\PortsViewModel.cpp`; `D:\projects\tripplanner\client\src\TodayViewModel.h/.cpp` (`selectDate` wrapper); the `ITripRepository` header and its live implementation (`selectDate`); `D:\projects\tripplanner\client\tests\tst_ports_view_model.cpp`; `D:\projects\tripplanner\client\tests\qml\tst_ports_screen.qml`; `D:\projects\tripplanner\client\tests\tst_today_view_model.cpp`
- **Depends on:** PR 3 and Brief 10 `FixtureTrip::selectDate`
- **Changes:** Locked tap sequence (**K15**). Tests pin overlay `visible().date` and fixture `data().date`.

### PR 5 — Ashore window third line

- **Title:** Show Brief 12 ashore windows on Ports rows
- **Files:** `D:\projects\tripplanner\client\src\PortsViewModel.cpp`; `D:\projects\tripplanner\client\qml\screens\PortsScreen.qml`; `D:\projects\tripplanner\client\tests\tst_ports_view_model.cpp`; `D:\projects\tripplanner\client\tests\qml\tst_ports_screen.qml`
- **Depends on:** PR 2, Brief 12 `AshoreWindow::format`, Brief 10 last-good pass-through of `gangway_open` / `all_aboard`
- **Changes:** Call `AshoreWindow::format`. Hide when empty. Do not invent a Ports formatter.

PR 1 is the disabled-nav honesty ship. PR 2 is mergeable without a server. PR 3 is the first live list. PR 4 and PR 5 are additive.

---

## References

- `D:\projects\tripplanner\docs\product-spec.md` §6.1–6.2, §9.7, §17.3
- `D:\projects\tripplanner\docs\app-spec.md` §5.5, §7.3, §12
- `D:\projects\tripplanner\docs\access-control-contract.md` §4 T5, §7.2
- `D:\projects\tripplanner\docs\design-brief-05-trip-day-occasion.md` K6, K7, K15
- `D:\projects\tripplanner\docs\design-brief-06-ui-appearance.md` K7, K12
- `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md`
- `D:\projects\tripplanner\docs\design-brief-09-hero-captions.md`
- `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-d00b31e7.md` Brief 10
- `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-132c4b64.md` Brief 12
- `D:\projects\tripplanner\client\qml\Destinations.qml`
- `D:\projects\tripplanner\client\src\TodayViewModel.cpp:147–155`
- `D:\projects\tripplanner\client\src\theme\SkinController.h`
- `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js` `DAY_DEFS`

---

## Revision Summary

Rev 2 closed review issues 1–7. Rev 3 closes issues 8–9. Rev 4 is the architecture pass against
TDD 01.

**Rev 4, 2026-08-14.**

- **K5** / **K6**: `PortsViewModel` depends on `ITripRepository` (TDD 01 Phase 3 step 3.1), not on a concrete channel. `TodayViewModel::tripRepository()` replaces `dayIdentityChannel()`. `FixtureRepository`, the live implementation, and a test fake all serve this screen unchanged.
- **K5**: Ports names no channel class anywhere. Per TDD 01 §4 invariant I3, a client subject type is a descriptor on the one `AssetChannel`, so a class name is Brief 10's private detail.
- **K10**: nothing blocks a visible screen. `Ports.refresh()` paints last-good first, then refreshes. The transport is asynchronous (TDD 01 Phase 3 step 3.2, which deletes the nested `QEventLoop`).
- **K15**: `selectDate` reads local state and returns at once.
- No change to **K2**. Ports still refuses T5 `places` and reads scoped `days`. That decision was correct.

- **Issue 1.** Dropped `DayChannel`, `ensureCalendar()`, `calendar.json`, and `src\days\`. PR 3 consumes `DayIdentityChannel::ensure()` and `snapshot().days`. Visible-day-only last-good is a Brief 10 defect. PR 5 uses `AshoreWindow::format` and Brief 12 pass-through fields.
- **Issue 2.** K9 and Seam 6 pin four cases. Empty `200` does not overwrite last-good. Sea-only non-empty `200` replaces, then filters to empty.
- **Issue 3.** One tap sequence. `TodayViewModel::selectDate` is a Brief 16 PR 4 wrapper over `DayIdentityChannel::selectDate` and `FixtureTrip::selectDate`. Tests pin both dates.
- **Issue 4.** Live mark is `Skin.rule`. Not `Skin.gold`.
- **Issue 5.** Q1 closed. PR 3 is blocked on Brief 10’s real API, not a rename.
- **Issue 6.** Rename `test_page_ports_is_stub`. Find `portsScreen`. Bind `refresh()` to Loader `current`.
- **Issue 7.** Allow-list + 3-word pin in the ViewModel test. The 23-word gate drops the stub line only.
- **Issue 8.** Ports does not use `ArtworkSession::instance()`. AppFrame binds `Today` at frame scope so `Today.create()` configures the session before `Ports.refresh()`. Ports takes `TodayViewModel::instance()->dayIdentityChannel()`.
- **Issue 9.** `onCurrentChanged` keeps `everVisited = true`, then calls `Ports.refresh()` when the Ports page is current.

---

*End of Design Brief 16.*
