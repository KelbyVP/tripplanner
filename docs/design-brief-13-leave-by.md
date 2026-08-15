# Design: Brief 13 — Leave-by engine

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 13 — leave-by engine (fixture item 6) |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-08-14 |
| **Status** | Draft — rev 2 after design review |
| **Depends on** | Brief 06 fixture client. **TDD 01 Phase 3, steps 3.1 to 3.4** (`ITripRepository`, the asynchronous transport, `AssetChannel`, the link split) and the Plane 4 `TimeDomain` module. Brief 10 visible day (full `days` row, **Brief 12 K9**). Brief 12 ashore / all-aboard fields. Briefs 01–05 and 07–09 in tree. |
| **Immediate use** | The Today leave-by chip (`LeaveBy.hasLeaveBy` / `LeaveBy.leaveBy`) and the Leave-by Bridge screen. |
| **Generation host** | None. The phone computes leave-by. dad2023 and SERVER-2019 do not run this engine. |
| **Numbering** | This brief is **13**. Cross-brief references use the full form, for example **Brief 13 K1** or **Brief 12 K10**. |

This document locks what the first real leave-by engine **is**. It is detailed enough that a build brief can be written largely by transcription.

**Key Decision numbering:** all **K1–K30** below are **Brief 13** decisions.

This brief is the **engine half** of app-spec A06. It does **not** close A06 or product-spec §6.4 maps. Offline tiles, routing, and GPS stay a later maps brief. Do not mark tracker item 6 done when this brief lands.

---

## Overview

Leave-by is still fixture chrome. Halifax is the only day in `D:\projects\tripplanner\client\fixtures\escape_day6.json` that carries `leaveBy`, `allAboard`, `slackMinutes`, `clockLabel`, and the location sentences. `LeaveByViewModel::hasLeaveBy()` is `!leaveBy().isEmpty()`. The clock is the string `2:47`, not a timer. Slack `80` disagrees with `2:47` → `3:05`. Brief 06 PR3 deferred the engine to A06.

This brief builds the first engine the phone can run before 2026-09-26: a ship-time clock, leave-by from Brief 12 `days.all_aboard` minus curated walk and buffer, the ok/warn/alert ladder, and `hasLeaveBy` from the live day kind. Last-good never blanks the chip or the page. The fixture remains the miss path. **Maps, tiles, routing, and GPS stay out.** Group member dots stay Brief 14.

---

## Background and motivation

### Current state

| Piece | State |
|---|---|
| Today chip | `D:\projects\tripplanner\client\qml\screens\TodayScreen.qml:65–96`. `leaveByCue` binds `LeaveBy.hasLeaveBy`, `leaveByLabel`, `leaveBy`. Hidden when the string is empty. |
| Leave-by page | `D:\projects\tripplanner\client\qml\screens\LeaveByScreen.qml`. Bridge surface. Giant numeral, location card, progress bar, fixture group rows, standby card. No `?` subtraction. No map pane. No Start-back / Take-a-taxi control. |
| ViewModel | `D:\projects\tripplanner\client\src\LeaveByViewModel.h` / `.cpp`. Pass-through of fixture fields. `clockLine()` concatenates `clockLabel` + `shipTimeLabel`. `effectiveSlack()` is `slackMinutes - demoOffset`. Ladder already exists: `< 0` alert, `< 30` warn, else ok. |
| Fixture | Halifax only (`escape_day6.json:97–116`). Display `leaveBy` `3:05`, display `allAboard` `4:30`, `clockLabel` `2:47`, `slackMinutes` `80`, `travelMeta` `18 min walk + buffer`, authored `locationTitle` / `locationMeta` / `slackLine`. Sydney is `port` with no leave-by keys. Tests pin that (`tst_leave_by_view_model.cpp:480–498`). Brief 12 **K12** adds structured `allAboardHhmm` `"16:30"` and `gangwayOpen` `"08:00"`. Display `allAboard` stays `"4:30"`. |
| Day kind | Fixture `dayKind`. Brief 10 replaces `date` / `kind` / `portTitle` with a live day channel. `ship_time_offset_min` is on `days` today (`002_collections.js:79`) and must pass through Brief 10 last-good (**Brief 12 K9**). Brief 10 does not invent the offset table. |
| Ashore / all-aboard | Brief 12 owns `days.arrival`, `days.gangway_open`, `days.all_aboard`, `days.tender`, `days.tender_out_min`, `days.tender_back_min`, `days.gangway_queue_min`. Those columns are not in tree yet (`002_collections.js:67–80`, `008_timeline_fields.js`). This brief does not add them. |
| Clock | String. `QTimer` exists only on `TodayViewModel` for artwork/caption poll (`TodayViewModel.h:164`). `--look-lock` today freezes skin only (`main.cpp:36`). |
| Map | Brief 06 **K15** specified a gray grid. The shipped page is a location card and a bar (`LeaveByScreen.qml:120–167`), not a grid. No GPS, no tiles, no routing. App-spec §6.2 acceptance (map pane, 1.4 km simulated fix) stays on the later maps brief. |
| Word budget | `D:\projects\tripplanner\client\tools\word_budget_check.py` CHROME list. `tst_hero_chrome.cpp:61–76` pins Leave-by at **64** words. App-spec §2.9 wanted ~8 at rest with arithmetic behind `?`. |
| Demo | `setDemoOffsetMinutes` / `setDemoState`. C++ test API, not QML (`tst_leave_by_view_model.cpp:427–429`). |
| Windows | App-spec §3.3 / §16: read-only party view. No desktop alert. No GPS. |
| Notifications | Server push stays generic. App-spec §11 makes leave-by the one local exception, time only, and requires an inbox mirror. Inbox is A02. Not built. |
| Look-lock | `TripPlannerApp.exe --look-lock --page leaveby`. `SkinController::lookLock()`. Pins: `tst_theme.qml:244`, `tst_leave_by_view_model.cpp:437–497`, `tst_day_pager.qml:119` all expect `LeaveBy.leaveBy == "3:05"`. |

### Pain this brief closes

1. The clock does not tick. `2:47` is paint.
2. Slack and the clock disagree. The ladder can show `ok` while the painted times say 18 minutes.
3. `hasLeaveBy` follows a Halifax-only string. A live port day without fixture keys hides the chip. A leftover string on a sea day would show it.
4. Walk, buffer, and all-aboard are not subtracted. `3:05` is authored. Display `allAboard` `"4:30"` is 16:30, not a parse input.
5. Agents wrote location sentences (`You're near the Citadel`). Kelby forbade that class of copy.
6. There is no last-good. A miss blanks the chip.
7. There is no local escalation when the app is backgrounded on a real port day.

### What this is not

- Brief 14 group dots and party-wide "well past" alerts.
- Offline tiles, MapLibre, routing, GPS, or the app-spec §6.2 map pane. That remainder of A06 is a later maps brief. This brief does not close A06 or product §6.4 maps.
- Device registration, SQLite store, full sync, Windows installer (shared lock; leftover A01).
- Airport / disembark leave-by (product §6.4 allows it; v1 is port days).
- Automatic skin from light / place (app-spec §2.7; Brief 06 **K14** still holds).
- Inbox mirror of leave-by notices (app-spec §11). Leftover **A02**. Named here so it is not a silent drop.
- A third GET of `days`. Brief 10 already lists the row. Brief 12 already forbids `AshoreChannel`. There is no `LeaveByInputsChannel`.

---

## Goals and non-goals

### Goals

1. **A pure leave-by engine** in C++. Same function on Android and Windows. QML computes nothing.
2. **A ship-time clock** that ticks when not look-locked. Offset is `days.ship_time_offset_min` from Brief 10 last-good (**Brief 12 K9**). Accuracy ± 1 s against an injected clock (app-spec §14).
3. **Leave-by from Brief 12 structured inputs.** `all_aboard − (tender ? tender_back_min : 0) − gangway_queue_min − walk_or_taxi − buffer − contingency`. No live routing in this brief.
4. **Slack ladder** `ok` / `warn` / `alert` from computed slack, not from a fixture integer.
5. **`hasLeaveBy` from live day kind.** Port days only, and only when a usable `all_aboard` / `allAboardHhmm` exists.
6. **Last-good snapshot on disk.** Fail, timeout, or forever-offline does not blank the chip or the page.
7. **Fixture miss.** Halifax fixture display fields remain the last fallback. Do not rewrite `escape_day6.json` copy. Do not parse display `allAboard` `"4:30"` as 04:30.
8. **Structured formatters** for location, slack, travel meta, and the subtraction column. Agents do not author those sentences.
9. **Local notifications on the phone**, time only, and only when ship-today equals the input date. Windows raises none.
10. **Subtraction behind `?`.** App-spec §6.2 arithmetic column, not prose.
11. **Gate coverage.** Every seam: expected, edge, error. Client gate stays separate. Tests first.

### Non-goals

- Offline map tiles, a tile server, MapLibre, GraphHopper / OSRM / Valhalla, live walk time, live GPS, geocoding. App-spec §6.2 map acceptance stays on the later maps brief.
- Closing A06 or product §6.4 in full.
- Group member dots, live party positions, "alert the rest of the party" (**Brief 14**).
- A second Network stack, a third `days` GET, Network in QML, a literal `:8091` / `100.102.12.105` / `PocketBase` in client source.
- Store, sync queue, device registration, FCM, Windows installer.
- A new PocketBase collection. No `queue_min`. No second `all_aboard`.
- Airport / gate-close / hotel-checkout departures.
- Automatic skin from sun / aboard-vs-ashore.
- Agents filling `locationTitle`, `locationMeta`, or `slackLine` per port.
- Desktop toast, tray icon, or alarm on Windows.
- Inbox mirror (A02).
- Alarms gated on Brief 10 `liveDate` / `TP_LIVE_DATE`. That field is the pager home, not the alarm clock.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **Offline map tiles and a routing SDK are out of this brief.** They are not a later PR inside Brief 13. The shipped location card and bar stay. Do not add a gray-grid pane. This brief does **not** close A06 or product §6.4 maps. Name a later maps brief on `D:\projects\tripplanner\docs\channel-pr-tracker.md` (hold row under item 6). Leave app-spec §6.2 map acceptance on that brief. | App-spec §17 Q4 still needs tile-pack size per port. Product §14.4 wants self-hosted tiles. Sailing is 2026-09-26. Brief 06 **K15** already deferred tiles. Tracker item 6 must not flip to `done` when 13 lands. |
| **K2** | **Thin reader + pure engine, over the repository.** Domain in `D:\projects\tripplanner\client\src\leaveby\`. `LeaveByViewModel` holds `ITripRepository *` and nothing else. It does not hold a channel, a transport, or a cache pointer, and it performs no I/O. Inputs come from `repository->visibleDay()` (the full `days` row) plus the walk pack. The ViewModel formats and ticks. QML binds. | App-spec §13. Brief 06 **K7**. TDD 01 **I4**: rules are pure, I/O sits at the edge. A ViewModel that reaches a channel cannot be tested without one. |
| **K3** | **Asynchronous transport, one channel, no request of its own.** This brief issues no HTTP. It reads the day row the day-identity descriptor already fetched over the **asynchronous** seam `IAssetTransport`. Do not cite `QNetworkArtworkTransport`; TDD 01 Phase 3 step 3.2 deletes its nested `QEventLoop` at `D:\projects\tripplanner\client\src\artwork\QNetworkArtworkTransport.cpp:42–44`. **A channel call never blocks a visible screen.** The cache paints first. The network repaints later. No second Network stack. No Network in QML. No `LeaveByInputsChannel`. | Shared lock plus TDD 01 **I2**. A ticking countdown that stalls for a round trip is the worst possible place for a blocking call. |
| **K4** | **No store, no sync, no device registration. The snapshot file is an interim store.** Last-good is a per-date JSON file in the **caption last-good shape** (a small JSON object), not `ArtworkCache::write` (bytes + sha256 + pending queue). **`leaveby/{date}.json` is a stopgap.** TDD 01 Phase 3 step 3.5 folds it, `days/last-good.json` (**Brief 10 K26**), and `occasions/last-good.json` (**Brief 11 K16**) into `LocalStoreRepository`. Keep every read and write behind the repository so that step swaps the implementation and the ViewModel does not change. | Shared lock. Three ad-hoc stores with three shapes is the debt Phase 3 pays off. Naming it now stops a fourth. |
| **K5** | **No new collection. Consume Brief 12 names only.** Engine reads `days.all_aboard`, `days.gangway_open` (display only; do not subtract), `days.tender`, `days.tender_back_min`, `days.gangway_queue_min`, `days.arrival`. Do not add `queue_min`, `allAboardAt`, or a second all-aboard. Walk / taxi / agent live in the walk pack, not as competing Brief 12 columns. | **Brief 12 K10**. Live walk is GPS (later maps brief). Curated walk is pack data. That honors Brief 12’s “must not” table without editing it. |
| **K6** | **`hasLeaveBy` is `(kind == "port")` AND a usable canonical all-aboard exists** (`days.all_aboard` or fixture `allAboardHhmm`, both `HH:MM`). It is not `!leaveBy().isEmpty()`. Sea, embark, disembark, drive, rest hide the chip. Display `allAboard` `"4:30"` does not count. | Product §6.4 is port-day first. Fixture Sydney is `port` with no keys until Brief 12 seeds `16:30`. |
| **K7** | **Ship time is UTC plus `ship_time_offset_min`, and a missing offset is a loud blocking state.** Device zone is never the clock. Label the ship clock `ship time`. Device local is a Micro line at the foot, never in the giant numeral. Brief 10 PR 1 persists the field; Brief 12 **K13** seeds one value per day. **On a port day that is not embarkation, an absent `ship_time_offset_min`, or a `0` that the offset table does not confirm, blocks the engine.** `hasLeaveBy` is false, the page paints a named unavailable state, and the traveler reads that the ship clock is unknown. Never fall back to `0`, never fall back to UTC, and never fall back to the device zone. | Product §10.2. A silent `0` computes the whole ladder against UTC and reports it with full confidence. The reference trip advances about six hours eastbound, so on the far side of the crossing a silent default is wrong by hours in the direction that misses the ship. TDD 01 gap C13 rates this **critical**, and product-spec §6.4 calls it the disaster case. A visible "clock unknown" costs a traveler one glance; a silent default costs a sailing. |
| **K8** | **The ViewModel owns a 1 s `QTimer` when not look-locked.** Tests inject the `TimeDomain` clock seam. QML has no timer and no `Date()`. `--look-lock` does not start the timer (**K29**). A timer that reads a pure clock is not I/O; a timer that starts a request is (**K2**). | App-spec §14 ± 1 s. |
| **K9** | **Formula (minutes from ship midnight, same calendar day):** `leave_by = all_aboard − (tender ? tender_back_min : 0) − gangway_queue_min − walk_or_taxi − buffer − contingency`. `slack = leave_by − now_ship` only when `slackLive`. Do not subtract `gangway_open`. | **Brief 12 K10**. `tender_back_min` applies only when `tender` is true. `gangway_queue_min` is the gangway / security line. |
| **K10** | **Ladder stays 30 / 0 when `slackLive`.** `slack >= 30` → `ok`. `0 <= slack < 30` → `warn`. `slack < 0` → `alert`. When `slackLive` is false, `ladder` is `ok`, `slackLine` is empty, `slackMinutes` is 0, and `borderColor` / `borderState` follow `ladder`, **not** `slackMinutes`. Do not feed 0 into today’s `borderColor()` path (`LeaveByViewModel.cpp:227–236`). | App-spec §6.2. A paged future port or August Halifax must not paint warn. |
| **K11** | **Walk and taxi minutes are curated per port in the pack, not routed, and not `days` columns. An unknown port suppresses the chip; it never resolves to zero walk.** JSON source: `D:\projects\tripplanner\data\leaveby_walk\packs\`. Phone load is a **qrc of that JSON**, parsed once at `create()` (**K31 note in the walk-pack section**). The ViewModel looks up the day's `port_name` and fills `LeaveByInputs`. `computeLeaveBy` does not open a file and does not `require()` JS. **Unknown or empty port: `hasLeaveBy` is false, the Today chip is hidden, and the page names the missing pack entry.** Do not compute a leave-by from buffer alone. Last-good stores the resolved minutes after the first successful lookup. | The APK cannot `require()` `leaveby_walk_pack.js` and cannot see `D:\projects\tripplanner\data\` at runtime. Brief 12 forbids live walk on `days`. Zero walk minutes is not a conservative default: it tells a traveler to leave at the all-aboard time, from a town, on foot. A hidden chip sends them to the printed schedule. A wrong chip sends them to the pier late. |
| **K12** | **Personal buffer is device-local `QSettings`, default 15.** It is not a field on the shared `days` row. Contingency is a pack constant per mode (`walk` 0, `taxi` 5). | Four travelers may disagree. |
| **K13** | **Mode is device-local.** Default `walk`. Alert raises **Take a taxi** as the primary control; that tap sets mode `taxi` and recomputes. It does not call a cab. | Product §6.4 mode-aware, without a routing SDK. |
| **K14** | **Last-good never blanks, and stale inputs are visible.** Paint order, first hit: (1) engine over the repository's day row + Brief 12 fields + pack walk, (2) last-good snapshot for **that date**, (3) engine over fixture `allAboardHhmm` + pack walk, (4) fixture **display** `leaveBy` / `clockLabel` only when no `allAboardHhmm` exists, (5) empty. **On step (2), the sync-state chip of `D:\projects\tripplanner\docs\app-spec.md` §5.2 paints `Offline` or `Sync failed`.** A leave-by computed from a stale all-aboard must never look live. An in-flight refresh does not clear (1) or (2). A sea day does not inherit Halifax last-good. `--look-lock` uses **K29**, not this order. | Brief 09 **K26**. Step (3) must not parse display `allAboard`. A countdown is the one number a traveler acts on without re-reading, so its provenance must be on screen. |
| **K15** | **Agents do not author location or slack sentences.** Formatters in the engine emit the bound strings from structured fields. Fixture `locationTitle` / `locationMeta` / `slackLine` / `travelMeta` are miss-path only. | Locked product rule. |
| **K16** | **Formatter table (v1).** Giant `leaveBy` / painted `allAboard`: 12-hour unpadded, no AM/PM (`3:57`), to match Jill. `travelMeta`: `{walk} min walk + buffer` or `{taxi} min taxi + buffer`. `locationTitle`: empty when no last-known place. `locationMeta`: `{walk} min walk · {taxi} min taxi`. `slackLine` (live only): `Plenty of time` / `Leave soon` / `Take a taxi`. `positionLabel`: `No fix` until the maps brief. `clockLine`: `{hh:mm} ship time`. `deviceClockLine` (new): device local, Micro. | 12-hour matches look-lock. App-spec wireframe 14:35 is 24-hour; do not flip without Kelby. Product clock law is §10.2. |
| **K17** | **`journeyProgress` in this brief is time, not GPS.** If `!slackLive` or `arrivalMin < 0` or `leaveByMin <= arrivalMin`, `journeyProgress = 0`. Else `clamp((now − arrival) / (leave_by − arrival), 0, 1)`. | Missing `arrival` must not divide by a junk span. Spatial bar waits for the maps brief. |
| **K18** | **Local notifications are Android only and carry time only.** App-spec §11 wins over the product §6.4 table for lock-screen text. Windows is a no-op. Never a place, person, port, Citadel, Halifax, traveler, agent, or “the ship”. Reschedule only when `slackLive`. Cancel when `hasLeaveBy` is false or `!slackLive`. | App-spec §11 and §3.3. |
| **K19** | **Windows still runs the engine and paints the page.** It does not schedule alarms, does not read GPS, and does not show a desktop toast. | "Read-only party view" is a display, not a dead page. |
| **K20** | **Group rows stay fixture pass-through.** `GroupRowModel` does not change. Brief 14 owns dots. | Tracker: 13 then 14. |
| **K21** | **Demo offset stays for `--page leaveby` without `--look-lock`.** `setDemoOffsetMinutes` / `setDemoState` shift slack after compute. They do not write last-good and do not schedule notifications. | Brief 06 Leave-by item 6. |
| **K22** | **First engine paint of Halifax is `3:57` when walk 18 and buffer 15 stand** (`16:30 − 18 − 15`, tender false, queue 0). Update every `3:05` pin in **that same PR**. Do not tune walk so the formula reprints `3:05`. `--look-lock` keeps fixture `3:05` via **K29**. | Display `4:30` is 16:30. Honest subtraction is the product. |
| **K23** | **Test first.** Every new behavior starts as a failing test. Every seam has expected, edge, and error cases. | `D:\projects\tripplanner\CLAUDE.md`. |
| **K24** | **Read the day row through `ITripRepository`. Do not GET `days` again.** Required fields: `kind`, `date`, `port_name`, `ship_time_offset_min`, `all_aboard`, `arrival`, `gangway_open`, `tender`, `tender_back_min`, `gangway_queue_min` (**Brief 12 K9**). The repository chooses live rows, last-good rows, or fixture rows and reports which; the ViewModel does not branch on the source. PR 4 is `LeaveByCache` only. | One list of `days` is enough, and one seam is enough. TDD 01 Phase 3 step 3.1 already owns the interface. |
| **K25** | **Port agent is a pack field, shown in `alert` on the page.** The standby card stays. The number is data. It never enters a notice. | Product §6.4 shows the number on the screen. App-spec §11 keeps it off the lock screen. |
| **K26** | **Four time-only notice bodies (locked).** 120: `Start back in 2 hours.` 30: `Start back in 30 minutes.` (verbatim §11). At leave-by: `Start back. Leave-by {h12}.` Past: `Behind. Leave-by was {h12}.` `{h12}` is `formatShip12(leaveByMin)`. No “well past” party ping. Inbox mirror is A02, not this brief. | `"You are behind."` carries no time. §11 is the winner. Tests fail `Citadel`, `Halifax`, and traveler names in title or body. |
| **K27** | **Chrome pin becomes a cap of 40 in PR 5, not 64.** App-spec Leave-by target ~8 stays a later chrome cut. Group block is the bulk and stays fixture (Brief 14). Today chip words stay in the Today pin. New binds join the CHROME allow list before QML paints them. | App-spec §2.8 / §2.9. 40 is the screen law. ~8 needs the group block gone. |
| **K28** | **`tender_back_min` is subtracted only when `days.tender` is true.** Default seed is `tender=false`, minutes 0 (**Brief 12 K13**). Do not guess which Escape calls tender. | Wrong tender is a false alert or a missed ship. |
| **K29** | **`--look-lock` freezes the painted clock and the giant numeral.** Do not start `QTimer`. Bind fixture `clockLabel` / `leaveBy` / `slackMinutes`. Idle `TP_URL` look-lock captures use the same freeze. `--page leaveby` without `--look-lock` may tick and may show `3:57`. | Today `--look-lock` only freezes skin (`main.cpp:36`). A ticking capture drifts. Pins at `3:05` hold on the look-lock path. |
| **K30** | **`slackLive` and alarms use ship-today, not Brief 10 `liveDate`.** `slackLive = ((nowUtc + offset).date() == inputs.date)`. Brief 10 `liveDate` / `TP_LIVE_DATE` / fixture `2026-09-28` is the pager home only. Visible == live is not enough. Do not schedule in August, under look-lock, or when `TP_LIVE_DATE` is unset and the machine date is not the input date. | Fixture live day is Halifax every August desktop. PR 6 must not fire `Behind. Leave-by was …` now. |

---

## Proposed design

### High-level architecture

```mermaid
flowchart TB
  subgraph server [SERVER-2019 :8091]
    Days["days + Brief 12 fields"]
    Pack[leaveby_walk pack]
  end

  subgraph phone [Qt client]
    D10[AssetChannel day-identity descriptor]
    Repo[ITripRepository]
    PackC[LeaveByWalkPack qrc asset]
    Cache[LeaveByCache interim store]
    Clock[TimeDomain]
    Eng[LeaveByEngine pure]
    VM[LeaveByViewModel]
    Note[IPlatformServices alarms]
    QML[LeaveByScreen.qml / Today cue]
  end

  Pack -->|sync --write| PackC
  D10 -->|one GET days, asynchronous| Days
  D10 --> Repo
  Repo -->|kind date offset all_aboard tender queue| VM
  PackC -->|VM lookup port_name| VM
  VM --> Eng
  Clock --> Eng
  Eng --> Cache
  Cache -->|last-good snapshot| VM
  Eng --> VM
  VM --> QML
  VM -->|Android and slackLive only| Note
```

QML still computes nothing. There is no `LeaveByInputsChannel`. The engine reads no network.

### What a leave-by subject is

A leave-by subject is one `days` row on a **port** day. Key is the ISO date (`days:YYYY-MM-DD`). Artwork remains stop-keyed.

```mermaid
sequenceDiagram
  participant Tick as QTimer 1s
  participant VM as LeaveByViewModel
  participant Eng as LeaveByEngine
  participant Cache as LeaveByCache
  participant N as LeaveByNotifier
  participant QML as QML binds

  Tick->>VM: tick(nowUtc) if not lookLock
  VM->>Eng: compute(inputs, nowUtc)
  Eng-->>VM: snapshot slackLive leaveByText
  alt snapshot.hasLeaveBy
    VM->>Cache: write if inputsHash changed
    alt snapshot.slackLive
      VM->>N: reschedule if triggers moved
    else
      VM->>N: cancel
    end
  else miss
    VM->>Cache: read date
    Cache-->>VM: last-good or empty
  end
  VM->>QML: properties
```

### Pure engine

New files, no `QObject`, no QML, no Network:

- `D:\projects\tripplanner\client\src\leaveby\LeaveByEngine.h`
- `D:\projects\tripplanner\client\src\leaveby\LeaveByEngine.cpp`
- `D:\projects\tripplanner\client\src\leaveby\LeaveByWalkPack.h` / `LeaveByWalkPack.cpp` (qrc loader; ViewModel lookup)

**Time lives in `TimeDomain`, the Plane 4 module of TDD 01 §6.4.** It owns ship-time offset
resolution, `HH:MM` parsing, 12-hour formatting, the `DeviceClock` model, and offset propagation.
This brief **declares none of them**. There is no `LeaveByFormat.h`, no `LeaveByClock.h`, and no
`SystemLeaveByClock.h`. `parseShipHhmm` and `formatShip12` are `TimeDomain` functions, and Brief 12
calls the same two (**Brief 12 K22**). Tests inject `TimeDomain`'s clock seam.

```cpp
struct LeaveByInputs {
    QString dayKind;          // "port" | "sea" | ...
    QDate date;
    int shipTimeOffsetMin{0};
    bool offsetKnown{false};  // K7. False blocks the engine on a port day.
    bool packHit{false};      // K11. False blocks the engine and hides the chip.
    int allAboardMin{-1};     // from days.all_aboard / fixture allAboardHhmm
    int arrivalMin{-1};       // days.arrival; journeyProgress only
    bool tender{false};
    int tenderBackMin{0};     // used only when tender
    int gangwayQueueMin{0};   // days.gangway_queue_min
    int walkMin{0};           // pack
    int taxiMin{0};           // pack
    int bufferMin{15};
    int contingencyMin{0};
    QString mode;             // "walk" | "taxi"
    QString placeName;        // empty in this brief
    QString portAgent;        // pack; page only
};

struct SubtractionRow {
    QString label;            // "all aboard" | "tender" | "queue" | "walk" | "taxi" | "buffer" | "leave by"
    int minutes{0};
    QString text;
};

struct LeaveBySnapshot {
    bool hasLeaveBy{false};
    bool slackLive{false};    // K30
    QString unavailableReason;// K7 / K11. Empty when hasLeaveBy is true.
    QString alarmState;       // K18 / PR 6: "on" | "off-no-permission" | "not-scheduled"
    int leaveByMin{-1};
    int slackMin{0};
    QString ladder;           // ok | warn | alert
    QString leaveByText;
    QString allAboardText;
    QString travelMeta;
    QString locationTitle;
    QString locationMeta;
    QString slackLine;
    QString clockLabel;
    QString shipTimeLabel;
    QString positionLabel;
    QString deviceClockLine;
    QString primaryAction;    // "Start back" | "Take a taxi"
    QString portAgent;
    double journeyProgress{0};
    QVector<SubtractionRow> rows;
    QString inputsHash;
};

LeaveBySnapshot computeLeaveBy(const LeaveByInputs &in, const QDateTime &nowUtc);
QString ladderOf(int slackMin);

// From TimeDomain (Plane 4). Declared there, not here.
// int     TimeDomain::parseShipHhmm(const QString &text);  // canonical HH:MM only
// QString TimeDomain::formatShip12(int minutes);           // 957 -> "3:57"
```

`TimeDomain::parseShipHhmm` rules (this brief pins them, it does not define them):

| Input | Result |
|---|---|
| `"16:30"` | 990 |
| `"08:00"` | 480 |
| `"4:30"` | **−1** (unpadded, no meridian; display string) |
| `"4:30 PM"` | **−1** (not canonical) |
| `"allAboard"` fixture `"4:30"` | **−1** |
| fixture `allAboardHhmm` `"16:30"` | 990 |

One parser serves both briefs. Do not grow a second parser that accepts 12-hour paint, and do not
copy the rule into `client/src/leaveby/`.

Rules for `computeLeaveBy`:

1. If `dayKind != "port"` → `hasLeaveBy = false`, `slackLive = false`. Display strings empty except clock lines so `--page leaveby` can still open.
2. If `allAboardMin < 0` → `hasLeaveBy = false`, `slackLive = false`. Invalid snapshot. Last-good stands.
2a. **If the day is a port day that is not embarkation and `offsetKnown` is false** → `hasLeaveBy = false`, `slackLive = false`, `unavailableReason = "ship clock unknown"` (**K7**). The page paints that reason. No clock line claims a ship time. No notice schedules.
2b. **If the pack has no entry for `port_name`** → `hasLeaveBy = false`, `slackLive = false`, `unavailableReason = "walk time unknown"` (**K11**). Do not compute from buffer alone.
3. Travel = `(mode == "taxi" ? taxiMin : walkMin) + bufferMin + contingencyMin + (tender ? tenderBackMin : 0) + gangwayQueueMin`. Do not add `gangway_open`.
4. `leaveByMin = allAboardMin - travel`. If `leaveByMin < 0` → invalid snapshot (`hasLeaveBy = false`). Not a signed clock. Last-good stands. Pin this.
5. `shipDate = (nowUtc.addSecs(offset * 60)).date()`. `slackLive = (shipDate == in.date)`. If `slackLive`, `slackMin = leaveByMin − nowShipMin` and ladder follows **K10**. If not, still emit `leaveByText`, set `slackLive = false`, `ladder = "ok"`, `slackLine` empty, `slackMin = 0`. The engine does not take a visible/live pair. Ship-today is the only gate.
6. `primaryAction` is `Take a taxi` when `slackLive && ladder == "alert"`, else `Start back`.
7. `journeyProgress`: if `!slackLive` or `arrivalMin < 0` or `leaveByMin <= arrivalMin`, `0`. Else `clamp((nowShipMin − arrivalMin) / (leaveByMin − arrivalMin), 0, 1)`.

Honest Halifax (Brief 12 seed `16:30`, pack walk 18, buffer 15, `tender` false, queue 0): `990 − 18 − 15 = 957` → **`3:57`**.

### Ship clock

`LeaveByViewModel` reads the clock through `TimeDomain`; tests inject that seam. There is no
brief-local clock class.

If `SkinController::lookLock()` (**K29**): do not start `QTimer`. `clockLine` is fixture `clockLabel` + `shipTimeLabel`. `leaveBy` is fixture `leaveBy` (`3:05`). Demo offset is ignored.

Otherwise: `QTimer` interval 1000 ms. On tick:

```
snapshot = computeLeaveBy(inputs, TimeDomain::nowUtc())
```

Tests advance a fake clock by 1 s, 29 min, 30 min, across midnight UTC, and across an offset change. Emit `clockLineChanged` at most once per minute unless slack crossed a ladder boundary.

Device local: injected `nowDeviceLocal()`, Micro, `deviceClockLine`. Join CHROME.

### `hasLeaveBy` and the Today chip

Replace `LeaveByViewModel.cpp:108–111`. QML at `TodayScreen.qml:72` does not change.

| Visible day | Canonical all-aboard | hasLeaveBy |
|---|---|---|
| Halifax `port`, `allAboardHhmm` / last-good `16:30`, offset known, pack hit | yes | true |
| Halifax look-lock, fixture display only | freeze **K29** | true (fixture `3:05`) |
| Sydney `port`, no `all_aboard`, no `allAboardHhmm` | no | false |
| Sydney `port`, Brief 12 seeded `16:30` | yes | true |
| Any port day, `ship_time_offset_min` unknown (**K7**) | n/a | false, page says `ship clock unknown` |
| Any port day, no pack entry for `port_name` (**K11**) | n/a | false, page says `walk time unknown` |
| 27 Sep `sea` | n/a | false |
| Embark / disembark | even if a time exists | false |

`tst_leave_by_view_model.cpp` pins that name `3:05` move to `3:57` in PR 3 (same PR). Look-lock / idle fixture-display tests keep `3:05`.

### Last-good cache

`D:\projects\tripplanner\client\src\leaveby\LeaveByCache.h` copies the **caption** last-good file shape (`CaptionChannel` persist/load of a small JSON object), not `ArtworkCache::write`.

- Root injected; production `AppDataLocation/leaveby`.
- One JSON file per date: `{yyyy-MM-dd}.json`. **Interim store** (**K4**): TDD 01 Phase 3 step 3.5 folds it into `LocalStoreRepository`.
- Body: snapshot + inputs + `engine_version` (start 1).
- Write only when `hasLeaveBy` is true.
- Read never throws; I/O fail is a miss.
- Do not store group rows, demo offset, or notification ids.

Paint order is **K14**. Tests: write → new ViewModel, Brief 10 down → same numeral. Write Halifax → select sea day → chip hidden. Corrupt JSON → next miss, not a crash.

### No inputs channel

Deleted from the plan. `ITripRepository` answers with the full `days` row (**Brief 12 K9**). If that
row loses a field, Brief 13 is blocked on the pass-through, not on a new GET. Adding a request here
would be the fourth `days` fetch and the fifth hand-written channel.

### Walk pack

`D:\projects\tripplanner\data\leaveby_walk\packs\2026.08.1.json`

```json
{
  "pack_version": "2026.08.1",
  "contingency": { "walk": 0, "taxi": 5 },
  "default_buffer_min": 15,
  "by_port": {
    "Halifax": { "country": "Canada", "walk_min": 18, "taxi_min": 8, "port_agent": "" },
    "Sydney NS": { "country": "Canada", "walk_min": 20, "taxi_min": 10, "port_agent": "" }
  }
}
```

- One object per `DAY_DEFS` port (`reference-trip-data.js:40–58`).
- JS twin `D:\projects\tripplanner\pb\pb_hooks\leaveby_walk_pack.js`.
- Sync `D:\projects\tripplanner\tools\sync-leaveby-walk.mjs` via `tools\sync-pack-twin.mjs`.
- No sentences. A non-number `walk_min` / `taxi_min` fails the sync test.
- **Phone load (K11): the qrc, not a generated source file.** `tools\sync-leaveby-walk.mjs --write` copies the pack JSON to `D:\projects\tripplanner\client\assets\leaveby\2026.08.1.json`, and `client/CMakeLists.txt` names it as a resource. `LeaveByWalkPack` parses `qrc:/qt/qml/TripPlanner/assets/leaveby/2026.08.1.json` once at `create()`.
  - **No generated `.cpp` lands in `client\src\leaveby\`.** TDD 01 Phase 0 step 0.5 forbids generated code in a source directory, and its test enforces that. This brief takes its own qrc alternative rather than fight that step. The collision is named in TDD 01 §8, Phase 0.
  - Tests read the same qrc, so no test touches the filesystem.
  - The phone does **not** `require()` `leaveby_walk_pack.js` and does **not** read `D:\projects\tripplanner\data\` at runtime.
  - Gate: the twin hash and the qrc asset hash both match the JSON. Drift fails `verify.ps1`.
- **ViewModel lookup:** `LeaveByWalkPack::lookup(portName)` → `{hit, walkMin, taxiMin, portAgent, contingencyWalk, contingencyTaxi}`. The day's `port_name` is the key (`Halifax`, `Sydney NS`). Unknown or empty → `hit == false` (**K11**). `computeLeaveBy` only sees integers and `packHit` already on `LeaveByInputs`.
- Unknown port: `hasLeaveBy` is **false** even when all-aboard exists. The chip hides and the page names the missing entry. Pin that, and pin that no leave-by time is painted from buffer alone.

PR 1 lands the JSON, the JS twin, and the qrc asset. PR 2 confirms keys after Brief 12. Neither writes `days` columns.

### Formatters and the `?` sheet

New ViewModel properties (QML binds; CHROME list): `subtractionRows`, `primaryAction`, `deviceClockLine`, `portAgent`.

`LeaveByScreen.qml` gains a `?` column, primary `LeaveBy.primaryAction`, foot Micro `deviceClockLine`, hide empty `locationTitle`. No new QML literals.

PR 5 sets the Leave-by chrome cap to ≤ 40. App-spec ~8 is a later cut after Brief 14 removes the group block.

### Notifications

`D:\projects\tripplanner\client\src\leaveby\LeaveByNotifier.h`

| Trigger | Title and body |
|---|---|
| Slack crosses 120 downward | `Start back in 2 hours.` |
| Slack crosses 30 | `Start back in 30 minutes.` |
| Slack crosses 0 from above | `Start back. Leave-by 3:57.` (live `h12`) |
| Slack first becomes `< 0` | `Behind. Leave-by was 3:57.` (live `h12`) |

App-spec §11 wins. Product §6.4 “Leave now for the ship.” / “Take a taxi.” / port agent stay off the lock screen. Taxi and agent stay on the **page** in `alert` (**K13**, **K25**).

Scheduling:

- **Gate:** `snapshot.slackLive` (**K30**). Not `visible == fixture.liveDate`. Not `TP_LIVE_DATE`.
- Android backend: name the exact API in the build brief after a spike. Qt 6.8 has **no** `QAndroidNotification` type. The notification surface is `IPlatformServices` (TDD 01 §6.4), which owns operating-system alarms and permission state.
- **A denied or revoked notification permission is a painted state, not a log line.** `alarmState` becomes `off-no-permission`, and the Leave-by page shows that alarms are off. A traveler who believes an alarm will fire, and gets none, is worse off than one who never expected it. Pin: permission denied → `alarmState == "off-no-permission"`, zero schedule calls, page still paints the countdown, and the state is visible in the same frame.
- `alarmState` is `not-scheduled` under look-lock, under demo, on Windows, and whenever `slackLive` is false. It is `on` only after the platform confirms a scheduled alarm.
- Convert remaining future triggers to UTC with the same offset. Do not burst past triggers on launch.
- Do **not** fire a catch-up “behind” notice because the app opened in the afternoon in August.
- `--look-lock`: no schedule.
- Demo offset: no schedule (**K21**).
- Windows: every method is a no-op. Test pins zero schedule calls.
- Persist `{date, fired: ["120","30","0","neg"]}` next to the snapshot.

Inbox mirror: **non-goal**, leftover A02. App-spec §11 still requires it later. This brief does not implement it and does not claim the rule is waived.

### Group rows and map

No change. Fixture rows stay. Location card stays. `positionLabel` becomes `No fix` when the engine paints; fixture `GPS` remains miss-path / look-lock. The later maps brief replaces this card and owns the §6.2 map acceptance.

### Demo and look-lock

| Launch | Clock | Numeral | Demo offset | Notices |
|---|---|---|---|---|
| `--look-lock --page leaveby` | fixture `2:47`, no timer | fixture `3:05` | ignored | none |
| `--page leaveby` (no look-lock) | ticks | engine `3:57` once `allAboardHhmm` exists | applied after compute | none unless `slackLive` |
| Tests without `--look-lock` | injected clock | **PR 3 updates pins to `3:57`** | as today | none in PR 3 |

---

## API / interface changes

### `LeaveByViewModel` (before → after)

| Property | Before | After |
|---|---|---|
| `leaveBy` | fixture string | snapshot `leaveByText`, or fixture under **K29** |
| `hasLeaveBy` | `!leaveBy().isEmpty()` | **K6** |
| `leaveByMeta` | `"All aboard %1 · %2"` | same shape from snapshot (`h12` of `all_aboard`) |
| `clockLine` | fixture concat | ticking ship clock, or fixture under **K29** |
| `slackMinutes` | fixture − demo | engine slack − demo when `slackLive`; **0 when `!slackLive`**. `borderState` / `borderColor` read `snapshot.ladder` (`ok` when not live), never `slackMinutes == 0` |
| `locationTitle` / `Meta` / `slackLine` | fixture sentences | formatters; fixture miss |
| `journeyProgress` | fixture 0.62 | **K17** |
| `positionLabel` | fixture `GPS` | `No fix` when live |
| `deviceClockLine` | — | new |
| `primaryAction` | — | new |
| `portAgent` | — | new |
| `subtractionRows` | — | new model |
| `unavailableReason` | — | new (**K7**, **K11**) |
| `alarmState` | — | new (PR 6) |
| `syncChip` | — | new; from `ITripRepository::syncState()` (**K14**) |
| `groupRows` | fixture | unchanged |

Signals: keep `fixtureChanged` for day page. Add `clockLineChanged` (minute). Do not tick `fixtureChanged` every second.

`create()` wires `ITripRepository`, `TimeDomain`, the cache root, and `LeaveByWalkPack` (qrc). It
constructs no HTTP type, opens no socket, and does not `require()` JS.

### Brief 10 contract this brief reads

The full `days` row through `ITripRepository::visibleDay()`. **Brief 12 K9** is the list:

| Field | Use |
|---|---|
| `date` | snapshot key; `slackLive` compare |
| `kind` | `hasLeaveBy` |
| `port_name` | pack lookup |
| `ship_time_offset_min` | ship clock. Unknown on a port day blocks the engine (**K7**). |
| `all_aboard` | `departure_time` |
| `arrival` | `journeyProgress` only |
| `gangway_open` | do not subtract |
| `tender` | whether to subtract `tender_back_min` |
| `tender_back_min` | formula if tender |
| `gangway_queue_min` | formula |
| `id` / `scope` | unused here |

If the repository drops a key, this brief cannot land PR 3/4. That is a Brief 10 or Brief 12 defect,
not a reason to add a GET.

### Brief 12 contract this brief reads

Exactly the locked table in Brief 12 “Brief 13 contract”. Client fixture keys: `allAboardHhmm` / `gangwayOpen`. Display `allAboard` `"4:30"` is not an input.

### CMake / gate

- New sources under `client\src\leaveby\` in `TripPlannerCore`. **No generated file lands there** (**K11**); the pack ships as a qrc asset under `client\assets\leaveby\`.
- New tests: `tst_leave_by_engine`, `tst_leave_by_walk_pack`, `tst_leave_by_cache`, `tst_leave_by_notifier`. **No** `tst_leave_by_inputs_channel`. Every ViewModel test drives a fake `ITripRepository`.
- `verify-ui.ps1`: fail Network in `leaveby\`. Fail `:8091` everywhere. Require the qrc asset in `client\CMakeLists.txt`. Fail a generated `.cpp` under `client\src\`.
- `verify.ps1`: add the pack twin hash and the qrc asset hash plus the pack tests. Collection count unchanged (PR 2 adds no columns).

---

## Data model changes

### No Brief 13 migration on `days`

Brief 12 PR that adds `013_day_ashore_window.js` owns `arrival`, `gangway_open`, `all_aboard`, `tender`, `tender_out_min`, `tender_back_min`, `gangway_queue_min`. This brief does not add `queue_min`, `walk_min`, `taxi_min`, or `port_agent` on `days`.

### Pack (PR 2)

Walk / taxi / agent live in `data\leaveby_walk\packs\`. Seed of Brief 12 times stays in Brief 12. This pack is keyed by `port_name` (`Halifax`, `Sydney NS`, …).

### Access

No new collection. No access-contract row. Buffer and mode stay on the device. Pack numbers are trip-shared itinerary defaults, not personal.

---

## Alternatives considered

### A1. Ship MapLibre + offline tiles + offline routing in this brief

| | |
|---|---|
| **Claim** | Product §6.4 and A06 require live travel time, offline maps, GPS. |
| **Cost** | Tile-pack size is still open (app-spec §17 Q4). Departure is 2026-09-26. |
| **Verdict** | **Out of this brief (K1).** Not a close of A06. Later maps brief owns §6.2 map acceptance. |

### A2. New `leaveby_runs` collection and a server worker

| | |
|---|---|
| **Claim** | Artwork/caption shape. |
| **Cost** | Leave-by depends on *now* and a personal buffer. Also store/sync. |
| **Verdict** | **Reject (K5).** |

### A3. Keep `hasLeaveBy` as non-empty `leaveBy` text

| | |
|---|---|
| **Claim** | Zero test churn. |
| **Cost** | Seeded ports hide. Sea days can show leftover strings. |
| **Verdict** | **Reject (K6).** |

### A4. Parse display `allAboard` `"4:30"` as 04:30 or as PM

| | |
|---|---|
| **Claim** | PR 3 can merge without Brief 12 `allAboardHhmm`. |
| **Cost** | 270 − 33 = 03:57 AM, or a huge negative slack in the afternoon. |
| **Verdict** | **Reject.** `parseShipHhmm("4:30") == -1`. Input is `allAboardHhmm` / `days.all_aboard`. |

### A5. 24-hour display to match app-spec §6.2 wireframe

| | |
|---|---|
| **Claim** | Spec shows 14:35. |
| **Cost** | Look-lock and Jill pin 12-hour. |
| **Verdict** | **Keep 12-hour unpadded (K16).** Cite product §10.2. Revisit only if Kelby wants 24-hour. |

### A6. `LeaveByInputsChannel` as a fallback GET

| | |
|---|---|
| **Claim** | Brief 10 might strip unknown keys. |
| **Cost** | Third poll of `days`. Brief 12 **K1** / **K8** / **K9** forbid it. |
| **Verdict** | **Reject (K3, K24).** Block on Brief 10 pass-through. |

---

## Security and privacy considerations

| Concern | Severity | Mitigation |
|---|---|---|
| Notification names a place or person | **High** | **K18** / **K26**. Tests fail `Citadel`, `Halifax`, traveler names. |
| Port agent on the lock screen | Medium | Page only, never the notice. |
| Buffer or mode leaked via `days` | Medium | `QSettings`. Pack defaults are trip-shared. |
| Last-good snapshot on disk | Low | Itinerary timing. No GPS in this brief. |
| August desktop fires “behind” | **High** | **K30**. Ship-today gate. No catch-up fire. |
| Windows toast | Low | **K19**. Notifier no-op. |

Threat model: the engine may read day timing and curated walk minutes; the lock screen may read four time-only phrases; nobody else may.

---

## Observability

| Signal | Where |
|---|---|
| Pack drift | `sync-leaveby-walk.mjs` in `D:\projects\tripplanner\tools\verify.ps1`; twin hash and qrc asset hash |
| Engine | Formula, ladder, `slackLive`, `TimeDomain::parseShipHhmm("4:30") == -1`, Halifax `3:57` |
| Blocked states | `unavailableReason` `ship clock unknown` (**K7**) and `walk time unknown` (**K11**), each painted |
| Cache | Write/read/corrupt/version-mismatch |
| Clock | Injected `TimeDomain` clock ± 1 s; look-lock starts no timer |
| Notifier | Fake scheduler; Windows no-op; ship-today gate; no place in body; `alarmState` on permission denial |
| Chrome | `tst_hero_chrome.cpp` cap **K27** |
| Client log | Date, slack, ladder, `slackLive`. No names. Do not reuse `ArtworkPipelineLog`. |

Latency: microseconds plus a 1 s timer. Storage: < 2 KB per port day.

Battery: no GPS. One timer while the process is alive. App-spec §14 12% / 8 h is a later device measurement.

---

## Rollout plan

### Stage 1 — pure engine and walk pack (PR 1)

Engine, formatters over `TimeDomain`, injected clock, parse pins. Pack JSON, JS twin, and the qrc asset. The ViewModel still paints the fixture. Lookup unit tests pin `Halifax` → 18 and unknown → `hit == false`.

### Stage 2 — pack bind after Brief 12 columns (PR 2)

No migration. Confirm Brief 12 `013_day_ashore_window.js` is in tree. Pack keys match `port_name`.

### Stage 3 — ViewModel + ship clock + `hasLeaveBy` (PR 3)

Wire engine. Read `allAboardHhmm` / last-good `all_aboard`. **Update `3:05` pins to `3:57` in this PR** for non-look-lock tests. **K29** keeps look-lock at `3:05`. No cache. No notices.

### Stage 4 — last-good snapshot (PR 4)

`LeaveByCache` only. No inputs channel.

### Stage 5 — `?` sheet, primary action, chrome cap 40 (PR 5)

### Stage 6 — Android notifier (PR 6)

Ship-today gate. Windows no-op. No August fire.

### Rollback

- `--look-lock` / empty `TP_URL` still paints fixture.
- Delete `AppDataLocation/leaveby`.
- Disable the Android backend; engine still paints.
- No schema to revert.

---

## PR Plan

Each PR is independently reviewable and leaves both gates green. Tests land in the same PR as the code, written first.

### PR 1 — Pure engine, formatters, and walk pack files

- **Title:** Add the leave-by engine and the walk-minutes pack
- **Files:** `D:\projects\tripplanner\client\src\leaveby\LeaveByEngine.h`; `LeaveByEngine.cpp`; `D:\projects\tripplanner\client\src\leaveby\LeaveByWalkPack.h`; `LeaveByWalkPack.cpp`; `D:\projects\tripplanner\client\assets\leaveby\2026.08.1.json` (qrc asset); `D:\projects\tripplanner\client\tests\tst_leave_by_engine.cpp`; `D:\projects\tripplanner\client\tests\tst_leave_by_walk_pack.cpp`; `D:\projects\tripplanner\data\leaveby_walk\packs\2026.08.1.json`; `D:\projects\tripplanner\pb\pb_hooks\leaveby_walk_pack.js`; `D:\projects\tripplanner\tools\sync-leaveby-walk.mjs`; `D:\projects\tripplanner\tests\leaveby\walk_pack.test.js`; `D:\projects\tripplanner\tools\verify.ps1`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tools\verify-ui.ps1`
- **Depends on:** none (injects structs). Uses `TimeDomain` from TDD 01 Plane 4.
- **Changes:** Formula **K9**, `slackLive` **K30**, `TimeDomain::parseShipHhmm("4:30") == -1`, Halifax `16:30` / walk 18 / buffer 15 → `3:57`, negative leave-by invalid, non-port, `journeyProgress` **K17**. Blocked states **K7** and **K11**, each with a painted `unavailableReason`. Twin hash and qrc asset hash gate. `LeaveByWalkPack::lookup("Halifax")` is 18; unknown returns `hit == false` and no minutes. **The pack ships as a qrc asset; no generated `.cpp` lands under `client\src\` (TDD 01 Phase 0 step 0.5).** No time function is declared here (**Brief 12 K22**). **No ViewModel bind. No QML. No schema. No `days` columns. No `require()` of the JS twin.**

### PR 2 — Bind pack after Brief 12 columns

- **Title:** Resolve walk, taxi, and port-agent from the pack
- **Files:** pack + twin if not already in PR 1; seed/docs note that pack keys follow `DAY_DEFS` `port_name`; `D:\projects\tripplanner\tests\leaveby\` lookup tests
- **Depends on:** Brief 12 `013_day_ashore_window.js` in tree. PR 1.
- **Changes:** **Pack only.** No `days` columns. Confirm the qrc asset keys match Brief 12 `port_name`. Unknown port → `hit == false`, chip hidden (**K11**).

### PR 3 — ViewModel, ship clock, `hasLeaveBy`, pin update

- **Title:** Drive Leave-by from the engine and a ship-time clock
- **Files:** `D:\projects\tripplanner\client\src\LeaveByViewModel.h`; `LeaveByViewModel.cpp`; `D:\projects\tripplanner\client\src\theme\SkinController.h` (read `lookLock()` only); `D:\projects\tripplanner\client\tests\tst_leave_by_view_model.cpp`; `D:\projects\tripplanner\client\tests\qml\tst_day_pager.qml`; `D:\projects\tripplanner\client\tests\qml\tst_theme.qml`; `D:\projects\tripplanner\client\tests\tst_hero_chrome.cpp`
- **Depends on:** PR 1. TDD 01 Phase 3 step 3.1 (`ITripRepository`). Reads fixture `allAboardHhmm` (Brief 12 **K12**) or the repository's `all_aboard`. Does not parse display `allAboard`. Does not require PR 2 if tests inject walk 18.
- **Changes:** Replace pass-through getters. `LeaveByViewModel` takes `ITripRepository *` and holds no channel; every test drives a fake repository. `hasLeaveBy` **K6**, plus the blocked states **K7** and **K11** with a painted `unavailableReason`. Timer unless **K29**. The ViewModel calls `LeaveByWalkPack::lookup(port_name)` before `computeLeaveBy`. When `!slackLive`, `ladder`/`borderColor` stay `ok` even if `slackMinutes` is 0. Bind the sync chip on paint order step (2) (**K14**). **Same PR updates `3:05` → `3:57` in non-look-lock tests** (`tst_theme.qml:244`, `tst_day_pager.qml:119`, `tst_leave_by_view_model.cpp` Halifax cases). The look-lock and fixture-display path still expects `3:05`. **No notifications. No cache. No GET.**

### PR 4 — Last-good cache only

- **Title:** Persist last-good leave-by snapshots
- **Files:** `D:\projects\tripplanner\client\src\leaveby\LeaveByCache.h`; `LeaveByCache.cpp`; `D:\projects\tripplanner\client\tests\tst_leave_by_cache.cpp`; `LeaveByViewModel.*`
- **Depends on:** PR 3. Brief 10 + Brief 12 for live fields.
- **Changes:** Caption-shaped JSON **K4** / **K14**, read and written behind the repository so Phase 3 step 3.5 can retire it. Header comment names it an interim store. Pin that a last-good paint raises the sync chip. No `LeaveByInputsChannel`. No new `ArtworkSession` type.

### PR 5 — Subtraction sheet, primary action, chrome cap

- **Title:** Open the leave-by subtraction and cap chrome at 40
- **Files:** `D:\projects\tripplanner\client\qml\screens\LeaveByScreen.qml`; `LeaveByViewModel.*`; `D:\projects\tripplanner\client\tools\word_budget_check.py`; `D:\projects\tripplanner\client\tests\tst_hero_chrome.cpp`; QML tests under `D:\projects\tripplanner\client\tests\qml\`
- **Depends on:** PR 3. May land with or after PR 4.
- **Changes:** `?` column, `primaryAction`, `deviceClockLine`, `unavailableReason`, and the sync chip. Cap ≤ 40. Record ~8 as later (group block). Every new bind joins the CHROME allow list before QML paints it.

### PR 6 — Android local notifications

- **Title:** Schedule time-only leave-by notices on ship-today
- **Files:** `D:\projects\tripplanner\client\src\leaveby\LeaveByNotifier.h`; `LeaveByNotifier.cpp`; the `IPlatformServices` alarm implementation (Android API named after the spike); Windows stub; `D:\projects\tripplanner\client\qml\screens\LeaveByScreen.qml`; `D:\projects\tripplanner\client\tests\tst_leave_by_notifier.cpp`
- **Depends on:** PR 3 and PR 5. May land after PR 4. Uses `IPlatformServices` from TDD 01 Plane 4.
- **Changes:** Four bodies **K26**. Schedule only when `slackLive` (**K30**). No schedule on look-lock, demo, or August wall clock vs `2026-09-28`. Windows no-op. Fail bodies that contain `Citadel`, `Halifax`, or a traveler. **A denied or revoked notification permission paints an `alarms off` state:** `alarmState == "off-no-permission"`, zero schedule calls, the countdown still paints, and the state is visible in the same frame. Pin the denial case, the revoked-after-grant case, and that no code path leaves `alarmState` `on` without a confirmed alarm. Inbox mirror not implemented (A02).

PRs 1 and 2 do not touch QML layout. PR 3 can merge without 2 or 4 when `allAboardHhmm` exists. PR 6
adds one visible state to the page and therefore follows PR 5. Maps is not a PR in this brief.

---

## Open questions

| # | Question | Default if Kelby is silent |
|---|---|---|
| **Q1** | Which Escape calls tender? | **K28.** `tender=false` until Brief 12 or Kelby marks one. |
| **Q2** | Real NCL all-aboard / arrival per port? | Brief 12 is authority. Seed `16:30` until curator edit. |
| **Q3** | Escape `ship_time_offset_min` table? | **A separate derivation owns the table, and Brief 12 K13 seeds it.** Until it lands, a port day with an unknown offset blocks the engine and paints `ship clock unknown` (**K7**). Never seed `0` as a stand-in for UTC on a day whose real offset is unknown. Never use the device zone. |
| **Q4** | Flip the giant numeral to 24-hour? | **No (K16).** Product §10.2. 12-hour unpadded. |
| **Q5** | Disembark / Barcelona flight leave-by in this brief? | **No (K6).** Port days only. |
| **Q6** | Default buffer 15 minutes? | **Yes (K12).** |
| **Q7** | Android exact-alarm API and permission denied? | Spike names the API in the build brief. Permission denied paints `alarms off` (PR 6). Paint the countdown anyway. Do not crash and do not fail silently. |
| **Q8** | Later maps brief number? | Hold row under tracker item 6. Do not reuse 13. Do not mark A06 done. |

Field names are **not** an open question. Brief 12 locked them.

---

## Risks

| Risk | Severity | Mitigation |
|---|---|---|
| Brief 12 misses sailing | **High** | PR 3 needs `allAboardHhmm`. Display `4:30` is not a fallback parse. |
| The repository drops `all_aboard` or the offset | **High** | Block on **Brief 12 K9**. Do not add a GET. |
| `ship_time_offset_min` unknown or a stand-in `0` | **High** | **K7**. The engine blocks and the page paints `ship clock unknown`. Never UTC by default, never the device zone. Brief 12 **K13** seeds the real table; **Q3** tracks it. |
| An unknown port computes a leave-by from buffer alone | **High** | **K11**. `packHit` false hides the chip and names the missing entry. Pin that no time is painted. |
| Alarms are off and the traveler does not know | **High** | PR 6 paints `alarmState`. Permission denied is a visible state, not a log line. |
| A stale all-aboard reads as live | High | **K14**. The sync chip paints beside a last-good snapshot. |
| Look-lock `3:05` fails when the timer ticks | Medium | **K29.** Freeze. Non-look-lock pins move in PR 3. |
| August `liveDate` fires notices | **High** | **K30.** Ship-today only. No catch-up. |
| Sydney tests assume no chip | Medium | Flip when Brief 12 seeds Sydney. |
| OEM kills exact alarms | Medium | Page still paints. Spike names the API. |
| Agents refill location sentences | **High** | **K15.** Empty `locationTitle`. |
| Word cap 40 still over ~8 | Low | **K27.** Group block is Brief 14. |

---

## References

| Path | Why |
|---|---|
| `D:\projects\tripplanner\CLAUDE.md` | TDD, two gates |
| `D:\projects\tripplanner\docs\product-spec.md` §6.4, §10.2, §14.4 | Formula, ship time (not §9.2), maps stack |
| `D:\projects\tripplanner\docs\app-spec.md` §3.3, §6.2, §11, §13, §14, A06 | Screen, Windows, time-only notices, tick |
| `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-132c4b64.md` | Brief 12 locked `days` table and **K9** / **K10** / **K12** |
| `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-d00b31e7.md` | Brief 10 last-good, `liveDate` as pager home (**K8**) |
| `D:\projects\tripplanner\docs\design-brief-06-ui-appearance.md` **K15** | Tiles deferred |
| `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md` | Transport |
| `D:\projects\tripplanner\docs\design-brief-09-hero-captions.md` **K26** | Last-good never blanks |
| `D:\projects\tripplanner\docs\channel-pr-tracker.md` | Item 6; later maps hold |
| `D:\projects\tripplanner\client\src\LeaveByViewModel.cpp` | `hasLeaveBy`, `clockLine`, `effectiveSlack` |
| `D:\projects\tripplanner\client\src\main.cpp:36` | `--look-lock` today |
| `D:\projects\tripplanner\client\qml\screens\LeaveByScreen.qml` | Location card, no map |
| `D:\projects\tripplanner\client\fixtures\escape_day6.json` | Display `4:30` / `3:05` |
| `D:\projects\tripplanner\client\src\artwork\CaptionChannel.h` | Last-good text twin |
| `D:\projects\tripplanner\client\tools\word_budget_check.py` | CHROME allow list |
| `D:\projects\tripplanner\client\tests\tst_hero_chrome.cpp` | 64-word pin |
| `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` | `days` today |

---

## Revision summary

| Rev | Date | Change |
|---|---|---|
| 0 | 2026-08-14 | Initial draft. |
| 1 | 2026-08-14 | Review. Consume Brief 12 names only. Drop `queue_min` and `LeaveByInputsChannel`. PR 2 is pack only. `parseShipHhmm("4:30") == -1`. Halifax engine numeral `3:57`. `--look-lock` freezes clock. `slackLive` is ship-today, not `liveDate`. Time-only notice bodies; inbox mirror named A02. Maps remain a later brief; A06 not closed. Caption-shaped cache. Chrome cap 40; ~8 later. |
| 2 | 2026-08-14 | Phone pack load: generated `LeaveByWalkPack` (or qrc), ViewModel lookup by `port_name`, no JS `require()`, minutes stay off `days`. `journeyProgress = 0` if `arrivalMin < 0` or `leaveByMin <= arrivalMin`. `!slackLive` keeps ladder/`borderColor` `ok` (do not drive warn from `slackMinutes` 0). |
| 3 | 2026-08-14 | TDD 01. Asynchronous transport, no `QNetworkArtworkTransport` citation (**K3**). `LeaveByViewModel` takes `ITripRepository` (**K2**, **K24**). `TimeDomain` owns `parseShipHhmm` and `formatShip12`; `LeaveByFormat` and `LeaveByClock` are deleted from the plan. An unknown ship-time offset on a port day blocks the engine and paints `ship clock unknown` (**K7**, **Q3**). An unknown port hides the chip instead of walking zero minutes (**K11**). The walk pack ships as a qrc asset; no generated `.cpp` under `client\src\` (Phase 0 step 0.5). A denied notification permission paints `alarms off` (PR 6). `leaveby/{date}.json` is an interim store that Phase 3 step 3.5 retires (**K4**). Brief 12's migration is 013. |

---

*End of Design Brief 13.*
