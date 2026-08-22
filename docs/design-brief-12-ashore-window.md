# Design: Brief 12 — Ashore Window Channel (Fixture Item 5)

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 12 — ashore window |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-08-14 |
| **Status** | Locked. Unbuilt. After Wave 5 / brief 10. Waves 3–4 done; `ITripRepository` is on master. |
| **Depends on** | Briefs 01–05 and 07–09 in tree. Brief 06 fixture client. **TDD 01 Phase 1** (the access kernel, model-level hooks). **TDD 01 Phase 3, steps 3.1 to 3.4** for the client half. **Brief 10 day identity** (`ITripRepository`, `days/last-good.json`) for the visible day. |
| **Immediate use** | The diary-head line `Today.ashoreRange` / `Today.hasAshoreRange` under the date. |
| **Generation host** | None. These are curated ship-local times. No worker. No model. |
| **Numbering** | This brief is **12**. Cross-brief references use the full form, for example **Brief 10 K5**, **Brief 05 K12**, or **Brief 13**. |

This document locks the ashore window. K table and PR Plan are the contract.

**Key Decision numbering:** all **K1–K22** below are **Brief 12** decisions.

**Where this brief and Brief 06 disagree, this brief wins for the diary-head window only.** Brief 06 still owns look-lock chrome. Brief 13 still owns the leave-by engine. This brief owns the shared time fields those later briefs must read.

**Where this brief and Brief 10 disagree on `days` payload, this brief wins for the seven time fields only.** Brief 10 owns `ship_time_offset_min` and persists it in PR 1. Brief 10 also owns trip pick, pager, last-good file path, and the sync states. Brief 12 PR 4 extends `DayIdentityRow` / `DayIdentityProject` / `DayIdentityCache`. It does not add a second days GET.

**This brief runs after TDD 01 Phase 1.** `assertDayAshore` is an `AFTER_WRITE` check, and
`AFTER_WRITE` runs on `*Request` hooks today. An `app.save()` write skips those hooks entirely
(TDD 01 §5, invariant I1), and the seed and every hook-side write use `app.save()`. A validator
that the seed path never reaches is not a validator. Phase 1 moves enforcement to
`onRecordCreate` and `onRecordUpdate`, which no write can skip. Land this brief after that.

---

## Overview

Today paints `Today.ashoreRange` under the date in `D:\projects\tripplanner\client\qml\screens\TodayScreen.qml`. The string is a pass-through of fixture `ashoreRange`. Only Halifax in `D:\projects\tripplanner\client\fixtures\escape_day6.json` has `"ashoreRange": "ashore 8:00 – 4:30"`. Other days hide the line. This is the day’s ashore / all-aboard window. It is not the leave-by countdown.

This brief puts the window on the **Brief 10 day identity row**. The server `days` row gains structured ship-local times. The same Brief 10 GET already lists the trip calendar. Brief 12 extends `DayIdentityRow` so last-good carries those times. The client formats the pair with one helper. The helper reproduces the existing Halifax sentence. Agents do not type a new line.

There is no second Network stack. There is no `AshoreChannel`. There is no GET-by-date. Fixture `ashoreRange` stays the miss path when the channel is idle or last-good is empty. A successful live row with no pair hides the line. Last-good never blanks a painted window on a failed fetch.

Brief 13 will consume the same field names. The only gangway-queue column is `gangway_queue_min`.

---

## Background and motivation

### Current state

| Piece | State |
|---|---|
| Diary head | `D:\projects\tripplanner\client\qml\screens\TodayScreen.qml:176–187`. `text: Today.ashoreRange`. `visible: Today.hasAshoreRange`. Height swaps `Theme.diaryHeadWithAshore` (52) vs `Theme.diaryHeadDateOnly` (34). |
| ViewModel | `TodayViewModel::ashoreRange()` at `D:\projects\tripplanner\client\src\TodayViewModel.cpp:480–487` returns `m_fixture->data().ashoreRange`. `hasAshoreRange()` is `!ashoreRange().isEmpty()`. |
| Fixture | `D:\projects\tripplanner\client\fixtures\escape_day6.json:96`. One day (Halifax, `2026-09-28`) has the string. That day also has display `allAboard: "4:30"` (`:103`) for Leave-by chrome. Other days omit `ashoreRange`. |
| Parser | `D:\projects\tripplanner\client\src\fixture\TripDataParser.cpp:91` copies `ashoreRange` as text. `TripData.h:63` holds one `QString`. No structured open/close. |
| Word budget | `Today.ashoreRange` is in the CHROME allow list in `D:\projects\tripplanner\client\tools\word_budget_check.py:40`. `tst_hero_chrome.cpp:48–57` pins Today chrome without the caption at **21** words. Halifax `ashoreRange` is **4** words (`ashore`, `8:00`, `–`, `4:30`). |
| QML tests | `D:\projects\tripplanner\client\tests\qml\tst_day_pager.qml` pins overlap, visibility, and head height. `tst_theme.qml:215` pins the Halifax string. |
| Server `days` | `D:\projects\tripplanner\pb\pb_migrations\002_collections.js:66–80`. Fields: `trip`, `date`, `kind`, `port_name`, `country`, `currency`, `ship_time_offset_min`. **No arrival. No gangway. No all-aboard.** |
| Segments | `002_collections.js:52–64`. Kinds `sail` / `flight` / `drive` / `stay`. One sail row covers the whole Escape. **Brief 05 K16** left `days.segment` out. Segments are not port calls. |
| Occasion templates | `D:\projects\tripplanner\pb\pb_hooks\timeline_lib.js:87–128`. Port template: ashore transit `08:00–09:00`, return `15:00–16:30`. These are occasion shells, not the published call window. |
| Seed | `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js` `DAY_DEFS` and `D:\projects\tripplanner\tools\escape-timeline-drafts.mjs`. No call times. **Brief 05 Q1** left official NCL times open. `seed-escape-timeline.mjs:72–82` allow-lists day fields and would drop new keys unless PR 2 writes them. |
| Product | `D:\projects\tripplanner\docs\product-spec.md` §6.1 effective time ashore. §6.4 leave-by uses `all_aboard` as the hard departure. §9.2 / §10.2: ship time is the itinerary clock. |
| Brief 10 | `D:\projects\tripplanner\docs\design-brief-10-day-identity.md`. `ITripRepository` plus the day-identity descriptor on `AssetChannel`; row type `DayIdentityRow`. GET is `days?filter=trip="<id>"&sort=+date&perPage=50`, asynchronous. Last-good is one file `<AppData>/TripPlanner/days/last-good.json`, an interim store. Fields today: `id`, `date`, `kind`, `port_name`, `country`, `scope`, `ship_time_offset_min`. States: `idle` / `checking` / `ready` / `offline` / `failed`. No `fetchOk`. No per-date GET. The channel does not write ashore into `TripData`. **Brief 10 K22** keeps artwork and caption on their own day GET. |
| Leave-by chrome | `LeaveByViewModel::leaveByMeta()` at `D:\projects\tripplanner\client\src\LeaveByViewModel.cpp:113–118` composes `"All aboard %1 · %2"` from fixture display `allAboard` (`"4:30"`). **Brief 13** replaces that engine. This brief must not rewrite that string. |

### Pain this brief closes

1. The window is authored JSON. Halifax has a line. Sydney, Ponta Delgada, and every other port hide it.
2. The server day has no call times. Brief 13 cannot start from a real all-aboard.
3. A second channel would GET the same `days` list Brief 10 already holds.
4. Agents must not invent a new sentence. The painted line must come from structured times plus a locked format.

### What this is not

- The leave-by countdown, slack bar, walk ETA, or subtraction sheet (**Brief 13**).
- Group dots (**Brief 14**).
- Effective-hours Display type on the port-plan screen (`docs\app-spec.md` §7.3, **Brief 16**). That screen may later subtract tender and queue from these same fields. It does not paint `Today.ashoreRange`.
- Occasion diary rows (**Brief 11**). “Off the ship” at 9:15 AM is not the window.
- A worker, a pack, or a generated sentence.
- A second days GET or a `fetchOk` flag.

---

## Goals and non-goals

### Goals

1. **`ashoreRange` comes from server day times**, not from a hand-typed fixture sentence, once Brief 10 has a last-good calendar.
2. **One schema for Brief 12 and Brief 13.** All-aboard, gangway-open, and gangway-queue have one name each. The queue name is `gangway_queue_min`.
3. **A locked format function.** The Halifax line stays `ashore 8:00 – 4:30`. No new copy.
4. **Hide when the visible last-good row has no pair.** Sea days stay date-only. A successful incomplete port also hides.
5. **Last-good never blanks** a known window on a failed or offline fetch. A successful list may replace that window.
6. **Fixture miss path.** Idle channel or empty last-good still reads `ashoreRange` from `escape_day6.json`.
7. **Thin client.** Reuse Brief 10’s trip-scoped days GET and `ArtworkTransport`. No second Network stack. No Network in QML.
8. **Gate coverage.** Every seam gets expected, edge, and error cases. Server 99% line / 95% branch. Client gate stays separate.

### Non-goals

- Leave-by arithmetic, GPS, offline tiles, or a live clock (**Brief 13**).
- Group positions (**Brief 14**).
- A new collection, worker, request tool, or pack twin.
- A stored display sentence on `days`.
- Official NCL scrape. Seed is curator data (**Brief 05 Q1** stays open).
- Device registration, SQLite store, full sync, or installer (shared lock).
- Push text that names all-aboard.
- A change to Leave-by fixture strings in this brief.
- QML that computes a range.
- GET-by-date or a second days list.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **Put the window on the Brief 10 `DayIdentityRow`.** Add optional time fields to `days`. Do **not** add an `ashore_windows` collection. Do **not** add `AshoreChannel`. Do **not** GET by date. | Times are itinerary facts, not generated artifacts. Brief 10 already lists `days?filter=trip="<id>"&sort=+date&perPage=50`. A second poll would duplicate that GET and invite a second schema. See Alternatives A1. |
| **K2** | **Agents do not author the display sentence.** The painted line is `AshoreWindow::format(gangway_open, all_aboard)`. | Product ruling. The only existing chrome is the Halifax fixture string. The helper must reproduce that string. |
| **K3** | **Locked format:** `"ashore " + h12(open) + " – " + h12(close)`. The dash is U+2013 with one space on each side. `h12` is 12-hour clock **without** AM/PM and **without** a leading hour zero. Midnight is `12:00`. Noon is `12:00`. | Pins `08:00`/`16:30` → `ashore 8:00 – 4:30`. That is the string in `escape_day6.json:96`, `tst_today_view_model.cpp:206`, `tst_theme.qml:215`, and `tst_day_pager.qml:175`. Do not invent “ashore 08:00-16:30”, “8am–4:30pm”, or “all aboard 4:30”. |
| **K4** | **Canonical stored times are zero-padded 24h `HH:MM` ship-local.** Reuse `timeline_lib.parseShipTime` (`D:\projects\tripplanner\pb\pb_hooks\timeline_lib.js:31–40`). **Brief 05 K12** already locked this for occasions. | One parse. Unpadded `"8:00"` is invalid on the server. Display padding is the format helper’s job. |
| **K5** | **A window exists only when both `gangway_open` and `all_aboard` parse.** `hasAshoreRange` stays `!ashoreRange().isEmpty()`. | One missing bound is incomplete. Do not paint “ashore 8:00 –”. |
| **K6** | **A successful calendar list is truth for every date in that list.** Last-good is Brief 10’s one file `<AppData>/TripPlanner/days/last-good.json`, an interim store that TDD 01 Phase 3 step 3.5 folds into `LocalStoreRepository` (**Brief 10 K26**). Failed or offline fetch keeps the snapshot (**Brief 10 K5**) and the visible row still paints if `hasWindow`. **The sync-state chip then shows `Offline` or `Sync failed`** (`D:\projects\tripplanner\docs\app-spec.md` §5.2), so a week-old window never reads as today's. A successful list replaces the snapshot. If the visible row has no pair, hide. Do not restore a stale pair for that date. A sea-day hide does not clear another date’s row. | Shared lock: last-good never blanks on transport fail. A stale all-aboard with no staleness signal is the one number a traveler must not trust silently. Live incomplete port must not keep yesterday’s Halifax window. Paging must not leak. |
| **K7** | **Paint order:** (1) source `live` or `lastGood` and that day `hasWindow` → format. (2) source `fixture` → fixture `ashoreRange`. (3) Else empty (hide). In-flight `checking` still uses (1) when last-good already has a pair. `offline` / `failed` still uses (1) from the kept snapshot, with the sync chip visible (**K6**). | Same last-good / fixture shape as **Brief 09 K26**, with no bundle. Fixture is the miss path. After a successful empty or incomplete live row, fixture must not come back. |
| **K8** | **No second Network stack, and no blocking call.** Brief 12 issues no request of its own. It reads the day row that the day-identity descriptor already fetched over the **asynchronous** transport seam `IAssetTransport`. Do not cite `QNetworkArtworkTransport`; TDD 01 Phase 3 step 3.2 deletes its nested `QEventLoop` at `D:\projects\tripplanner\client\src\artwork\QNetworkArtworkTransport.cpp:42–44`. **A channel call never blocks a visible screen.** The cache paints first. The network repaints later. Brief 12 adds no `find_package` Network, no new channel class, and no new type on `ArtworkSession`. | Shared lock plus TDD 01 **I2**. A diary-head line that waits on a round trip is the blocking spinner app-spec §5.2 forbids. |
| **K9** | **PR 4 extends Brief 10 projection.** Add the seven time fields to `DayIdentityRow`, `DayIdentityProject`, and `DayIdentityCache`. Each field is **named and typed**; there is no untyped `extra` object (**Brief 10 K26**). `ship_time_offset_min` is already there: Brief 10 PR 1 persists it. Persist the seven on each object in `days/last-good.json`. Sync state stays `idle` / `checking` / `ready` / `offline` / `failed`. Do **not** add `fetchOk`. Do **not** invent `DayRecord` or a per-date GET. Artwork and caption keep their own day GET (**Brief 10 K22**). | `TodayViewModel` cannot paint a field the cache drops. The GET already returns the new columns once migration 013 lands. A named field fails a test when it goes missing; a bag of unknown keys does not. |
| **K10** | **Brief 13 consumes the field table in “Brief 13 contract” below.** It must not invent `allAboardAt`, `gangwayOpenAt`, `queue_min`, or a sibling collection. `days.all_aboard` is `departure_time` in product-spec §6.4. `days.gangway_open` is **not** a leave-by input. **`gangway_queue_min` is the only gangway-queue column.** Brief 13 maps any draft `queue_min` to this name. | The two briefs share one schema. A second queue column would fork leave-by math. |
| **K11** | **Do not build the leave-by engine or group dots.** Fixture `leaveBy`, `slackMinutes`, `groupRows`, and `LeaveByViewModel` stay as they are. | Tracker order: 12 → 13 → 14. |
| **K12** | **Fixture `allAboard: "4:30"` is Leave-by display miss-path.** It is not the canonical 24h field. Add fixture keys `gangwayOpen` and `allAboardHhmm` (`"08:00"` / `"16:30"`). Do not rename `allAboard` in this brief. | `LeaveByViewModel::leaveByMeta()` reads the 12h string. A silent type change would break Leave-by chrome and `tst_hero_chrome.cpp`. |
| **K13** | **Seed is curator data, and it carries a per-day `ship_time_offset_min`.** Default every Escape **port** day to `arrival=08:00`, `gangway_open=08:00`, `all_aboard=16:30`, `tender=false`, minute fields `0`. Halifax is that same pair so the format pin holds. Sea, embark, and disembark write empty string / `false` / `0` on every upsert. **Every day of the trip, of every kind, also gets one `ship_time_offset_min` value from the curator offset table.** The seed writes that column per day; it never writes literal `0` for all seventeen rows. This brief owns the `days` time columns, so the offset table lands here. Official NCL call times remain **Brief 05 Q1**. | Occasion templates already use 08:00 / 16:30. A re-seed that omits empty keys would leave a stale window on a day that became sea. The offset is the harder defect: `tools/seed-escape-timeline.mjs:81` writes literal `0` today, so a sailing that advances about six hours eastbound reads as UTC on every day, and Brief 13 computes leave-by against the wrong clock. |
| **K14** | **Test first.** Every new behavior starts as a failing test. Every seam has expected, edge, and error cases. | `D:\projects\tripplanner\CLAUDE.md`. |
| **K15** | **`Today.ashoreRange` stays a CHROME bind.** The Halifax formatted line stays 4 words so the Today chrome pin of **21** holds. A longer legal pair (example `ashore 12:00 – 11:59`) is still 4 words. Do not add a wrap. | Word-budget gate. Contrast stays `Skin.muted` on `Skin.card`. No new literal. |
| **K16** | **No new collection. No new access template.** Fields land on existing T1 `days`. Scope A. Superuser is break-glass for seed. | **Brief 05 K3**. Call times are trip-shared itinerary, not private. |
| **K17** | **No worker, no request tool, no pack twin, no `CAPTION_OF`-style table.** Validation is pure `ashore_lib.js` plus an `AFTER_WRITE` check on `days`. The check registers in the **dispatch** module, not in `scope_lib.js`. TDD 01 Phase 1 splits that 435-line file into `pb/pb_hooks/access/` and `pb/pb_hooks/dispatch/`, and the `AFTER_WRITE` engine at `scope_lib.js:230–408` moves to `dispatch/`. Land this brief after that split and register `assertDayAshore` in its new home. | Nothing is generated. A pack would twin numbers the seed already holds. `scope_lib.js` is the churn hotspot (12 of 54 commits); adding one more entry to the half that is about to move guarantees a merge conflict and a second edit. |
| **K18** | **Same-calendar-day paint.** If `all_aboard` minutes are less than `gangway_open` minutes, the pair is still valid (overnight call). Format still prints two clocks and no date. Brief 13 owns wrap arithmetic. Escape has no overnight port in `DAY_DEFS`. | Do not reject a legal wrap. Do not invent “ashore 8:00 – 1:00 next day”. |
| **K19** | **Editors may correct times.** `AFTER_WRITE` rejects malformed `HH:MM` and negative minute fields. It does not require a pair on `kind=port`. Incomplete port rows stay legal so a curator can save one bound. The client hides that row (**K5**, **K6**). | A required pair would block seed of a new port before times are known. |
| **K20** | **Notification text stays generic.** All-aboard never enters a push title or body. | Existing product law. **Brief 13** may later fire a local leave-by notice; that notice still uses the generic lock-screen text until a later ruling. |
| **K21** | **QML is unchanged.** Binds stay `Today.ashoreRange` and `Today.hasAshoreRange`. Diary-head geometry stays in `Theme.qml`. | **Brief 06 K7**. QML computes nothing. |
| **K22** | **`HH:MM` parsing and 12-hour formatting live in `TimeDomain`, not in this brief.** `TimeDomain` is the Plane 4 module of TDD 01 §6.4. It owns ship-time offset resolution, `HH:MM` parsing, 12-hour formatting, the `DeviceClock` model, and offset propagation. `AshoreWindow` keeps one function, `format(open, close)`, and calls `TimeDomain` for both halves. **Do not declare a local parse or a local `h12`.** Brief 13 makes the same call for `parseShipHhmm` and `formatShip12`; one module answers both. `AshoreWindow` stays pure C++ under `D:\projects\tripplanner\client\src\ashore\`: no `QObject`, no Qt Network, no Qt UI types. Server twin `ashore_lib.js` parses and validates only. It does not format. | Briefs 12 and 13 each declared the same two functions. That is the copy defect of TDD 01 **I3**, one layer down, and it is how two clocks drift apart. product-spec §10.2 makes ship time canonical, so one module owns it. Format tests live in `tst_ashore_window.cpp` so they do not need QML. |

---

## Proposed design

### High-level architecture

```mermaid
flowchart TB
  subgraph server [SERVER-2019 :8091]
    Days["days + arrival / gangway_open / all_aboard / tender*"]
    Lib[ashore_lib.js pure]
    Hook["denorm AFTER_WRITE assertDayAshore"]
    Seed[seed-escape-timeline.mjs]
  end

  subgraph phone [Qt client]
    DayCh[AssetChannel day-identity descriptor]
    Repo[ITripRepository]
    Cache["AppData/TripPlanner/days/last-good.json"]
    Win[AshoreWindow format / hasWindow]
    VM[TodayViewModel.ashoreRange]
    Fix[fixture ashoreRange miss]
    QML[TodayScreen.qml diary head]
  end

  Seed --> Days
  Days --> Hook
  Hook --> Lib
  DayCh -->|"GET days filter=trip sort=+date perPage=50, asynchronous"| Days
  DayCh --> Cache
  Cache --> Repo
  Fix --> Repo
  Repo --> Win
  Win --> VM
  VM --> QML
```

Brief 10 owns the descriptor, the repository, and the cache file. Brief 12 PR 4 extends the row projection. Brief 12 owns `Lib`, the new `days` fields, `Win`, and the ViewModel paint order.

### Paint sequence

```mermaid
sequenceDiagram
  participant QML as TodayScreen.qml
  participant VM as TodayViewModel
  participant Repo as ITripRepository
  participant PB as days on :8091
  participant Fix as FixtureRepository

  QML->>VM: ashoreRange / hasAshoreRange
  VM->>Repo: visibleDay and visibleSource
  alt source live or lastGood and the row hasWindow
    Repo-->>VM: gangway_open / all_aboard
    VM->>VM: AshoreWindow::format
    VM-->>QML: ashore 8:00 – 4:30
  else source fixture
    Repo->>Fix: day.ashoreRange
    Fix-->>QML: fixture string or empty
  else the row has no pair
    VM-->>QML: empty hide
  end
  Repo->>PB: GET days?filter=trip=id&sort=+date&perPage=50
  Note over Repo,PB: Brief 10 calendar GET, asynchronous. Brief 12 adds fields to the same list. No date filter.
```

### Display format (locked)

Inputs are canonical `HH:MM`. Output is the chrome string.

```
format("08:00", "16:30") -> "ashore 8:00 – 4:30"
format("00:00", "12:00") -> "ashore 12:00 – 12:00"
format("09:05", "17:00") -> "ashore 9:05 – 5:00"
format("",     "16:30") -> ""
format("08:00", "")     -> ""
format("08:00", "7:00") -> ""    // unpadded close is invalid
```

Prefix word `ashore` is the word already in the fixture. It is not new copy. The helper may not take a prefix argument.

`h12` rules:

| `HH:MM` | `h12` |
|---|---|
| `00:00` | `12:00` |
| `00:30` | `12:30` |
| `08:00` | `8:00` |
| `11:59` | `11:59` |
| `12:00` | `12:00` |
| `12:01` | `12:01` |
| `16:30` | `4:30` |
| `23:59` | `11:59` |

No AM/PM. Minutes stay two digits. Hour has no leading zero.

### Last-good and hide

Last-good is Brief 10’s one calendar file. Brief 12 does not write a second cache.

`ITripRepository::syncState()` is the state signal, and `visibleSource()` names the source. There is no per-row `fetchOk`.

| Sync state | Visible last-good row | Paint |
|---|---|---|
| `idle` | ignored (file not read) | fixture `ashoreRange` |
| `checking` / `ready` / `offline` / `failed` | both bounds parse | format |
| `checking` / `ready` / `offline` / `failed` | missing, one bound, or empty | hide |
| any configured state | last-good empty (never fetched) | fixture `ashoreRange` |

Worked rows:

| Visible date | Sync state | Last-good pair for that date | Paint |
|---|---|---|---|
| Halifax | `ready` | `08:00` / `16:30` | format |
| Halifax | `offline` / `failed` | previous `08:00` / `16:30` | previous format, **plus the sync chip** (**K6**) |
| Halifax | `offline` / `failed` | none (empty last-good) | fixture `ashore 8:00 – 4:30` |
| Halifax | `ready` | incomplete (one bound or both empty) | **hide.** Do not restore a stale pair. Do not use fixture. |
| Sea day | `ready` | empty | hide |
| Sea day | `idle` | ignored | fixture empty → hide |
| Sydney | `ready` | seeded `08:00` / `16:30` | format |
| Sydney | `idle` | ignored | fixture empty → hide |

Paging must not leak. The Halifax row stays on Halifax. A sea-day hide does not clear it.

A successful list **replaces** the snapshot (**Brief 10** write rule). If that list’s Halifax row is incomplete, last-good Halifax has no pair. Paint hides. That is live truth, not a blanked cache after a failed GET.

### Brief 10 contract

The brief is `D:\projects\tripplanner\docs\design-brief-10-day-identity.md`. Brief 12 PR 1–3 do not need it. Brief 12 PR 4 extends it.

GET (unchanged path, richer fields after migration 013):

```
GET /api/collections/days/records?filter=trip="<id>"&sort=+date&perPage=50
```

Last-good path (unchanged):

```
<AppData>/TripPlanner/days/last-good.json
```

`DayIdentityRow` after PR 4 (Brief 10 fields plus Brief 12 fields):

```cpp
// D:\projects\tripplanner\client\src\artwork\DayIdentity.h
struct DayIdentityRow {
    QString id;
    QDate date;
    QString kind;
    QString portName;
    QString country;
    QString scope;
    QString portTitle;
    int dayNumber{0};
    int shipTimeOffsetMin{0};  // days.ship_time_offset_min — Brief 10 PR 1 owns this field
    // Brief 12 — persist on last-good. Empty string / 0 / false when absent.
    QString arrival;           // days.arrival
    QString gangwayOpen;       // days.gangway_open
    QString allAboardHhmm;     // days.all_aboard  (not fixture display "4:30")
    bool tender{false};
    int tenderOutMin{0};
    int tenderBackMin{0};
    int gangwayQueueMin{0};    // days.gangway_queue_min
};
```

Rules:

1. `DayIdentityProject` copies these keys from each PocketBase item. It does not invent times.
2. `DayIdentityCache` writes them on every day object in `last-good.json`, each one named and typed. Missing keys on read become empty / `false` / `0`.
3. Sync state stays `idle` / `checking` / `ready` / `offline` / `failed`. Do not add `fetchOk`.
4. Visible date is the day the repository reports, not `QDate::currentDate()`.
5. Empty `TP_URL` leaves the channel `idle`. Brief 12 then uses the fixture miss path (**Brief 10 K6**).
6. Brief 12 does not list `days` itself and starts no request of its own.

Who edits what in PR 4:

| File | Owner in PR 4 |
|---|---|
| `DayIdentity.h` | add the seven call-time fields (`ship_time_offset_min` is already there) |
| `DayIdentityProject.cpp` | parse them from the list item |
| `DayIdentityCache.cpp` | persist / restore them |
| `tst_day_identity_project.cpp` / `tst_day_identity_cache.cpp` | pin Halifax pair and a sea-day empty row |
| `TodayViewModel.cpp` | paint order **K7** from `visible()` |

### Brief 13 contract (locked schema)

Product-spec §6.4:

```
leave_by = departure_time
         − travel_time_back (live, by the mode in use)
         − tender_queue (if tendered)
         − security or gangway time
         − personal buffer
         − contingency for the mode's failure rate
```

Product-spec §6.1 (port plan / Brief 16, not painted here), quoted:

```
effective = (all_aboard − arrival)
          − tender_time_out − tender_time_back
          − gangway_queue
          − pier_to_town_transit ×2
          − safety_buffer
```

Fields on `days` that this brief adds. Brief 13 **must** read these names. It must **not** add `queue_min`.

| Server field | Type | Required | Brief 12 paint | Brief 13 use |
|---|---|---|---|---|
| `arrival` | text, max 5, `HH:MM` | no | no | §6.1 start of published call. Not `departure_time`. |
| `gangway_open` | text, max 5, `HH:MM` | no | **window start** | Do not subtract this. May display as “ashore from”. |
| `all_aboard` | text, max 5, `HH:MM` | no | **window end** | **`departure_time`**. The hard return. |
| `tender` | bool, default false | no | no | If true, subtract `tender_back_min`. |
| `tender_out_min` | number, min 0 | no | no | Maps to spec `tender_time_out`. §6.1 only. |
| `tender_back_min` | number, min 0 | no | no | Maps to spec `tender_time_back`. §6.1 and leave-by tender queue. |
| `gangway_queue_min` | number, min 0 | no | no | Maps to spec `gangway_queue`. **Only** gangway-queue column. Leave-by “security or gangway time”. |

Fields Brief 13 must **not** put on `days` in a conflicting way:

| Fact | Owner | Why it is not a `days` column here |
|---|---|---|
| `queue_min` | **forbidden** | Alias of `gangway_queue_min`. Do not add it. |
| Live walk / taxi minutes | Brief 13 + GPS | Not itinerary. Changes with position. |
| Personal buffer | Brief 13 + traveler prefs | Not a day fact. |
| Mode contingency | Brief 13 | Per mode, not per port call. |
| Fixture `leaveBy` / `slackMinutes` | miss path until Brief 13 | Display chrome. Not schema. |
| `sail_at` | omitted | Product leave-by uses all-aboard, not published sail. Add later only if a curator needs a distinct sail clock. |
| `pier_to_town_min`, `safety_buffer_min` | Brief 16 / 13 if needed | Spec `pier_to_town_transit` and `safety_buffer`. Not required to paint Today. Do not alias them to `gangway_queue_min`. |

Fixture display `allAboard` (`"4:30"`) stays a Leave-by miss-path string until Brief 13 formats from `all_aboard`.

### Seed (Escape)

Extend `DAY_DEFS` in `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js` (or a sibling `ASHORE_DEFS` keyed by date). `buildEscapeDayDrafts()` in `D:\projects\tripplanner\tools\escape-timeline-drafts.mjs` copies the fields. `expandCalendar` already copies extra keys (`timeline_lib.js:435–460`).

`D:\projects\tripplanner\tools\seed-escape-timeline.mjs` must write **all seven call-time keys plus
`ship_time_offset_min` on every day**, including sea, embark, and disembark. Empty rows write
`""`, `false`, `0` for the call times. A re-seed that omits a key must not leave a stale window.

| Date | Kind | `gangway_open` | `all_aboard` | `tender` | `ship_time_offset_min` |
|---|---|---|---|---|---|
| 2026-09-26 | embark | `""` | `""` | false | New York ship clock |
| 2026-09-27 | sea | `""` | `""` | false | per the offset table |
| 2026-09-28 | port Halifax | `08:00` | `16:30` | false | per the offset table |
| 2026-09-29 | port Sydney NS | `08:00` | `16:30` | false | per the offset table |
| 2026-09-30 … 10-03 | sea | `""` | `""` | false | per the offset table |
| 2026-10-04 | port Ponta Delgada | `08:00` | `16:30` | false | per the offset table |
| 2026-10-05 | sea | `""` | `""` | false | per the offset table |
| 2026-10-06 … 10-11 | remaining ports | `08:00` | `16:30` | false | per the offset table |
| 2026-10-12 | disembark | `""` | `""` | false | Barcelona ship clock |

`arrival` equals `gangway_open` when a window exists, else `""`. Minute fields are `0` on every
row. Official call times replace these rows without a code change.

**The ship-time offset table** lives beside `DAY_DEFS` as one integer per date, in minutes from
UTC. The voyage runs New York to Barcelona, so the clock advances eastbound across the crossing
and the first and last rows differ by about six hours. **Take the values from the curator table; do
not invent an intermediate step and do not spread the advance evenly.** A separate derivation
supplies that table. Until it lands, seed the endpoint values, name the gap in **Q4**, and fail the
draft test rather than write `0` on all seventeen rows. **Q5** tracks the table.

Pin two seed tests. First: no day carries a literal default `0` unless the offset table says `0`
for that date. Second: the offset changes at least once across the seventeen rows, so a table that
silently collapsed to one value fails.

### Client bind

`TodayViewModel::ashoreRange()` reads the repository, never a channel:

1. If `repository->visibleSource()` is `live` or `lastGood` and that day `hasWindow(gangwayOpen, allAboardHhmm)`, return `AshoreWindow::format(...)`.
2. Else if the source is `fixture`, return fixture `ashoreRange`.
3. Else return empty.

The repository has already chosen the source (**Brief 10 K5**), so this getter does not branch on
`TP_URL`, on a cache file, or on a channel state. Use `syncState()` for the chip. Do not invent
`fetchOk`. The getter performs no I/O and never waits.

`hasAshoreRange()` stays `!ashoreRange().isEmpty()`.

QML, Theme heights, word-budget allow list, and `objectName: "ashoreRange"` do not change.

Fixture Halifax after PR 3:

```json
"gangwayOpen": "08:00",
"allAboardHhmm": "16:30",
"ashoreRange": "ashore 8:00 – 4:30",
"allAboard": "4:30"
```

`ashoreRange` remains so a client without the helper, and the idle miss path, still paint. PR 3 tests assert `format(fixture.gangwayOpen, fixture.allAboardHhmm) == fixture.ashoreRange`.

### Server validation

`ashore_lib.js` (pure, spec-injected):

- `parseShipTime` — call `timeline_lib.parseShipTime`. Do not copy the regex. The C++ side calls `TimeDomain` for the same rule (**K22**).
- `hasWindow(open, close)` — both parse.
- `validateDayAshore(day)` — each present time field is empty or valid `HH:MM`; each present minute field is a number `>= 0`; `tender` is bool or absent. Return an error list. Do not require a pair.

`AFTER_WRITE.days = "assertDayAshore"` in `D:\projects\tripplanner\pb\pb_hooks\catalog.js`. Body in
`after_write_lib.js`. The `AFTER_WRITE_IMPL` wrapper lives in the **dispatch** module
(`pb/pb_hooks/dispatch/`), not in `scope_lib.js`. TDD 01 Phase 1 splits `scope_lib.js` and moves
the engine at `:230–408` there. `days` stay in `PARENT_OF` (trip). Do not add a new parent.

Malformed create or update is 400. After Phase 1 the check runs on the model hooks
`onRecordCreate` and `onRecordUpdate`, so an `app.save()` write cannot skip it. Pin one test that
writes a malformed day through `app.save()` and asserts the 400.

---

## API / interface changes

### PocketBase

No new route. Members already list `days` under T1. New fields appear on the existing record.

Brief 10 list (this brief adds no second request):

```
GET /api/collections/days/records?filter=trip="<id>"&sort=+date&perPage=50
```

Caption and artwork still do their own day GET (**Brief 10 K22**). They may ignore the new fields.

### Client C++

| Symbol | Path | Role |
|---|---|---|
| `TimeDomain::parseShipHhmm` | Plane 4 `TimeDomain` module (TDD 01 §6.4) | `HH:MM` → minutes, or −1. **Not re-declared here** (**K22**). |
| `TimeDomain::formatShip12` | same | 12-hour, no leading zero. **Not re-declared here.** |
| `AshoreWindow::hasWindow` | `D:\projects\tripplanner\client\src\ashore\AshoreWindow.h` | both parse, through `TimeDomain` |
| `AshoreWindow::format` | same | locked sentence or empty; calls `TimeDomain` for each clock |
| `DayIdentityRow` extra fields | `D:\projects\tripplanner\client\src\artwork\DayIdentity.h` | last-good times (**K9**) |
| `TodayViewModel::ashoreRange` | `TodayViewModel.cpp` | paint order **K7** |
| `TripData::gangwayOpen` / `allAboardHhmm` | `TripData.h` | fixture structured times |
| `TripDataParser` | `TripDataParser.cpp` | read the new keys; keep `ashoreRange` and display `allAboard` |

No new QML property. No new `ArtworkSession` type. PR 4 uses `ArtworkSession::dayIdentityChannel()`.

### Tools

| File | Change |
|---|---|
| `D:\projects\tripplanner\tools\escape-timeline-drafts.mjs` | Copy ashore fields from `DAY_DEFS` / `ASHORE_DEFS`. |
| `D:\projects\tripplanner\tools\seed-escape-timeline.mjs` | Write all seven keys on every day upsert. Empty = `""` / `false` / `0`. |
| `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js` | Per-date times. |
| `D:\projects\tripplanner\tools\verify.ps1` | Add `tests/ashore/lib.test.js` (and hook tests) to the explicit `$testFiles` list. Coverage includes are generated from the tree. |

No `ashore-request.mjs`. No worker.

### Environment

None new. Empty `TP_URL` keeps Brief 10 `idle`. Brief 12 then uses the fixture miss path.

---

## Data model changes

### Migration `013_day_ashore_window.js`

**Renumbered from 012.** TDD 01 Phase 1 step 1.2 claims 012 for the `created` and `updated`
autodate fields on all 33 collections. That step blocks sync entirely and runs before this brief,
so Phase 1 keeps 012 and this brief takes 013. Brief 11 then takes 014.

Add fields to the existing `days` collection. Do **not** call `define()` for a new collection. Collection count unchanged. Migration count +1.

| Field | PocketBase type | Notes |
|---|---|---|
| `arrival` | text, optional, max 5 | `HH:MM` |
| `gangway_open` | text, optional, max 5 | `HH:MM` |
| `all_aboard` | text, optional, max 5 | `HH:MM`. Name is `all_aboard`, not `allAboard`. |
| `tender` | bool, optional, default false | |
| `tender_out_min` | number, optional, min 0 | |
| `tender_back_min` | number, optional, min 0 | |
| `gangway_queue_min` | number, optional, min 0 | **Only** gangway-queue column. Not `queue_min`. |

No unique index. No select enum. Down migration removes these seven fields only.

`008_timeline_fields.js` already refused `days.segment`. This brief still does not add `segment`.

### Catalog

| File | Change |
|---|---|
| `D:\projects\tripplanner\pb\pb_hooks\catalog.js` | `AFTER_WRITE.days = "assertDayAshore"`. Do not add `days` to `ARTWORK_OF` or `CAPTION_OF` facts unless a later brief wants times in a prompt. This brief does not. |
| `D:\projects\tripplanner\pb\pb_hooks\after_write_lib.js` | `assertDayAshore` body. |
| `D:\projects\tripplanner\pb\pb_hooks\dispatch\` | Wrapper + `AFTER_WRITE_IMPL` entry, in the module Phase 1 creates. Not `scope_lib.js`. |
| `D:\projects\tripplanner\pb\pb_hooks\ashore_lib.js` | New. Pure. |

### Access contract

No new §5 row. `days` is already T1 in `D:\projects\tripplanner\docs\access-control-contract.md`. Add one sentence to the `days` notes: Brief 12 optional call-window fields; members read; editors write.

---

## Alternatives considered

### A1. A sibling collection and `AshoreChannel`

A new `ashore_windows` row per day, with status, last-good file, and a channel that lists it through `ArtworkTransport`.

| | |
|---|---|
| For | Matches the artwork / caption channel shape (TDD 01 §8 / Brief 06b). Isolated cache. |
| Against | Times are not generated. There is no worker and no uniqueness gate. Brief 10 already lists the trip calendar. A second table needs `PARENT_OF` or `AFTER_WRITE` scope checks, a request tool, and a second last-good file. Brief 13 would then either join that table or copy the fields onto `days` anyway. |

Rejected. **K1**.

### A2. Store a display string on `days.ashore_range`

Curator (or a hook) writes `"ashore 8:00 – 4:30"`. The ViewModel pass-through stays.

| | |
|---|---|
| For | Zero format code on the phone. |
| Against | Agents or editors author the sentence (**forbidden**). Brief 13 still needs structured times, so the string is a second source. En-dash and 12h padding will drift. |

Rejected. **K2** / **K3**.

### A3. Derive the window from occasion templates

Use port.transit.ashore `start` and port.transit.return `end` (`08:00` / `16:30` in `timeline_lib.js`).

| | |
|---|---|
| For | No schema change. |
| Against | Occasion times are “meet at the gangway” / “start walking back”, not all-aboard. Halifax fixture already disagrees with the 9:15 AM “Off the ship” row. A curator edit of lunch must not move the call window. Brief 11 owns occasions. |

Rejected. Occasions stay facts for the diary, not for the window.

### A4. Wait and fold this into Brief 10 only

No Brief 12. Day identity also paints the window.

| | |
|---|---|
| For | One client PR. |
| Against | TDD 01 §8 and this brief's PR Plan keep day-identity (Brief 10) separate from the ashore window. Brief 10 must stay small (date, kind, port title). Window fields plus format plus hide rules plus the Brief 13 contract are a second brief. PR 1–3 of this brief can land before Brief 10. PR 4 then extends the Brief 10 row. |

Rejected as a merge of briefs. Brief 10 still **carries** the fields after PR 4 (**K9**).

---

## Security and privacy

| Topic | Handling |
|---|---|
| Auth | Existing T1 on `days`. Member read. Editor write. Superuser seed only. |
| Data class | Trip-shared itinerary. Not private. Not a secret. Same scope as `port_name`. |
| Transport | Same `ArtworkTransport` as Brief 06b / 09 / 10. TLS to `:8091` on the tailnet. No new host. |
| Client | No Network in QML. Helper has no URL. Token stays in Brief 10 / `ArtworkSession` memory. |
| Push | **K20**. Do not put all-aboard in FCM title or body. |
| Threat | A member of Scope A already sees the itinerary. New fields do not widen read. A non-member still sees nothing. |

---

## Observability

| Signal | Where |
|---|---|
| Seed upsert counts | `seed-escape-timeline.mjs` already logs created/updated/skipped. Add a line for rows with `hasWindow`. |
| Hook 400 | PocketBase error body from `assertDayAshore`. Tests pin the message. |
| Client source | Brief 10 day log records `ashore source=live|lastGood|fixture|none`, the sync state, and the two `HH:MM` values. Do not log the formatted sentence as a new literal. |
| Metrics | None. Seventeen days. One GET already paid by Brief 10. |
| Alert | None. A missing window on a sea day is success. |

Latency: no extra RTT when Brief 10 last-good is warm. Format is microseconds. Storage: eight small fields × 17 rows in the same `last-good.json`. Negligible.

---

## Rollout plan

1. **PR 1–2 (server)** land first. Old clients ignore unknown `days` keys. Brief 10’s identity allow-list still drops them until PR 4. Artwork and caption day GETs keep working.
2. **PR 3 (client format)** paints from fixture structured times. Look-lock Halifax string does not move. Empty `TP_URL` is unchanged.
3. **PR 4** extends Brief 10 projection and binds Today. Requires Brief 10 `ITripRepository` and the day-identity descriptor in tree.
4. **Ops:** re-run `D:\projects\tripplanner\tools\seed-escape-timeline.mjs` on SERVER-2019 after migrate. Idempotent. Writes all seven keys. No hook restart beyond the usual `register-and-start.ps1 -Restart` for the new `AFTER_WRITE` name.
5. **Flag:** none. Idle channel (`TP_URL` empty) is the off switch.
6. **Rollback:** down-migrate 013. Client format then sees empty live fields. Overlay hide (**K7** step 3). Idle look-lock still uses fixture `ashoreRange`.

---

## Risks

| Risk | Severity | Mitigation |
|---|---|---|
| Brief 10 allow-list drops times | High | **K9**. PR 4 extends `DayIdentityProject` and cache tests, one named field each. If Brief 10 is not in tree, PR 4 waits. PR 1–3 still land. |
| `assertDayAshore` never runs on the seed path | **High** | The check sits on `AFTER_WRITE`, and `app.save()` skips request hooks today (TDD 01 I1). Land after Phase 1 and pin one `app.save()` test (**K17**). |
| Every day seeds `ship_time_offset_min` `0` | **High** | **K13** and **Q5**. Two seed tests: no unexplained `0`, and the offset changes at least once across the trip. Brief 13's whole ladder reads this column. |
| A stale window reads as today's | High | **K6**. The sync-state chip paints `Offline` or `Sync failed` beside a kept last-good window. |
| JS parse and C++ parse drift | Medium | Both call the same `HH:MM` rules. Pin `"08:00"` ok, `"8:00"` fail, `"24:00"` fail in `tests/ashore/lib.test.js` and `tst_ashore_window.cpp`. |
| Fixture `allAboard` confused with `days.all_aboard` | High | **K12**. C++ last-good field is `allAboardHhmm`. Tests fail if format reads `"4:30"`. |
| Brief 13 adds `queue_min` | High | **K10**. Only `gangway_queue_min`. |
| Official NCL times differ from 08:00 / 16:30 | Low | Seed is curator (**K13**). Display still formats whatever pair is stored. |
| Overnight wrap painted without a date | Low | **K18**. Escape has none. Brief 13 owns wrap math. |
| En-dash encoding in tests | Medium | Pin the exact QString with `QChar(0x2013)`. Do not put the character in `verify.ps1` (ASCII-only). |
| Successful incomplete port hides Halifax after a bad seed | Medium | Seed Halifax in PR 2. PR 4 tests pin hide on incomplete live Halifax. Idle look-lock still has fixture. |
| Re-seed omits empty keys | Medium | **K13**. Upsert body always writes all seven. Draft test: sea day empty after `buildEscapeDayDrafts()`. |

---

## Open questions

| # | Question | Default if unanswered |
|---|---|---|
| **Q1** | Official NCL arrival / gangway / all-aboard per Escape port? | Keep **Brief 05 Q1**. Seed **K13** defaults. Not a merge blocker. |
| **Q2** | Does embark New York have a guest-ashore window before sail? | No. Empty times. Hide. |
| **Q3** | Does any Escape port tender? | `tender=false` on every seed row. Brief 13 then subtracts zero. |
| **Q5** | The per-day `ship_time_offset_min` table for the seventeen Escape days. | A separate derivation owns it (**K13**). Seed the New York and Barcelona endpoints and fail the draft test until the table lands. Never write literal `0` on all seventeen rows, and never read the device zone. |

Q4 (Brief 10 C++ names) is closed. The type is `DayIdentityRow`. Field names are locked in **K9**.

---

## PR Plan

Each PR is independently reviewable and leaves both gates green. Tests land in the same PR as the
code, written first. PR 2 depends on PR 1. PR 4 depends on PR 3 and Brief 10. PR 1–3 do not wait on
Brief 10.

**The whole brief waits on TDD 01 Phase 1.** PR 2 registers an `AFTER_WRITE` check and renames its
migration to 013, and both of those depend on Phase 1. Do not land PR 2 before the model-hook
enforcement and the `scope_lib.js` split are in tree.

### PR 1 — Pure ashore library

- **Title:** Add ashore_lib parse and window checks
- **Files:** `D:\projects\tripplanner\pb\pb_hooks\ashore_lib.js`; `D:\projects\tripplanner\tests\ashore\lib.test.js`; `D:\projects\tripplanner\tools\verify.ps1`
- **Depends on:** none
- **Changes:** `parseShipTime` via `timeline_lib` (no copied regex). `hasWindow`. `validateDayAshore`. Expected / edge / error: empty, both bounds, one bound, unpadded, `24:00`, `08:60`, negative minutes, wrap `22:00`/`01:00` (valid pair). Collection count unchanged. Add the lib tests to `$testFiles`. Coverage includes are generated from the tree.

### PR 2 — `days` fields, dispatch check, Escape seed

- **Title:** Add day call-window fields and seed Escape port times and offsets
- **Files:** `D:\projects\tripplanner\pb\pb_migrations\013_day_ashore_window.js`; `D:\projects\tripplanner\pb\pb_hooks\catalog.js`; `D:\projects\tripplanner\pb\pb_hooks\after_write_lib.js`; `D:\projects\tripplanner\pb\pb_hooks\dispatch\` (the `AFTER_WRITE` engine's new home after the Phase 1 split); `D:\projects\tripplanner\tests\fixtures\reference-trip-data.js`; `D:\projects\tripplanner\tools\escape-timeline-drafts.mjs`; `D:\projects\tripplanner\tools\seed-escape-timeline.mjs`; `D:\projects\tripplanner\tests\ashore\hooks.test.js`; `D:\projects\tripplanner\tests\timeline\` (draft assertions); `D:\projects\tripplanner\docs\access-control-contract.md` (`days` note); `D:\projects\tripplanner\tools\verify.ps1`
- **Depends on:** PR 1. **TDD 01 Phase 1** (model-level enforcement, and the `dispatch/` module the check registers in).
- **Changes:** Seven optional fields, migration **013** (Phase 1 step 1.2 holds 012). `AFTER_WRITE.days = "assertDayAshore"`, registered in `dispatch/`, never in `scope_lib.js`. Malformed `HH:MM` is 400, and one test drives that through `app.save()` so the request-hook bypass cannot return. A missing pair on a port day is allowed. Seed table **K13**: Halifax `08:00`/`16:30`, all seven call-time keys on every day (`""` / `false` / `0` on sea / embark / disembark), **plus one `ship_time_offset_min` per day from the offset table**. Draft tests: a sea-day draft has empty times; no day carries an unexplained `0` offset; the offset changes at least once across the seventeen rows. Collection count unchanged. Superuser seed path only. `catalog.js` / `after_write_lib.js` already on coverage.

### PR 3 — Client format helper and fixture structured times

- **Title:** Format Today.ashoreRange from structured times
- **Files:** `D:\projects\tripplanner\client\src\ashore\AshoreWindow.h`; `D:\projects\tripplanner\client\src\ashore\AshoreWindow.cpp`; `D:\projects\tripplanner\client\src\TodayViewModel.cpp`; `D:\projects\tripplanner\client\src\TodayViewModel.h`; `D:\projects\tripplanner\client\src\fixture\TripData.h`; `D:\projects\tripplanner\client\src\fixture\TripDataParser.cpp`; `D:\projects\tripplanner\client\fixtures\escape_day6.json` (add `gangwayOpen` / `allAboardHhmm` on Halifax only; keep `ashoreRange` and display `allAboard`); `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\tst_ashore_window.cpp`; `D:\projects\tripplanner\client\tests\tst_today_view_model.cpp`; `D:\projects\tripplanner\client\tests\tst_fixture_trip.cpp`; `D:\projects\tripplanner\client\tests\tst_hero_chrome.cpp` (pin stays 21); `D:\projects\tripplanner\client\tests\qml\tst_theme.qml` (string unchanged); `D:\projects\tripplanner\client\tests\qml\tst_day_pager.qml`; `D:\projects\tripplanner\client\tools\verify-ui.ps1` (no Network under `src/ashore/`)
- **Depends on:** none (can land in parallel with PR 1–2)
- **Changes:** Pure helper. `AshoreWindow::format` calls `TimeDomain` for parsing and 12-hour formatting; it declares neither (**K22**). Register `tst_ashore_window` with `tp_add_cpp_test` in `D:\projects\tripplanner\client\tests\CMakeLists.txt`. Link no `Qt6::Network`. The ViewModel prefers fixture `gangwayOpen`/`allAboardHhmm` then `ashoreRange`. Halifax format pin equals the fixture sentence. Sea-day hide still holds. No Qt Network. QML file not logically changed.

### PR 4 — Extend DayIdentityRow and bind the window

- **Title:** Persist day call times on DayIdentity last-good
- **Files:** `D:\projects\tripplanner\client\src\artwork\DayIdentity.h`; `D:\projects\tripplanner\client\src\artwork\DayIdentityProject.cpp`; `D:\projects\tripplanner\client\src\artwork\DayIdentityCache.cpp`; `D:\projects\tripplanner\client\src\TodayViewModel.cpp`; `D:\projects\tripplanner\client\src\TodayViewModel.h`; `D:\projects\tripplanner\client\tests\tst_day_identity_project.cpp`; `D:\projects\tripplanner\client\tests\tst_day_identity_cache.cpp`; `D:\projects\tripplanner\client\tests\tst_today_view_model.cpp`
- **Depends on:** PR 3. **Brief 10** `ITripRepository`, the day-identity descriptor, and `days/last-good.json`.
- **Changes:** Extend the Brief 10 row and cache with seven named fields (**K9**). Paint order **K7**, read through the repository and its source tag. Fake-repository tests: `live` pair → format; `lastGood` pair → format **and** a visible sync chip; `fixture` → fixture string; live sea day → hide without wiping the Halifax row; live incomplete port → hide, the last-good row has no pair, and the fixture does not return. Still no `AshoreChannel`, no request of its own, no GET-by-date, no Network in QML, and no blocking call.

PR 4 is the only PR that waits on Brief 10. The diary already formats from the fixture after PR 3.

---

## References

- `docs/design-brief-10-day-identity.md` — Brief 10 `DayIdentityRow`, calendar GET, `days/last-good.json`
- `D:\projects\tripplanner\docs\design-brief-09-hero-captions.md` — header shape, last-good order (**Brief 09 K26**), PR plan grain
- `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md` — thin channel, `ArtworkTransport`, no second Network stack
- `D:\projects\tripplanner\docs\design-brief-05-trip-day-occasion.md` — `HH:MM` (**Brief 05 K12**), no `days.segment` (**Brief 05 K9**), **Q1** official NCL times
- `D:\projects\tripplanner\docs\product-spec.md` §3 day model, §6.1 effective time ashore, §6.4 leave-by, §10.2 ship time
- `D:\projects\tripplanner\docs\app-spec.md` §6.1 Today, §7.1 sea day has no call window, §7.3 port-plan hours
- `D:\projects\tripplanner\docs\tdd-01-architecture.md` §8 — wave order; Brief 10 → 12 → 13; shared lock: reuse transport, no store
- `D:\projects\tripplanner\client\src\TodayViewModel.cpp` — `ashoreRange()` / `hasAshoreRange()`
- `D:\projects\tripplanner\client\qml\screens\TodayScreen.qml` — diary head
- `D:\projects\tripplanner\docs\tdd-01-architecture.md` §6.4 — `TimeDomain`, `ITripRepository`, the asynchronous transport; §8 Phase 1 for the migration number and the dispatch split
- `D:\projects\tripplanner\pb\pb_hooks\timeline_lib.js` — `parseShipTime`, port templates, `expandCalendar`
- `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` — `days` / `segments`
- `D:\projects\tripplanner\client\fixtures\escape_day6.json` — Halifax window and display `allAboard`

---

## Revision Summary

Rev 2 (2026-08-14) answers the design review.

1. **Brief 10 snapshot.** Dropped `DayRecord`, `fetchOk`, and GET-by-date. PR 4 extends `DayIdentityRow` / `DayIdentityProject` / `DayIdentityCache`. Last-good is `<AppData>/TripPlanner/days/last-good.json`. Overlay states are `idle` / `checking` / `ready` / `offline` / `failed`.
2. **Hide vs last-good.** A successful incomplete-port row hides. It does not restore a stale pair for that date. Failed or offline fetch still paints a last-good pair. Fixture is idle or empty-cache only.
3. **`gangway_queue_min` freeze.** Brief 13 must not add `queue_min`.
4. **Seed upsert** writes all seven keys on every day, including empty sea rows.
5. **PR 3** registers `tst_ashore_window` in `D:\projects\tripplanner\client\tests\CMakeLists.txt`.
6. **§6.1** quoted verbatim. Cites for `ashoreRange` fixed (`TodayViewModel.cpp:480–487`, `TripData.h:63`). Q4 closed.

Rev 3 (2026-08-14) answers TDD 01.

1. **Migration renumber.** `012_day_ashore_window.js` becomes `013_day_ashore_window.js`. Phase 1 step 1.2 holds 012 for the autodate fields.
2. **Phase 1 first.** `assertDayAshore` runs on `AFTER_WRITE`, which `app.save()` skips today. The brief lands after model-level enforcement, and its wrapper registers in `dispatch/`, not in `scope_lib.js`.
3. **Asynchronous transport.** No citation of `QNetworkArtworkTransport`. No blocking call. The cache paints first.
4. **`TimeDomain`.** `parseShipHhmm` and `formatShip12` live in the Plane 4 module. Briefs 12 and 13 stop re-declaring them.
5. **Ship-time offsets.** The seed writes one `ship_time_offset_min` per day from the curator table (**K13**, **Q5**), never literal `0` on all seventeen rows.
6. **Repository, not channel.** `TodayViewModel::ashoreRange()` reads `ITripRepository`. Stale rows raise the sync-state chip.

---

*End of Design Brief 12.*
