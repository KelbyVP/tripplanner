# Design: Brief 10 — Day Identity Channel

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 10 — day identity channel |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-08-14 |
| **Status** | Locked. **Shipped** — five PRs on `brief-10/day-identity`, wave 5, GitHub PR #56. |
| **Depends on** | Briefs 01–09 shipped. **TDD 01 Phase 3, steps 3.1 to 3.4** (`ITripRepository`, async transport, `AssetChannel`). Server `trips` / `days` live on `:8091`. |
| **Immediate use** | Today date, day number, day kind, stamp place/region, ship name, live-day pager, fixture banner. After the last PR, `ArtworkChannel` and `CaptionChannel` take `portTitle` / `date` from this channel, not from `D:\projects\tripplanner\client\fixtures\escape_day6.json`. |
| **Generation host** | None. This channel is read-only. It does not call a model and it does not create `days` or `trips` rows. |
| **Numbering** | This brief is **10**. Cross-brief references use the full form, for example **Brief 06b K7** or **Brief 09 K26**. |

This document locks the day-identity channel. K table and PR Plan are the contract.

**Key Decision numbering:** all **K1–K27** below are **Brief 10** decisions.

**Naming.** Where this brief writes `DayIdentityChannel`, read `AssetChannel` bound to the
day-identity descriptor (**K2**). Briefs 12, 13, and 16 name the same object. This brief adds no
new channel class.

**Where this brief and Brief 06 disagree, this brief wins for day identity only.** One supersession is explicit:

- **Brief 06 K1 and Brief 06 K20** (no network) already do not apply under `D:\projects\tripplanner\host\`. This brief adds one more type in that directory. It does not unlock Network anywhere else.

---

## Overview

Today paints date, day number, day kind, stamp place and region, ship short name, live-day state, and the fixture banner from `D:\projects\tripplanner\client\fixtures\escape_day6.json`. `FixtureTrip` owns the list and the pager. `ArtworkChannel` still parses fixture `portTitle`. `CaptionChannel` still keys fixture `date`. The server already holds the real calendar on `trips` and `days` (Brief 05, live on `:8091`).

This brief builds a thin live **day-identity channel**. The phone lists one trip and its days through the existing Brief 06b transport. It keeps a last-good cache. The fixture stays the miss path. After the last PR, artwork and captions read `date` / `portTitle` from this channel.

The channel does not register a device. It does not open SQLite. It does not sync occasions, ashore, leave-by, or group rows. QML still computes nothing.

---

## Background and motivation

### Current state

| Piece | State |
|---|---|
| Visible day | `FixtureTrip` loads `D:\projects\tripplanner\client\fixtures\escape_day6.json`. `apply()` then `project()` copy the selected `TripData` into `data()`. Pager: `selectPrevDay` / `selectNextDay` / `selectLiveDay` at `D:\projects\tripplanner\client/FixtureTrip.cpp:105–147`. Live date is the fixture header field `liveDate` (`2026-09-28`, Halifax). No `selectDate`. |
| Date chrome | `TodayViewModel::dateLabel()` at `D:\projects\tripplanner\features/today/TodayViewModel.cpp:356–362` formats `m_fixture->data().date` with `QLocale::c()` as `dddd, MMMM d`. Comment: voyage date, not the system clock. |
| Journal line | `TodayViewModel::journalLine()` at `TodayViewModel.cpp:369–377` builds `"%1 · day %2 of %3"` from fixture `shipShortName`, `dayNumber`, `dayCount`. Halifax is `Escape · day 3 of 17`. |
| Stamp | `stampPlace` / `stampRegion` split fixture `portTitle` on the **first** comma and uppercase. `stampDate` is `dd MMM yyyy` uppercase. Display only. |
| Banner | `Today.fixtureBanner` and `LeaveBy.fixtureBanner` return fixture `label` (`design fixture - not sync`). QML: `D:\projects\tripplanner\app\qml\StubScreen.qml:41`, `LeaveByScreen.qml:268`. |
| Artwork key | `TodayViewModel::maybeEnsurePostcard()` at `TodayViewModel.cpp:232` passes `m_fixture->data().portTitle`. `ArtworkChannel::setPortTitle` at `D:\projects\tripplanner\host\ArtworkChannel.cpp:175–186` splits on the **last** comma (**Brief 06b K21**), then `GET /api/collections/days/records` filtered by `country` and `port_name`. |
| Caption key | `TodayViewModel::maybeEnsureCaption()` at `TodayViewModel.cpp:293` passes `m_fixture->data().date`. `CaptionChannel` builds `days:yyyy-MM-dd` and looks up `days` with `date ~ "<iso>"`. |
| Prefetch | `prefetchOtherDays()` walks `m_fixture->days()` and calls `ensurePostcard` once per unique `portTitle`. |
| Server trip | `trips` T1 in `D:\projects\tripplanner\host\pb_migrations\002_collections.js:28–41`. Fields: `type`, `name`, `start`, `end`, `reservation`, `ship`. Escape seed: name `Norwegian Escape — New York to Barcelona`, ship `Norwegian Escape`, reservation `65851725`, start `2026-09-26`, end `2026-10-12`. |
| Server days | `days` T1 at `002_collections.js:66–80`. Fields: `trip` (required), `date`, `kind` (`port` / `sea` / `drive` / `rest` / `embark` / `disembark`), `port_name`, `country`, `currency`, `ship_time_offset_min`. No `dayNumber`. No `portTitle`. No `liveDate`. |
| Seed calendar | `DAY_DEFS` in `D:\projects\tripplanner\host\tests\fixtures\reference-trip-data.js:40–57`. Seventeen rows. **Known drift:** `2026-10-05` has empty `port_name` / `country`. Fixture that day has `portTitle: "Atlantic crossing"`. |
| Transport | `ArtworkTransport` / `QNetworkArtworkTransport` / `ArtworkSession` under `D:\projects\tripplanner\host\`. `ArtworkSession::configureFromEnvironment()` already wires artwork and captions from `TP_URL` / `TP_ARTWORK_EMAIL` / `TP_ARTWORK_PASSWORD`. Token stays in memory. |
| Chrome pin | `D:\projects\tripplanner\features/today/tests/tst_hero_chrome.cpp:48–78`. Today chrome without caption is **21** words on the fixture Halifax day. `fixtureBanner` is **5** words. `Today.dateLabel` and `Today.journalLine` sit in the CHROME allow list in `D:\projects\tripplanner\client\tools\word_budget_check.py:37–45`. |
| Look-lock | Fixture `liveDate` pins Halifax. QML tests restore the live day so later suites still see Halifax (`D:\projects\tripplanner\features/today/tests/qml/tst_day_pager.qml:5–6`). |

### Pain this brief closes

1. **Artwork and captions still key the JSON.** A live day change on `:8091` cannot move the postcard or the caption until the fixture changes.
2. **Today identity is a design file.** Date, day number, kind, stamp, ship, and banner cannot follow the seeded calendar.
3. **There is no last-good day list on the device.** Offline Today always paints the baked JSON, even after a successful live fetch in a prior run with `TP_URL` set.
4. **Later briefs have no trip id.** Brief 17 pack and Brief 11 occasions need a live trip and a visible date. This channel is the unlock (TDD §8 wave 5, then briefs 11 and 17).

### What this brief is not

- Brief 11 occasion list and detail. Occasions stay on the fixture, matched by date.
- Brief 12 `ashoreRange`.
- Brief 13 leave-by engine. `LeaveBy` still reads the fixture, including `LeaveBy.fixtureBanner`.
- Brief 14 group rows.
- Brief 15 capture.
- Brief 16 Ports tab.
- Brief 17 Pack tab.
- Brief 18 Memories tab.
- DeviceClock. This brief does not read `QDate::currentDate()`.
- A new collection, hook, or pack. Server schema does not move.
- A second Network stack, Network in QML, or a compiled `:8091`.

---

## Goals and non-goals

### Goals

1. **A thin read channel** for one trip and its `days` rows, through `ArtworkTransport`.
2. **A last-good cache** that never blanks a painted identity line.
3. **A fixture miss path** until the last PR, and after that when the channel is idle or the cache is empty.
4. **Stable projection** from server fields to the strings Today already paints: date label, journal line, stamp, day kind, port title, live-day flag, banner.
5. **Pager over the live list** when the overlay is active. Sync `FixtureTrip` to the same date so occasions stay on the same calendar day.
6. **Artwork and caption keys from this channel** after the last PR. `setPortTitle` and `setVisibleDate` take the overlay values. No second parse in QML.
7. **Fake HTTP for channel logic.** Production transport tests use a local `QTcpServer` on `127.0.0.1`. No unit test opens `:8091`.
8. **Gate coverage.** Every new seam gets expected, edge, and error cases. Client `D:\projects\tripplanner\tools\verify-ui.ps1` stays separate. Server `D:\projects\tripplanner\tools\verify.ps1` does not change unless a file under `host/` does (it should not).

### Non-goals

- Device registration, SQLite store, full sync, Windows installer (leftover A01, new name later).
- A DeviceClock or any use of the machine date as the voyage date.
- A new `trips.ship_short` column. Agents do not invent `Escape`.
- Occasion, ashore, leave-by, group, capture, Ports, Pack, or Memories rows.
- A write to `trips` or `days`. No create, no update, no enqueue.
- A new PocketBase route or DTO.
- Network outside `D:\projects\tripplanner\host\`.
- QML string assembly.
- Product copy authored in this brief. Day names and port names come from seed or server.
- A change to notification text.
- Superuser as a second access model.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **This 10 is the day-identity channel only.** No store, no installer, no device registration, no full sync, no DeviceClock. | Locked scope. Same cut as **Brief 06b K1**. |
| **K2** | **One asset channel, one asynchronous transport.** Day identity is a **descriptor** on `AssetChannel`. It is not a new channel class. The channel calls the asynchronous transport seam `IAssetTransport`. That seam returns at once and delivers the reply by signal. Do **not** reuse `QNetworkArtworkTransport`. It spins a nested `QEventLoop` at `D:\projects\tripplanner\host\QNetworkArtworkTransport.cpp:42–44`, and TDD 01 Phase 3 step 3.2 deletes that loop. **A channel call never blocks a visible screen.** The cache paints first. The network repaints later. Still one Network stack. Still no Network in QML. | TDD 01 **I2** and **I3**. I3 binds the client: a new subject type is a descriptor, never a new class. A blocking call on the paint path contradicts I2. |
| **K3** | **Read-only.** The channel lists `trips` and `days`. It never POSTs a trip or a day. Artwork and caption still create their own rows. | Identity is a calendar, not a job. |
| **K4** | **No new server collection, hook, or pack.** `trips` and `days` already exist and are T1. | Brief 05 shipped the graph. A DTO route is extra surface. |
| **K5** | **Last-good never blanks a painted line, and stale data is always visible.** Source order: last-good (when the channel is configured), then fixture, then empty. A failed or offline fetch does not clear a loaded overlay. **The repository reports the source with every read.** When it serves last-good after a failed or offline fetch, the sync-state chip of `D:\projects\tripplanner\docs\app-spec.md` §5.2 paints `offline` or `sync failed`. A silent stale paint is a defect. | Same law as **Brief 09 K26**. A missing date is worse than a slightly old date. A week-old date that looks live is worse than both. |
| **K6** | **Last-good applies only when the channel is configured** (`TP_URL` and password both non-empty). Idle process uses the fixture only and does not read the cache. | A leftover AppData file must not change look-lock or `tst_theme.qml` when `TP_URL` is unset. |
| **K7** | **Fixture JSON remains the miss path** until the last PR, and after that when idle, when last-good is empty, or when projection cannot form a date. | Locked. Look-lock without env stays Halifax. |
| **K8** | **No device clock.** `liveDate` is `TP_LIVE_DATE` if it is a valid ISO date; else fixture header `liveDate`; else the first day in the active list. `dateLabel` still says voyage date, not the system clock. | `TodayViewModel.cpp:360`. DeviceClock is later. Look-lock stays on Halifax. |
| **K9** | **Trip pick, first match:** (1) `TP_TRIP_ID` if non-empty, (2) `TP_TRIP_RESERVATION` against listed `reservation`, (3) the only row if `items.length == 1`, (4) else fail, stay on last-good / fixture. Do not guess among many trips. | Escape production has one trip. Tests must pin zero, one, and many. |
| **K10** | **Project server fields. Do not invent strings.** `portTitle` is composed. `dayKind` is `days.kind`. `dayNumber` is the calendar delta from `trips.start`. `dayCount` is the inclusive span of `trips.start`–`trips.end` when both parse, else the listed count. Journal ship token is `trips.ship` as stored (**amended 2026-09-05, K-12**: `021` dropped that column, so the token is the `segments.vehicle_name` of the segment spanning the day, per day, and no covering segment paints nothing). **`fixtureBanner` is empty only when the repository serves a fresh live list.** When it serves last-good, the banner stays empty **and** the sync-state chip paints the stale state (**K5**). Never paint an empty banner over week-old data with no other signal. | Agents must not author product copy. `trips.ship` is `Norwegian Escape`. Fixture `Escape` stays on the miss path. An empty banner alone tells the traveler that the day is live. That claim must be true. |
| **K11** | **Compose `portTitle` so `ArtworkChannel::setPortTitle` does not change.** Trim both sides. Empty `port_name` → empty string (do not fall back to `country`). Else empty country → `port_name` only. Else `port_name + ", " + country`. Keep original case. Last-comma parse (**Brief 06b K21**) still holds. | Artwork already keys that string. Do not add `setCountry` in this brief. Seed never has empty port with a country. |
| **K12** | **`2026-10-05` live `portTitle` is empty** when the seed row has empty `port_name` and `country`. Do not copy fixture `Atlantic crossing` onto that day. | Seed is authority. Client rewrite would be invented copy. Shipped `ArtworkChannel` idles on empty `portName` after the last-comma parse (`ArtworkChannel.cpp:224–228`), not on empty country. `setPortTitle("")` takes that idle path. |
| **K13** | **QML computes nothing.** QML still binds `Today.dateLabel`, `Today.journalLine`, `Today.stampPlace`, `Today.stampRegion`, `Today.stampDate`, `Today.fixtureBanner`, pager cues. No new bind required. | **Brief 06 K7**. |
| **K14** | **The repository owns the pager.** `ITripRepository` walks its own day list and asks `FixtureTrip::selectDate` once so occasions stay on that date. That list is live rows, last-good rows, or fixture rows, and the ViewModel does not ask which. `selectDate` miss → Today occasions become empty. Never paint the wrong day's events. **A pager call never starts a fetch.** | Occasions are Brief 11. Wrong-day events are a defect. A swipe must not block on HTTP, and one code path is cheaper to test than two. |
| **K15** | **Do not persist the selected date.** On a successful fetch, keep the current selected date if it still exists; else select `liveDate`. Cache stores the **full** trip calendar (all `days` rows) plus trip header. Not one visible day. | Not a store. Restart returns to live (Halifax under default `liveDate`). Brief 12 may add time fields to the same row shape. |
| **K16** | **Auth is the same smallest editor login as Brief 06b.** Same `TP_URL` / `TP_ARTWORK_EMAIL` / `TP_ARTWORK_PASSWORD`. Default email `artwork-client@tripplanner.local`. Token in memory. Each channel auths itself if its token is empty. Superuser is not the client. | Smallest change. Shared-token helper is Alternative A4, not this brief. |
| **K17** | **No hardcoded production URL, trip id, or reservation in client source.** New env: `TP_TRIP_ID`, `TP_TRIP_RESERVATION`, `TP_LIVE_DATE`. Empty means unused. | **Brief 06b K17**. |
| **K18** | **Channel logic tests use fake HTTP.** The production-transport loopback lives in `D:\projects\tripplanner\host/tests/tst_artwork_channel.cpp` (already on the `Qt6::Network` allow list). Do not add `tst_day_identity_transport`. If a later PR adds a new Network-linked binary, `D:\projects\tripplanner\tools\verify-ui.ps1` must name that binary in the CMake Network allow list (lines 67–84) and in the `:8091` grep. No test opens `:8091`. | **Brief 06b K11**. The gate allows Network only on `TripPlannerCore` and `tst_artwork_channel`. |
| **K19** | **Test first.** Every new behavior starts as a failing test. Every seam has expected, edge, and error cases. | `D:\projects\tripplanner\CLAUDE.md`. |
| **K20** | **Server gate does not change.** No new `host/pb_hooks`, `host/pb_migrations`, or `host/tools/` file. Client gate stays `D:\projects\tripplanner\tools\verify-ui.ps1`. Client line floor stays 99 percent. | Locked split. |
| **K21** | **`LeaveBy` stays on the fixture in this brief.** Including `LeaveBy.fixtureBanner`. Brief 13 reads identity later. | Tracker order: 10 then 13. |
| **K22** | **Artwork and caption still do their own day GET.** This brief only changes the key they receive (`portTitle` / `date`). It does not delete `ArtworkChannel` country filter or `CaptionChannel` `date ~` lookup. | Thin. Dedup of those GETs is later. |
| **K23** | **WebSockets stay forbidden.** Unlock stays `Qt6::Network` only. | **Brief 06b K20**. |
| **K24** | **Look-lock without `TP_URL` is unchanged.** Chrome pin of 21 words and `fixtureBanner` of 5 words stay on the idle path. A configured live overlay may change `journalLine` (the covering segment's `vehicle_name`; `trips.ship` until K-12 amended this on 2026-09-05) and may empty the banner. The existing helper splits on space, so `Norwegian Escape · day 3 of 17` is **7** tokens (the middle-dot is a token). Idle `Escape · day 3 of 17` is **6**. Do not invent `Escape` as a live fallback. `tp_set_test_environment` in `D:\projects\tripplanner\client\tests\CMakeLists.txt` must unset `TP_URL` and `TP_ARTWORK_PASSWORD` so a user-level env cannot flip `tst_theme.qml`. `launch.ps1` look-lock with `artwork.env.ps1` will show `Norwegian Escape` and an empty banner after PR 4; that is this delta, not a bug. | Idle look-lock must not regress. Live ship string is seed, not agent copy. |
| **K25** | **The ViewModel performs no I/O, and a swipe starts no fetch.** (1) `FixtureTrip::selectDate` is a no-op with **no emit** when `m_days[m_selected].date` already equals the argument (same early return as `selectLiveDay` at `FixtureTrip.cpp:126–127`). (2) `ensure()` belongs to the repository, not to `TodayViewModel::notifyAll`. The repository refreshes only on first configured read, `setBaseUrl`, `setTripId` / `setReservation` / `setLiveDateOverride`, or an explicit `refresh()`. It drops a second refresh while one is in flight. (3) The pager walks the day list and calls `selectDate` once. It never asks for a refresh. (4) **There is no `m_notifying` re-entrancy flag.** That flag existed only to survive blocking auth and HTTP inside a signal handler. The transport is asynchronous (**K2**) and the fetch sits behind the repository, so `notifyAll` is a pure projection pass and re-entry is harmless. Delete the flag; do not port it forward. | A swipe must not start a second list. First paint on Halifax is a `selectDate` no-op because the fixture is already on `liveDate`. A flag that guards a signal handler against its own blocking I/O is a symptom of the I/O, not a fix. |
| **K26** | **Last-good is the full trip calendar, and it is an interim store.** The file stores the sample JSON only: trip header server fields, `liveDate`, and every `days` row as server fields (`id`, `date`, `kind`, `port_name`, `country`, `scope`, **`ship_time_offset_min`**). Do not store `portTitle` or `dayNumber`. `DayIdentityCache::read` returns miss or a `DayIdentitySnapshot` after `projectSnapshot`. `write` takes the snapshot and emits those server fields plus `liveDate`. **There is no untyped `extra` object.** A later brief that needs a new day field adds a **named, typed** field to the row and to this contract. Brief 12 adds its seven call-time fields that way. **This file is a stopgap.** TDD 01 Phase 3 step 3.5 folds it into `LocalStoreRepository`, and this cache retires at that step. | Caption last-good is a `{ subjectKey: text }` map. This cache is not that map. Projection must re-run so Halifax is day 3 after a read. An untyped bag defers the schema decision and hides drift; a named field fails the test that reads it. |
| **K27** | **Live `heroSource` miss stays empty.** When `effectiveBaseUrl()` is non-empty and no cache file exists, `heroSource()` returns empty (`TodayViewModel.cpp:471–473`). Do not feed overlay `kind` into `resolveHero` on that path. `resolveHero` runs only when the channel is idle. After PR 5, `rememberVisibleHero` keys the in-memory hero from overlay `portName` when `hasOverlay()` is true; else it keeps the first-comma fixture split. | Overlay kind cannot change the plate while `TP_URL` is set. Live `2026-10-05` has an empty overlay title; a fixture-keyed memory would still say `Atlantic crossing`. |

---

## Proposed design

### High-level architecture

```mermaid
flowchart TB
  subgraph phone [Qt client]
    Fix[FixtureRepository miss path]
    Id[AssetChannel day-identity descriptor]
    Cache[app data days/last-good.json interim store]
    Repo[ITripRepository]
    VM[TodayViewModel]
    Art[artwork descriptor]
    Cap[caption descriptor]
    QML[TodayScreen.qml]
  end

  subgraph server [SERVER-2019 :8091]
    Trips[trips T1]
    Days[days T1]
  end

  Id -->|auth list, asynchronous| Trips
  Id -->|filter trip sort date| Days
  Id --> Cache
  Cache --> Id
  Fix -->|idle or empty cache| Repo
  Id -->|live rows when configured| Repo
  Repo -->|one day, one source tag| VM
  Repo -->|selectDate sync| Fix
  VM -->|portTitle from the repository| Art
  VM -->|date from the repository| Cap
  VM -->|dateLabel journalLine stamp banner chip pager| QML
```

QML talks to no host. The worker and ComfyUI are not on this path.

### What day identity is

A **day identity** is the set of values Today needs to name the visible day. It is not the occasion list and it is not the postcard.

```cpp
// D:\projects\tripplanner\kit/DayIdentity.h  — new
struct DayIdentityRow {
    QString id;
    QDate date;
    QString kind;            // days.kind → TripData.dayKind
    QString portName;        // days.port_name
    QString country;         // days.country
    QString scope;
    int shipTimeOffsetMin{0};// days.ship_time_offset_min — persisted, K26
    QString portTitle;       // composed in memory only, K11 — not written to last-good
    int dayNumber{0};        // from trips.start, K10 — not written to last-good
};

// AMENDED 2026-09-05 by K-12. Migration 021 (Phase G, G.5) dropped `trips.ship`
// and moved the name to `segments.vehicle_name`, so the journal token is a
// PER-DAY answer: `DayIdentityRow::vehicleName`, resolved from the segment whose
// start..end span the day's date. `DayIdentityTrip::ship` no longer exists, and
// `DayIdentitySnapshot` carries `QVector<TripSegment> segments`. Every "trips.ship"
// below reads as "the covering segment's vehicle_name". See kit/DayIdentity.h.
struct DayIdentityTrip {
    QString id;
    QString name;
    QString reservation;
    QDate start;
    QDate end;
    int dayCount{0};    // start..end inclusive, else listed count
};

struct DayIdentitySnapshot {
    DayIdentityTrip trip;
    QVector<DayIdentityRow> days;
    QDate liveDate;     // K8, not a server field
};
```

`TripData` stays the fat fixture struct. The channel does not write occasions, ashore, or leave-by into `TripData`. The ViewModel overlays identity fields only.

**`ship_time_offset_min` is a hard requirement of PR 1.** The field already exists on `days`
(`D:\projects\tripplanner\host\pb_migrations\002_collections.js:79`). PR 1 parses it, PR 1 persists
it, and PR 1 reads it back. Do not treat it as a later request from Brief 13.

Two facts make it load-bearing. Design brief 15 K9 stamps every capture with the ship clock, and
Brief 13 derives the whole leave-by ladder from it. Today the seed writes literal `0`
(`D:\projects\tripplanner\host\tools\seed-escape-timeline.mjs:81`), so the client would resolve offset
`0`, source `unknown`, confidence `0` on a sailing whose eastbound clock advance happens once and
never returns. A dropped field there is a missed ship, not a cosmetic gap. The value stays a
number of minutes; this brief does not derive the offset table and does not read the device zone.

### Projection (pure)

New file `D:\projects\tripplanner\kit/DayIdentityProject.cpp`. No network. No clock. Tests call the functions directly.

| Export | Rule | Pin |
|---|---|---|
| `parsePbDate(QString)` | Accept `yyyy-MM-dd`. If longer, take the first 10 characters when they parse as ISO. Else invalid. | `"2026-09-28 00:00:00.000Z"` and `"2026-09-28T00:00:00.000Z"` → 28 Sep 2026. Garbage → invalid. |
| `composePortTitle(port, country)` | Trim. Empty `port_name` → `""` (do not fall back to country). Else empty country → port. Else `port + ", " + country`. No case change. | `"Halifax" + "Canada"` → `"Halifax, Canada"`. `"Atlantic" + ""` → `"Atlantic"`. `"" + ""` → `""`. `"" + "Canada"` → `""`. |
| `dayNumber(start, date)` | Copy the Brief 09 `captionDayIndex` formula: UTC midnight of each ISO date, `round((b - a) / 86400000) + 1`. Either invalid → 0. | Embark 1. Halifax 3. Disembark 17. |
| `dayCount(start, end)` | Inclusive calendar days. Either invalid → 0 (caller then uses `days.size()`). | 26 Sep–12 Oct 2026 → 17. |
| `projectRow(trip, dayJson)` | Parse fields. `kind` maps 1:1 to `dayKind`. `ship_time_offset_min` parses as an integer; a missing or non-numeric value is `0`. | `drive` / `rest` stay as themselves. No plate for those kinds (**Brief 08 K19**). Halifax seed offset is `0` today; a later curator edit must reach the phone without a client change. |
| `projectSnapshot(tripJson, dayItems, liveDate)` | Sort by date ascending. Drop a row with an invalid date. Keep a sea day with empty port. | 17 Escape rows. `2026-10-05` `portTitle` empty (**K12**). |

PocketBase `date` fields often arrive as `"2026-09-26 00:00:00.000Z"`. Caption already uses `date ~ "yyyy-MM-dd"` for that reason (`CaptionChannel.cpp:237–240`). Projection must not require a bare `yyyy-MM-dd` body.

`dayNumber` uses `trip.start`, not the index in the fetched list. A missing server row must not shift later numbers.

### `portTitle` map (Escape)

| Date | Seed `port_name` | Seed `country` | Composed `portTitle` | Fixture today |
|---|---|---|---|---|
| 2026-09-26 | New York | USA | `New York, USA` | same |
| 2026-09-27 | Atlantic | (empty) | `Atlantic` | same |
| 2026-09-28 | Halifax | Canada | `Halifax, Canada` | same |
| 2026-09-29 | Sydney NS | Canada | `Sydney NS, Canada` | same |
| 2026-09-30 … 10-03 | Atlantic crossing | (empty) | `Atlantic crossing` | same |
| 2026-10-04 | Ponta Delgada | Portugal | `Ponta Delgada, Portugal` | same |
| **2026-10-05** | **(empty)** | **(empty)** | **(empty)** | `Atlantic crossing` |
| 2026-10-06 | Madeira | Portugal | `Madeira, Portugal` | same |
| 2026-10-07 | Gibraltar | UK territory | `Gibraltar, UK territory` | same |
| 2026-10-08 | Motril | Spain | `Motril, Spain` | same |
| 2026-10-09 | Melilla | Spain | `Melilla, Spain` | same |
| 2026-10-10 | Ibiza | Spain | `Ibiza, Spain` | same |
| 2026-10-11 | Palma de Mallorca | Spain | `Palma de Mallorca, Spain` | same |
| 2026-10-12 | Barcelona | Spain | `Barcelona, Spain` | same |

Stamp on a live Halifax day is still `HALIFAX` / `CANADA`. The ViewModel may read `portName` / `country` from the overlay and uppercase them. It must not invent a place when both are empty.

Artwork on live `2026-10-05`: `setPortTitle("")` → empty `portName` → `ArtworkChannel` stays `idle` (`ArtworkChannel.cpp:224–228`). Caption still keys `days:2026-10-05`.

### Live date (**K8**)

```
liveDate =
    parse(TP_LIVE_DATE) if valid
    else fixture header liveDate if valid
    else first day in the active list
```

No `QDate::currentDate()`. No `ship_time_offset_min` in this brief.

Look-lock and `tst_day_pager.qml` keep Halifax when env is unset, because they stay on the fixture miss path (**K6**, **K7**).

A desktop run with `TP_URL` set and `TP_LIVE_DATE` unset still uses fixture `liveDate` `2026-09-28`. The visible day does not jump to 14 Aug 2026.

### Trip pick (**K9**)

```mermaid
flowchart TD
  A[ensure] --> B{TP_TRIP_ID set?}
  B -->|yes| C[GET /api/collections/trips/records/:id]
  C --> C2{status 200 and record body?}
  C2 -->|no| I[failed — keep last-good]
  C2 -->|yes| K[load days]
  B -->|no| D[GET trips sort=+start perPage=50]
  D --> E{TP_TRIP_RESERVATION set?}
  E -->|yes| F[first row whose reservation matches]
  E -->|no| G{items.length == 1?}
  G -->|yes| H[that row]
  G -->|no| I
  F --> J{found?}
  J -->|no| I
  H --> K
  J -->|yes| K
```

A `TP_TRIP_ID` miss is 404, 403, status 0, or a 200 with an empty record. Do not list days. `identityState = failed`. Keep last-good. Same as the many-trip fail path.

Filter for days. PocketBase `page` is **1-based**. First GET:

```
GET /api/collections/days/records
  ?filter=trip="<id>"
  &sort=+date
  &perPage=50
  &page=1
```

If `totalPages > 1`, GET `page=2`, then `page=3`, and so on, with the same `filter`, `sort=+date`, and `perPage=50`. Append `items` in page order. Do not send `offset`. Escape is 17 rows and fits one page. Tests still fake two pages and pin the second GET as `page=2`.

Do not filter days by `date` for the list. The pager needs the whole calendar. Last-good stores that whole calendar (**K26**).

Relation filter uses `trip = "<id>"`. Pin both a hit and a zero-row result.

### Client sequence

`ensure()` runs inside the repository, not inside `TodayViewModel::notifyAll` (**K25**). The
ViewModel asks the repository for the visible day and paints what comes back. The repository
starts a refresh when **K25** allows one, and the transport returns at once (**K2**).

1. **Idle check.** If `TP_URL` or password is empty, `state = idle`. Do not read last-good. The repository serves the fixture. Stop.
2. **Ready skip.** If `identityState` is `ready` and `snapshot.days` is non-empty, return. Do not auth. Do not list. Pager swipes take this path.
3. **Load last-good if memory is empty.** A valid cache paints immediately, before any network call. `state` stays `checking` until the fetch ends. The sync-state chip carries `checking` (**K5**).
4. **Auth.** Same POST as `ArtworkChannel` / `CaptionChannel`: `/api/collections/users/auth-with-password`. Token in memory. Status 0 → `offline`, keep overlay. Other fail → `failed`, keep overlay.
5. **Resolve trip.** **K9**. `TP_TRIP_ID` non-200 or empty record → `failed`, keep overlay, stop. Do not list days.
6. **List days.** `page=1`, then `page=2`… if `totalPages > 1`. Status 0 → `offline`, keep overlay. Empty after a 200 → `failed`, keep overlay (do not persist an empty list).
7. **Project and persist.** Write the full calendar to `days/last-good.json` (**K26**). Replace memory. If the previous selected date still exists, keep it. Else select `liveDate` (**K8**, **K15**). `state = ready`. Emit one change signal so the repository republishes the visible day.
8. **Repaint.** The repository signals the ViewModel. The ViewModel projects the new day, syncs `FixtureTrip::selectDate(visibleDate)` once, and emits. That `selectDate` call is a no-op when the fixture is already on that date (**K25**). Artwork and caption then take their keys from the repository (PR 5).

QML never runs this sequence.

There is no 5-second poll. A calendar is not a generate job. The repository refreshes on first
configured read, `setBaseUrl`, a trip-pick setter, or `refresh()`. A pager swipe must produce
**zero** extra HTTP calls.

**The first paint never waits on the network.** The cache paints, the request runs on the
transport's own signal path, and the reply repaints. `TodayViewModel` performs no I/O and holds
no re-entrancy flag (**K25**). `FixtureRepository::setTrip`
(`client/FixtureRepository.cpp:29`) connects `FixtureTrip::tripChanged` to a lambda that
rebuilds the snapshot and emits `TripRepositorySignals::changed`; a nested call is now a second
projection pass over the same rows, which is cheap and correct.

### `identityState` values

| Value | Meaning | Painted identity | Sync-state chip (app-spec §5.2) |
|---|---|---|---|
| `idle` | No URL or no password | Fixture | none |
| `checking` | Auth or list in progress | Last-good if present, else fixture | none |
| `ready` | Live list projected and cached | Live rows | none (`Synced`) |
| `offline` | Transport status 0 | Last-good if present, else fixture | `Offline` |
| `failed` | Auth fail, `TP_TRIP_ID` miss, no trip, empty days, or 4xx | Last-good if present, else fixture | `Sync failed` |

No new user-facing sentence. The chip is a glyph and a number, and its copy is already fixed in
app-spec §5.2. The chip is the one signal that separates live from week-old (**K5**, **K10**), so
PR 4 binds it. Never paint stale rows with every state signal suppressed.

### Last-good cache

Directory: Qt `AppDataLocation` + `days/`.

```
<AppData>/TripPlanner/days/trip_calendar.json  (was days/last-good.json before TDD step 3.5)
```

This file is the **full trip calendar**, not one visible day (**K26**). It is not the caption `{ subjectKey: text }` map.

**This cache is an interim store.** It is one of three ad-hoc local stores the channel briefs add
(`days/last-good.json` here, `occasions/last-good.json` in Brief 11, `leaveby/{date}.json` in
Brief 13). TDD 01 Phase 3 step 3.5 replaces all three with `LocalStoreRepository` on SQLite. Keep
the read and write behind `ITripRepository` so that step swaps the implementation and no
ViewModel changes.

**On-disk contract.** Store the sample JSON only. Server fields plus `liveDate`. Do not persist `portTitle` or `dayNumber`.

```json
{
  "trip": {
    "id": "…",
    "name": "Norwegian Escape — New York to Barcelona",
    "ship": "Norwegian Escape",
    "reservation": "65851725",
    "start": "2026-09-26",
    "end": "2026-10-12"
  },
  "liveDate": "2026-09-28",
  "days": [
    {
      "id": "…",
      "date": "2026-09-28",
      "kind": "port",
      "port_name": "Halifax",
      "country": "Canada",
      "scope": "…",
      "ship_time_offset_min": 0
    }
  ]
}
```

`DayIdentityCache::write(const DayIdentitySnapshot &)` emits those server fields and `liveDate`. `DayIdentityCache::read` returns miss or calls `projectSnapshot` so Halifax is day 3 and `portTitle` is `Halifax, Canada` after a round-trip.

Every stored key is named and typed (**K26**). A later brief that needs a new day field adds that
field here, to `DayIdentityRow`, and to the cache test. Brief 12 adds its seven call-time fields
that way. Do not invent a second GET for those fields, and do not add an untyped `extra` bag.

Write only after a successful non-empty **full** list. A write fail leaves memory as-is and does not throw.

Read: missing file, unreadable JSON, missing `days` array, or empty `days` → miss. Do not throw. Do not clear a snapshot already in memory.

Size: ~4 KB for 17 days. Latency target: one auth + two GETs < 500 ms on the tailnet, off the paint path. The timeout stays the transport default, 5 s per call, and it expires on the transport's own signal path (**K2**).

### ViewModel over the repository

`TodayViewModel` holds `ITripRepository *` and nothing else. It does not hold a channel pointer,
it does not know which source answered, and it carries no "live else fixture" branch in a getter.
`create()` wires the repository; the repository owns `FixtureRepository`, the channel, and the
cache. TDD 01 Phase 3 step 3.1 extracts that interface, and this brief is its second consumer.

The repository answers one call, `visibleDay()`, with a projected day plus a source tag
(`live`, `lastGood`, `fixture`, `none`). Source selection is **K5** order, and it happens once,
behind the interface. Each getter then formats one field of that answer:

| Getter | Value |
|---|---|
| `dateLabel` | format the day's date, same `QLocale::c()` string |
| `journalLine` | `ship + " · day " + n + " of " + m` |
| `stampPlace` | `portName` upper |
| `stampRegion` | `country` upper |
| `stampDate` | format the day's date |
| `fixtureBanner` | fixture `label` on source `fixture`; empty on `live` and `lastGood` (**K10**) |
| `syncChip` | from `identityState` and the source tag (**K5**) |
| `canGoPrev` / `canGoNext` / `isLiveDay` | the repository's day list and **K8** liveDate |
| `heroSource` | cache `file://` if present; if `TP_URL` set and no cache, **empty** (**K27**) |

On source `fixture`, `journalLine` is fixture `Escape · day n of m` and `stampPlace` /
`stampRegion` are the first-comma split of fixture `portTitle`. `FixtureRepository` performs that
split, so the ViewModel does not branch.

`heroSource` on the live path does not call `resolveHero` (`TodayViewModel.cpp:471–473`). A live
`kind` does not pick a plate while the channel is configured. After PR 5, `rememberVisibleHero`
uses the day's `portName` on sources `live` and `lastGood`. Source `fixture` still splits fixture `portTitle` on the first comma.

Pager (**K25**):

```
selectPrevDay / selectNextDay / selectLiveDay
  ITripRepository walks its day list
  FixtureTrip::selectDate(date)   // once; no-op if already that date
  no refresh, no HTTP
```

The repository walks its own list on every source. On source `fixture` that list is the fixture
calendar, so the pager has one code path.

New `bool FixtureTrip::selectDate(const QDate &date)`:

- If `m_days` is non-empty and `m_days[m_selected].date == date`: return true. Do not `project()`. Do not emit.
- Else match `m_days[i].date`. On hit: set `m_selected`, `project()`, emit `tripChanged()`, return true.
- On miss: do not change `m_selected`, return false.

ViewModel on miss: `m_occasions.setRows({})`. Do not keep the previous day's events.

`notifyAll` order (**K25**). Every step is projection. No step performs I/O:

1. Read `repository->visibleDay()`.
2. If the fixture date differs from that day's date: `selectDate(day.date)` once. If they already match, skip (or call; it is a no-op).
3. `m_occasions.setRows(...)` from the fixture after the sync, or empty on a miss.
4. `maybeEnsurePostcard()` — hands the key to the asset channel and returns.
5. `maybeEnsureCaption()` — the same.
6. Emit the existing signals, plus the sync-chip signal.

There is no re-entrancy flag and no `maybeEnsureIdentity()` step. The repository decides when to
refresh, drops a duplicate refresh while one is in flight, and signals when new rows land.

### Artwork and caption rewire (last PR)

`maybeEnsurePostcard`:

```
m_assets->setPortTitle(repository->visibleDay().portTitle)
```

`prefetchOtherDays` walks `repository->days()`. That list is live rows, last-good rows, or fixture
rows, and the ViewModel does not ask which. Unique `portTitle` as today. Each prefetch call
returns at once (**K2**); the loop starts requests, it does not wait on them.

`maybeEnsureCaption`:

```
m_assets->setVisibleDate(repository->visibleDay().date)
```

The artwork and caption descriptors do not grow a new call. **K22**.

`setBaseUrl` on Today reaches the repository, and the repository decides whether to refresh
(**K25**).

### `ArtworkSession`

```cpp
// D:\projects\tripplanner\host\ArtworkSession.h
AssetChannel *channel(const AssetDescriptor &descriptor); // kDayIdentityDescriptor
ITripRepository *tripRepository();
```

`configureFromEnvironment()` also:

- `setBaseUrl(TP_URL)`
- same email / password as the other channels
- `setCacheRoot(AppDataLocation + "/days/")`
- `setTripId(TP_TRIP_ID)`
- `setReservation(TP_TRIP_RESERVATION)`
- `setLiveDateOverride(TP_LIVE_DATE)`

`D:\projects\tripplanner\client\tools\artwork-channel-env.ps1` and `tst_artwork_channel_env.ps1` gain the three new names. They still must not contain `:8091` or `100.102.12.105`.

### What does not move

- `escape_day6.json` contents. Do not rewrite `portTitle`, `shipShortName`, or `label`.
- `TripData` field set. Overlay is a sibling, not a fixture schema change.
- `ARTWORK_OF`, `CAPTION_OF`, migrations.
- QML bind names.
- Word-budget allow list. `fixtureBanner` stays listed so a rename still fails the gate.
- `LeaveBy` identity (**K21**).
- Notification text.

---

## API and interface changes

### New C++ types (all under `D:\projects\tripplanner\host\`)

| Type | Role |
|---|---|
| `DayIdentity.h` | Plain structs. No QObject. |
| `DayIdentityProject.h/.cpp` | Pure parse and compose. |
| `DayIdentityCache.h/.cpp` | Read/write the full calendar as one record in the shared store (`days/trip_calendar.json` since TDD step 3.5). `read` projects. Never throws (**K26**). |
| `DayIdentityDescriptor.h/.cpp` | The descriptor `AssetChannel` runs. Endpoints, trip pick, projection callback, cache binding. **No new channel class.** |
| `DayTripRepository.h/.cpp` | Implements `ITripRepository` over `FixtureRepository`, the cache, and the channel. Owns source order (**K5**). |

The day-identity descriptor (locked enough to transcribe):

```cpp
// A value, not a class hierarchy. AssetChannel runs it.
const AssetDescriptor kDayIdentityDescriptor = {
    /* name        */ "day-identity",
    /* authPath    */ "/api/collections/users/auth-with-password",
    /* readOnly    */ true,
    /* requests    */ { tripById, tripList, dayList },   // K9, paginated
    /* project     */ &projectSnapshot,                  // pure, K10
    /* cache       */ &DayIdentityCache::instance,       // K26
};
```

`ITripRepository` is the ViewModel's only surface (TDD 01 Phase 3 step 3.1):

```cpp
class ITripRepository
{
public:
    virtual ~ITripRepository() = default;

    virtual DayIdentityRow visibleDay() const = 0;   // projected, one day
    virtual QString visibleSource() const = 0;       // live | lastGood | fixture | none
    virtual QVector<DayIdentityRow> days() const = 0;
    virtual DayIdentityTrip trip() const = 0;

    virtual void selectPrevDay() = 0;                // walk the list; no HTTP
    virtual void selectNextDay() = 0;
    virtual void selectLiveDay() = 0;
    virtual bool selectDate(const QDate &date) = 0;
    virtual bool canGoPrev() const = 0;
    virtual bool canGoNext() const = 0;
    virtual bool isLiveDay() const = 0;

    virtual void refresh() = 0;                      // asynchronous; drops a duplicate
    virtual QString syncState() const = 0;           // idle|checking|ready|offline|failed

signals:
    void changed();                                  // new rows landed; repaint
};
```

The repository serves `fixture` unless the channel is configured **and** its day list is
non-empty. An idle process never reads the cache file, even if one exists on disk (**K6**). Tests
substitute a fake `ITripRepository`; they do not build a channel to test a ViewModel.

### Existing types

| File | Change |
|---|---|
| `D:\projects\tripplanner\host\ArtworkSession.h/.cpp` | Register the day-identity descriptor. Own `DayTripRepository`. Configure env. |
| `D:\projects\tripplanner\client/FixtureTrip.h/.cpp` | Add `selectDate`. `FixtureRepository` wraps it. |
| `D:\projects\tripplanner\features/today/TodayViewModel.h/.cpp` | `setTripRepository(ITripRepository *)`. Getters read `visibleDay()`. `notifyAll` order. Sync chip. Prefetch from `repository->days()` in the last PR. **Delete `m_notifying`.** |
| `D:\projects\tripplanner\client\CMakeLists.txt` | Add the new `.cpp` files to `TripPlannerCore`. No new `find_package`. Network stays on `TripPlannerNetwork` (TDD 01 Phase 3 step 3.4). |
| `D:\projects\tripplanner\client\tests\CMakeLists.txt` | `tst_day_identity_project`, `tst_day_identity_cache`, `tst_day_identity_descriptor` (fake transport, no Network module), `tst_day_trip_repository`. Loopback case lands in `tst_artwork_channel` (**K18**). `tp_set_test_environment` unsets `TP_URL` and `TP_ARTWORK_PASSWORD`. |
| `D:\projects\tripplanner\tools\verify-ui.ps1` | Banner line names Brief 10. Keep `tst_artwork_channel` on the CMake Network allow list and on the `:8091` grep. Do not add a new Network test binary. If one is added later, name it in both places. |
| `D:\projects\tripplanner\client\tools\artwork-channel-env.ps1` | Load `TP_TRIP_ID`, `TP_TRIP_RESERVATION`, `TP_LIVE_DATE` the same way as `TP_URL`. |

One new QML bind is required: the sync-state chip of app-spec §5.2 (**K5**, **K10**). It lands in
PR 4 and joins the CHROME allow list before QML paints it.

### Environment

| Name | Role |
|---|---|
| `TP_URL` | PocketBase base. Empty → idle. |
| `TP_ARTWORK_EMAIL` | Editor identity. Default `artwork-client@tripplanner.local`. |
| `TP_ARTWORK_PASSWORD` | Editor password. Empty → idle. |
| `TP_TRIP_ID` | Optional trip record id. |
| `TP_TRIP_RESERVATION` | Optional `trips.reservation` match. |
| `TP_LIVE_DATE` | Optional ISO voyage date. Does not use the machine clock. |

The client never reads `TP_ADMIN_*` or `TP_WORKER_*`.

### Server API used (already exists)

| Call | Why |
|---|---|
| `POST /api/collections/users/auth-with-password` | Editor token |
| `GET /api/collections/trips/records/:id` | When `TP_TRIP_ID` set |
| `GET /api/collections/trips/records?sort=+start&perPage=50` | Otherwise |
| `GET /api/collections/days/records?filter=trip="<id>"&sort=+date&perPage=50&page=1` | Full calendar. Then `page=2` if `totalPages > 1`. |

T1: members read. The artwork-client user is already a member and an editor on the Escape scope. This channel needs member read only. Editor is still required because the same login creates artwork and caption rows.

No migration. Collection count unchanged. `D:\projects\tripplanner\docs\access-control-contract.md` gains no row.

---

## Data model changes

None on the server.

On the device, one JSON file under app data (`days/last-good.json`). Full calendar (**K26**). Not SQLite yet, and not a general replica. Deleted when the user clears app data. Not in git. It **was** an interim store, and TDD 01 Phase 3 step 3.5 has since folded it into the shared `kvp_store`: the same full calendar, now one record in `days/trip_calendar.json`, declared by `client/store/DeviceSchema` and written tmp-then-rename. `DayIdentityCache`'s public shape did not change. Brief 12 extends it with named typed fields, never with an untyped bag.

`FixtureTrip` does not grow `country` or `port_name` keys. **Brief 06b K12** stays for the fixture file. The overlay carries those fields from the server.

---

## Alternatives considered

### A1. Full trips/days sync into SQLite

| | |
|---|---|
| **Claim** | Offline calendar for every later brief. One store. |
| **Cost** | Leftover A01. Device registration, schema, conflict. Out of the locked cut. |
| **Verdict** | **Defer, do not reject (K1, K26).** Last-good JSON is enough for 17 rows now. TDD 01 Phase 3 step 3.5 builds `LocalStoreRepository` and this cache retires there. `ITripRepository` is the seam that makes the swap cheap. |

### A2. New PocketBase identity DTO / hook

| | |
|---|---|
| **Claim** | One GET returns ship, live date, composed `portTitle`, day numbers. |
| **Cost** | New hook surface. Live date is a client rule, not a server field. Composed title would freeze **Brief 06b K21** on the server. |
| **Verdict** | **Reject (K4).** List the collections that already exist. Project on the phone. |

### A3. Fetch only the visible day

| | |
|---|---|
| **Claim** | Smaller payload. Artwork already GETs one day. |
| **Cost** | Pager needs neighbors. `day N of M` needs the span. Prefetch needs every `portTitle`. |
| **Verdict** | **Reject.** One list of 17 rows is the thin honest read. Last-good is that full list, not the visible day. |

### A4. Shared auth token on `ArtworkSession`

| | |
|---|---|
| **Claim** | Three channels now each POST login. One token would cut two calls. |
| **Cost** | Couples three types. Caption and artwork already auth themselves. |
| **Verdict** | **Defer.** Independent auth (**K16**) is the smaller change. Revisit if login latency shows up. |

### A5. Device clock as live date

| | |
|---|---|
| **Claim** | After 26 Sep 2026 the phone should open on “today”. |
| **Cost** | Before sail, look-lock jumps to embark. Tests that assume Halifax break unless every suite sets `TP_LIVE_DATE`. DeviceClock is named later work. |
| **Verdict** | **Reject for this brief (K8).** Keep voyage date injected. |

### A6. Keep fixture `shipShortName` / banner even when live

| | |
|---|---|
| **Claim** | Chrome pin of 21 and the 5-word banner never move. Look-lock pixels stay. |
| **Cost** | Live Today would still say `Escape` and `design fixture - not sync` while days come from `:8091`. The banner would be a lie. |
| **Verdict** | **Reject as the live overlay (K10, K24).** Idle path keeps both strings. Live path uses `trips.ship` and an empty banner. |

---

## Security and privacy considerations

| Concern | Severity | Mitigation |
|---|---|---|
| Compiled production URL or trip id | High | **K17.** Env only. Gate already fails `:8091` and `100.102.12.105` under `host/`. |
| Token on disk | Medium | Memory only. Same as **Brief 06b K10**. |
| Last-good file holds itinerary | Low–medium | App data. T1 itinerary is trip-shared colour, not a journal. Clear-app-data removes it. Do not log the full JSON at info. |
| Scope leak: wrong trip listed | High | T1 list returns only rows the editor may read. Trip pick does not walk a second user's trip. Tests pin a 403 / empty list as `failed` with last-good kept. |
| Superuser as the phone | High | Forbidden. Artwork-client is the identity. Superuser is break-glass for seed. |
| QML Network | High | No Network in QML. Channel stays in C++. |
| Push of a port name | Medium | Notification text stays generic. This channel does not send push. |

Threat model in one line: the phone may read the trip calendar the artwork-client already may read; it may keep that calendar in app data; it may not write days; nobody else may read that token.

---

## Observability

| Signal | Where |
|---|---|
| State | `ITripRepository::syncState()` — `idle` / `checking` / `ready` / `offline` / `failed` |
| Sync chip | app-spec §5.2 chip, bound in PR 4. `offline` and `failed` are visible to the traveler (**K5**). |
| Pipeline log | One line via `ArtworkPipelineLog`: `day-identity <state> <date> <portTitle> <n>/<m>` |
| qInfo | Same short line. Do not print the password. Do not print the full cache. |
| Last error | `lastError()` — `login failed`, `no trip`, `trip lookup failed`, `day list failed`, `empty days` |
| Chrome | Idle pin stays 21 + banner 5. Live overlay tests pin `wordCount(journalLine) == 7` for `Norwegian Escape · day 3 of 17`. |
| Env loader | `tst_artwork_channel_env.ps1` covers the three new names and still fails a hardcoded `:8091`. |

Latency: auth + trip GET + days GET, all asynchronous. Budget 3 × 5 s worst case **off** the paint
path. Typical < 500 ms. The visible screen never waits on any of it (**K2**).

Storage: one ~4 KB file.

Do not add a server metric. The server does not learn a new collection.

---

## Rollout plan

### Stage 1 — pure projection and cache (PR 1)

No HTTP. No ViewModel change. Client gate gains two test binaries.

### Stage 2 — channel + fake HTTP (PR 2)

The descriptor and `DayTripRepository` compile into `TripPlannerCore`. Today still paints the fixture.

### Stage 3 — session and env (PR 3)

`ArtworkSession` owns the channel. Loopback transport test. Launch loader accepts the new env names. Still no ViewModel overlay.

### Stage 4 — Today overlay and pager (PR 4)

Identity chrome can go live when `TP_URL` is set. Artwork and caption still key the fixture. Idle look-lock unchanged.

### Stage 5 — rewire keys (PR 5, last)

Artwork and captions take `portTitle` / `date` from the overlay. Fixture remains the miss path when idle or when last-good is empty.

### Rollback

- Unset `TP_URL` or the password. Channel goes idle. Fixture returns. No QML revert.
- Delete `<AppData>/TripPlanner/days/trip_calendar.json  (was days/last-good.json before TDD step 3.5)`. Next configured run refetches. Idle run never reads it.
- Revert PR 5 alone: keys return to fixture; overlay chrome from PR 4 can stay.
- No server down-migration. No schema to roll back.

No QML feature flag. `TP_URL` plus last-good **is** the flag.

### Look-lock note

A desktop look-lock that already sets `TP_URL` for live art will, after PR 4, paint `Norwegian Escape · day 3 of 17` (7 helper tokens) and an empty banner, still on Halifax if `TP_LIVE_DATE` is unset (fixture `liveDate`). That is **K24**, not a bug. After PR 5, artwork/caption keys come from composed `Halifax, Canada` / `2026-09-28` — the same strings the fixture already had. Live `heroSource` miss stays empty (**K27**). The polaroid image path does not move for Halifax when a cache file exists.

---

## Test plan by seam

Every new test binary is added to `D:\projects\tripplanner\client\tests\CMakeLists.txt`. Client coverage floor stays 99 percent lines. Server `verify.ps1` file list does not grow.

### Seam 1 — projection (`tst_day_identity_project.cpp`)

| Case | Expect |
|---|---|
| Expected | Halifax row → `portTitle` `Halifax, Canada`, `dayNumber` 3, `kind` `port` |
| Expected | `trips.start`/`end` → `dayCount` 17 |
| Expected | PB datetime `2026-09-28 00:00:00.000Z` parses |
| Edge | Sea `Atlantic` + empty country → `Atlantic` |
| Edge | `2026-10-05` empty port and country → empty `portTitle` (**K12**) |
| Edge | Empty port + `Canada` → empty `portTitle` (**K11**, no country fallback) |
| Edge | `Gibraltar` + `UK territory` → `Gibraltar, UK territory` |
| Edge | `Foo, Bar` + `Baz` compose as `Foo, Bar, Baz` (last-comma parse still yields country `Baz`) |
| Expected | `ship_time_offset_min` 360 on a row projects as `shipTimeOffsetMin` 360 |
| Edge | Missing `ship_time_offset_min` → `0` |
| Error | Non-numeric `ship_time_offset_min` → `0`, row kept |
| Error | Invalid date dropped from snapshot |
| Error | Either date invalid → `dayNumber` 0 |

### Seam 2 — cache (`tst_day_identity_cache.cpp`)

| Case | Expect |
|---|---|
| Expected | Write then read the **full** 17-row calendar. After `projectSnapshot`, Halifax is day 3 and `portTitle` is `Halifax, Canada`. Disk JSON has no `portTitle` and no `dayNumber`. |
| Expected | `ship_time_offset_min` survives write then read, non-zero value |
| Edge | Day object without `ship_time_offset_min` reads as `0` |
| Edge | Missing file → miss, no throw |
| Edge | Empty `days` → miss |
| Error | Corrupt JSON → miss, memory snapshot unchanged if already loaded |
| Error | Write to a non-writable path → false, memory unchanged |

### Seam 3 — descriptor on `AssetChannel` (`tst_day_identity_descriptor.cpp`, fake transport)

| Case | Expect |
|---|---|
| Expected | Auth + one trip + 17 days → `ready`, Halifax live, `portTitle` composed |
| Expected | A read returns before the fake transport delivers; the reply arrives by signal (**K2**) |
| Expected | `ship_time_offset_min` reaches the cache file and the projected row |
| Expected | `TP_TRIP_ID` hits `GET /api/collections/trips/records/:id` then lists days |
| Expected | Reservation match among two trips |
| Edge | Empty URL or password → `idle`, no HTTP, no cache read |
| Edge | Status 0 after last-good → `offline`, overlay kept |
| Edge | Two pages of days concatenated in date order; second GET is `page=2` with the same `filter`, `sort=+date`, `perPage=50` |
| Edge | A read while `ready` → zero extra HTTP |
| Edge | A second `refresh()` while one is in flight → one request only |
| Edge | Selected date still present after `refresh()` → keep it |
| Edge | Selected date gone after `refresh()` → jump to liveDate |
| Error | Auth 401 → `failed`, last-good kept |
| Error | `TP_TRIP_ID` 404, 403, or empty record → `failed`, last-good kept, **no** days GET |
| Error | Zero trips / many trips and no reservation → `failed`, last-good kept |
| Error | 200 with empty days → `failed`, do not overwrite last-good |
| Error | Idle process ignores a file on disk (**K6**) |

### Seam 4 — transport loopback (`tst_artwork_channel.cpp`)

Add a case in `D:\projects\tripplanner\host/tests/tst_artwork_channel.cpp`. Construct the asynchronous network transport. Local `QTcpServer` on `127.0.0.1` ephemeral port. One auth + one days list (`page=1`). The case waits on the transport's signal; it does not spin an event loop inside the transport. No `:8091`. Do not add `tst_day_identity_transport`.

### Seam 5 — ViewModel over a fake repository (`tst_today_view_model.cpp`)

Every case here drives a fake `ITripRepository`. No case builds a channel, a transport, or a
cache file. That is the point of the seam.

| Case | Expect |
|---|---|
| Expected | Source `fixture`: `dateLabel`, `journalLine`, banner still fixture Halifax |
| Expected | Source `live`: journal line uses `trips.ship`, banner empty, stamp from `port_name` / `country`, chip silent |
| Expected | Source `lastGood`: same rows as `live`, chip paints `Offline` or `Sync failed` (**K5**, **K10**) |
| Expected | Pager next calls `selectDate` once, occasions follow that date, **zero extra HTTP** on the swipe |
| Expected | `selectDate` on the already-selected date does not emit `tripChanged` |
| Expected | `notifyAll` issues no I/O call on the fake repository beyond `visibleDay()` and `days()` |
| Edge | `selectDate` miss → occasions empty |
| Edge | Nested `notifyAll` via `tripChanged` repaints and starts no fetch (no re-entrancy flag exists) |
| Error | Source `none` → fixture miss path, chip paints `Sync failed` |

### Seam 6 — chrome (`tst_hero_chrome.cpp`, `tst_theme.qml`)

Idle pins stay: Today chrome 21, banner 5 words, theme banner string `design fixture - not sync`, theme journal line `Escape · day 3 of 17`. Do not change those numbers for the default fixture path. `tp_set_test_environment` unsets `TP_URL` and `TP_ARTWORK_PASSWORD` so `tst_theme.qml` cannot see a user-level live overlay.

Add a separate case that injects an overlay and pins `wordCount(journalLine) == 7` for `Norwegian Escape · day 3 of 17` (the existing helper counts the middle-dot token) and `wordCount(fixtureBanner) == 0`.

### Seam 7 — key rewire (PR 5, `tst_today_view_model.cpp`)

| Case | Expect |
|---|---|
| Expected | Source `live` Halifax → the artwork descriptor sees `Halifax, Canada`; the caption descriptor sees `2026-09-28` |
| Expected | Prefetch walks `repository->days()` and starts one request per unique `portTitle`, without waiting |
| Expected | `rememberVisibleHero` keys the day's `portName` (`Halifax`), not the fixture first-comma split |
| Expected | Live miss (`TP_URL` set, no cache file) → `heroSource` empty; `resolveHero` not used |
| Edge | `2026-10-05` empty title → artwork `idle`; caption still `days:2026-10-05`; hero memory key is empty `portName`, not fixture `Atlantic crossing` |
| Edge | Source `fixture` still passes fixture `portTitle` / `date` |

### Seam 8 — env loader

`tst_artwork_channel_env.ps1`: new names load from the env file, process values win, empty stays empty, loader still has no `:8091`.

---

## Risks

| Risk | Severity | Mitigation |
|---|---|---|
| Look-lock with `TP_URL` changes journal line and banner after PR 4 | Medium | **K24.** Document the delta. Idle path unchanged. Polaroid key for Halifax does not move. |
| Seed vs fixture drift on 2026-10-05 | Low | **K12.** Empty live stamp. Do not patch the client with fixture text. |
| Three logins on startup | Low | **K16.** Defer shared token (A4). |
| `trip = id` filter form differs on PocketBase 0.39 | Medium | Pin in the fake and in the loopback test. If live list is empty, state `failed` and keep last-good. Do not invent a second filter in QML. |
| Pager desyncs occasions | High | **K14**, **K25.** `selectDate` no-op on match. The pager never refreshes. Seam 5 pins zero extra HTTP on swipe. |
| A blocking call freezes a swipe or the first paint | High | **K2.** Asynchronous transport. The cache paints first and the reply repaints. Seam 3 pins that a request returns before the reply arrives. |
| Stale rows read as live | High | **K5**, **K10.** The repository tags the source and the chip paints `offline` or `sync failed`. Seam 5 pins the chip on a kept last-good. |
| `ship_time_offset_min` dropped in projection or cache | **High** | PR 1 requirement. Seams 1 and 2 pin the value through project, write, and read. Brief 13 and design brief 15 K9 both fail without it. |
| New Network test binary fails `verify-ui.ps1` | High | **K18.** Loopback stays in `tst_artwork_channel.cpp`. |
| User-level `TP_URL` flips `tst_theme.qml` | High | **K24.** `tp_set_test_environment` unsets `TP_URL` and `TP_ARTWORK_PASSWORD`. |
| Leftover last-good poisons idle look-lock | High | **K6.** Idle never reads the file. |
| Chrome word budget on live `Norwegian Escape` | Low | Idle pin stays. Live pin is a separate case. Allow list already includes `journalLine`. |

---

## Open questions

| # | Question | Default if unanswered |
|---|---|---|
| **Q1** | Live `journalLine` uses `trips.ship` (`Norwegian Escape`) (**K10**). If Kelby wants the painted word `Escape` on the live path, that needs a seed field or a later brief. This writer will not invent `Escape`. | **K10** stands. |
| **Q2** | Should a later brief persist the selected date across process restarts? | No in this brief (**K15**). |
| **Q3** | Should Brief 13 `LeaveBy` read this overlay, including an empty live banner? | Out of scope here (**K21**). |

Q1–Q3 do not block the draft. Review can flip Q1 without a second channel.

---

## References

- `D:\projects\tripplanner\docs\design-brief-09-hero-captions.md` — header shape, last-good law, `captionDayIndex`
- `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md` — transport, env, fake HTTP, `portTitle` parse
- `D:\projects\tripplanner\docs\design-brief-05-trip-day-occasion.md` — `trips` / `days` graph
- `D:\projects\tripplanner\docs\tdd-01-architecture.md` §8 — wave order; this PR Plan owns the steps
- `D:\projects\tripplanner\docs\access-control-contract.md` — T1 on `trips` and `days`
- `D:\projects\tripplanner\kit/TripData.h`
- `D:\projects\tripplanner\client\FixtureRepository.cpp` — `setTrip` connects `tripChanged` → `rebuild()` + `TripRepositorySignals::changed`
- `D:\projects\tripplanner\client/FixtureTrip.cpp`
- `D:\projects\tripplanner\features/today/TodayViewModel.cpp`
- `D:\projects\tripplanner\host\ArtworkChannel.cpp`
- `D:\projects\tripplanner\host\CaptionChannel.cpp`
- `D:\projects\tripplanner\host\ArtworkSession.cpp`
- `D:\projects\tripplanner\host\pb_migrations\002_collections.js`
- `D:\projects\tripplanner\host\tests\fixtures\reference-trip-data.js` `DAY_DEFS`
- `D:\projects\tripplanner\client\fixtures\escape_day6.json`

---

## PR Plan

Each PR is independently reviewable and leaves the client gate green. Tests land in the same PR as the code, written first. No server PR.

### PR 1 — Pure day-identity projection and last-good cache

- **Title:** Add day-identity projection and last-good cache
- **Files / components:** `D:\projects\tripplanner\kit/DayIdentity.h`; `D:\projects\tripplanner\kit/DayIdentityProject.h`; `D:\projects\tripplanner\kit/DayIdentityProject.cpp`; `D:\projects\tripplanner\client/DayIdentityCache.h`; `D:\projects\tripplanner\client/DayIdentityCache.cpp`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`; `D:\projects\tripplanner\kit/tests/tst_day_identity_project.cpp`; `D:\projects\tripplanner\client\tests\tst_day_identity_cache.cpp`
- **Depends on:** none
- **Changes:** Pure parse of PocketBase dates, `composePortTitle` (**K11**: empty `port_name` → empty, no country fallback), `dayNumber`, `dayCount`, snapshot project. Cache stores server fields + `liveDate` only; every key is named and typed (**K26**). `read` runs `projectSnapshot`. **`ship_time_offset_min` is required in this PR:** project it, persist it, read it back, and pin a non-zero value end to end. Design brief 15 K9 and Brief 13 both fail without it, and today the seed writes literal `0` on a sailing that advances the clock eastbound. Pin: disk has no `portTitle` / `dayNumber`; Halifax recomputes as day 3. No `extra` object. Empty 2026-10-05 title. Corrupt cache miss. No HTTP. No ViewModel. No Network include. Header comment names the cache an interim store that Phase 3 step 3.5 retires.

### PR 2 — Day-identity descriptor and the trip repository

- **Title:** Add the day-identity descriptor and DayTripRepository
- **Files / components:** `D:\projects\tripplanner\host\DayIdentityDescriptor.h`; `D:\projects\tripplanner\host\DayIdentityDescriptor.cpp`; `D:\projects\tripplanner\host\DayTripRepository.h`; `D:\projects\tripplanner\host\DayTripRepository.cpp`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`; `D:\projects\tripplanner\host/tests/tst_day_identity_descriptor.cpp`; `D:\projects\tripplanner\host/tests/tst_day_trip_repository.cpp`; `D:\projects\tripplanner\host/tests/fake/FakeArtworkTransport.h` (reuse)
- **Depends on:** PR 1. TDD 01 Phase 3 steps 3.1 to 3.3 (`ITripRepository`, the asynchronous transport, `AssetChannel`).
- **Changes:** **No new channel class.** A descriptor value plus `AssetChannel` (**K2**). Auth, **K9** trip pick including `TP_TRIP_ID` miss (404/403/empty → `failed`, no days GET). Paginated days list with `page`, `perPage=50`, `sort=+date`; second GET is `page=2`. Every request returns at once and delivers by signal; pin that a read returns before the fake transport replies. `refresh()` forces a list and drops a duplicate while one is in flight. `DayTripRepository` owns source order (**K5**) and the source tag. Last-good load and save of the full calendar, `ship_time_offset_min` included. The pager walks the list and never refreshes. **K8** liveDate. States and the chip value. Fake transport only. Idle does not read the cache. Failed or offline keep last-good. Empty 200 does not overwrite. Today still paints the fixture. No Network module on these test binaries.

### PR 3 — Session, env, and loopback transport

- **Title:** Wire the day-identity descriptor into ArtworkSession and env
- **Files / components:** `D:\projects\tripplanner\host\ArtworkSession.h`; `D:\projects\tripplanner\host\ArtworkSession.cpp`; `D:\projects\tripplanner\client\tools\artwork-channel-env.ps1`; `D:\projects\tripplanner\client\tools\tst_artwork_channel_env.ps1`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`; `D:\projects\tripplanner\host/tests/tst_artwork_channel.cpp`; `D:\projects\tripplanner\tools\verify-ui.ps1`
- **Depends on:** PR 2
- **Changes:** `ArtworkSession` registers the descriptor, owns `DayTripRepository`, and configures `TP_URL`, email, password, cache root, `TP_TRIP_ID`, `TP_TRIP_RESERVATION`, `TP_LIVE_DATE`. The repository stays unbound until PR 4; `TodayViewModel::create` already builds `ArtworkSession` and needs no edit in this PR. Env loader tests. One loopback case in **existing** `tst_artwork_channel.cpp` (the asynchronous network transport + `QTcpServer` on `127.0.0.1`; the case waits on a signal, not on an event loop inside the transport). No new test binary. `verify-ui.ps1` banner names Brief 10 and keeps `tst_artwork_channel` on the Network allow list and the `:8091` grep. `tp_set_test_environment` unsets `TP_URL` and `TP_ARTWORK_PASSWORD`. Launch path still idle when env is empty.

### PR 4 — Today over the repository, pager, and `FixtureTrip::selectDate`

- **Title:** Bind Today identity chrome to ITripRepository
- **Files / components:** `D:\projects\tripplanner\client/FixtureTrip.h`; `D:\projects\tripplanner\client/FixtureTrip.cpp`; `D:\projects\tripplanner\features/today/TodayViewModel.h`; `D:\projects\tripplanner\features/today/TodayViewModel.cpp`; `D:\projects\tripplanner\client\tests\tst_fixture_trip.cpp`; `D:\projects\tripplanner\features/today/tests/tst_today_view_model.cpp`; `D:\projects\tripplanner\features/today/tests/tst_hero_chrome.cpp`; `D:\projects\tripplanner\features/today/tests/qml/tst_day_pager.qml` (restore live day still Halifax when idle); `D:\projects\tripplanner\client\tests\CMakeLists.txt` (`tp_set_test_environment` unset if not already in PR 3)
- **Depends on:** PR 3
- **Changes:** `TodayViewModel` takes `ITripRepository *` and drops every channel pointer. `selectDate` with no-op / no emit when the date already matches (**K25**). **Delete `m_notifying`** and its guarded branches; the ViewModel performs no I/O, so the flag has nothing to guard. Getters read `visibleDay()` and the source tag; no getter branches on "live else fixture". Bind the sync-state chip (**K5**, **K10**) and add it to the CHROME allow list. Fixture-source chrome pins unchanged (21 words, banner 5). New live-source chrome case pins **7** journal-line tokens and a silent chip; a `lastGood` case pins a visible chip. Occasion sync by date; miss clears occasions. Seam 5: swipe next → zero extra HTTP. Artwork and caption still receive fixture `portTitle` / `date`. QML gains the chip only.

### PR 5 — Artwork and caption keys from day identity

- **Title:** Key artwork and captions from the trip repository
- **Files / components:** `D:\projects\tripplanner\features/today/TodayViewModel.cpp`; `D:\projects\tripplanner\features/today/tests/tst_today_view_model.cpp`; `D:\projects\tripplanner\tools\verify-ui.ps1` (comment that keys no longer come from JSON when the repository serves live or last-good rows)
- **Depends on:** PR 4
- **Changes:** `maybeEnsurePostcard`, `prefetchOtherDays`, and `maybeEnsureCaption` read `repository->visibleDay()` and `repository->days()`. The repository has already chosen the source, so no getter branches. Empty 2026-10-05 title leaves artwork idle and still keys the caption by date. Live `heroSource` miss stays empty (**K27**); do not pass a live `kind` to `resolveHero` while `TP_URL` is set. `rememberVisibleHero` keys the day's `portName` on sources `live` and `lastGood`. This is the last PR: the fixture is the miss path only. The artwork and caption descriptors do not grow a new call (**K22**).

After PR 5, Brief 11+ may take `trip.id` and the visible `date` from `ITripRepository`. They are not this brief.

---

*End of Design Brief 10.*
