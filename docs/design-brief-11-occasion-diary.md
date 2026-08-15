# Design: Brief 11 — Occasion Diary Channel (fixture item 4)

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 11 — occasion diary channel |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-08-14 |
| **Revised** | 2026-08-14 (review round 2 — K13 = load-GET-paint once; empty list is terminal; `setPrefetchDays`) |
| **Status** | Draft |
| **Depends on** | Briefs 01–05 and 07–09 in tree. Brief 06 fixture client. Brief 06b / 09 live channels. **TDD 01 Phase 3, steps 3.1 to 3.4.** **Brief 10 day identity** (`ITripRepository::visibleDay()` / `days()`). Scratch: `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-d00b31e7.md`. |
| **Immediate use** | Today diary list and `OccasionSheet`. |
| **Generation host** | None. This channel reads seed rows. It does not call a model or ComfyUI. |
| **Numbering** | This brief is **11**. Cross-brief references use the full form, for example **Brief 05 K13** or **Brief 10 K6**. |

This document locks what the occasion diary channel **is**. It is detailed enough that `D:\projects\tripplanner\docs\build-brief-11-occasion-diary.md` can be written largely by transcription.

**Key Decision numbering:** all **K1–K24** below are **Brief 11** decisions.

---

## Overview

Today paints 47 fixture rows from `D:\projects\tripplanner\client\fixtures\escape_day6.json`. Each row has `time`, `name`, `note`, `eyebrow`, `detail`, and `critical`. Only Halifax (`2026-09-28`) is fully authored. Other days repeat thin templates. `TodayViewModel` owns `OccasionModel`. The sheet body is `detail` else `note`.

Server Brief 05 already stores Escape occasions on `:8091`: `label`, `kind`, `start`, `end`, `dress_code`, `exposure`, `activity_level`, `day`, `scope`. Seed expands `defaultOccasionsForDayKind` in `D:\projects\tripplanner\pb\pb_hooks\timeline_lib.js`. Production upsert is `D:\projects\tripplanner\tools\seed-escape-timeline.mjs`.

This brief adds a thin **read descriptor**, not a channel class. The visible day comes from `ITripRepository::visibleDay()`. `AssetChannel` lists that day's `occasions` over the asynchronous transport seam. Last-good cache never blanks the list. Idle (`TP_URL` empty) ignores last-good. The fixture stays the miss path when the visible date matches the fixture page. QML does not change. Agents do not write titles or detail copy.

---

## Background and motivation

### Current state

| Piece | State |
|---|---|
| Today list | `D:\projects\tripplanner\client\qml\screens\TodayScreen.qml` `Repeater` → `DiaryEntry`. Model is `Today.occasions`. |
| Detail sheet | `D:\projects\tripplanner\client\qml\components\OccasionSheet.qml` binds `Today.detailTime`, `Today.detailName`, `Today.detailBody`. |
| ViewModel | `D:\projects\tripplanner\client\src\TodayViewModel.h` `OccasionModel`. `notifyAll()` copies `m_fixture->data().occasions` and resets `selectedOccasion` to `-1`. |
| Detail body | `TodayViewModel::detailBody()` at `D:\projects\tripplanner\client\src\TodayViewModel.cpp:517–523` returns `detail` if set, else `note`. |
| Occasion-card art | `detailHeroSource()` and `maybeEnsureSelectedOccasion()` at `TodayViewModel.cpp:525–568` need `Occasion.id`, `dayId`, raw `start`, and `name`. `ArtworkChannel::occasionSubjectKey` is `occasions:<dayId>/<start>/<label>`. |
| Fixture struct | `D:\projects\tripplanner\client\src\fixture\TripData.h` `Occasion` already has `id`, `start`, `dayId`, and `artworkKey` (lines 38–41). Parser reads them at `TripDataParser.cpp:133–136`. Tests already author them (`tst_today_view_model.cpp:286`). The struct has no `kind` and no `end`. |
| Halifax | Five authored rows (Breakfast, Off the ship, Old Town walk, Back aboard `critical`, Dinner). |
| Other days | Thin templates: "Breakfast" / "Ashore" / "Dinner onboard" or sea "Pool / open deck" / "Dinner onboard". **47 rows** across 17 days. |
| Server schema | `D:\projects\tripplanner\pb\pb_migrations\002_collections.js:95–121` plus `008_timeline_fields.js` `label`. No `note`, `eyebrow`, `detail`, or `critical`. |
| Server seed | Port day = 6 templates (Ashore / tender, Port time / excursion, Lunch ashore, Return to ship, Dinner onboard, Evening entertainment). Sea day = 3. Embark = 2. Disembark = 1. About **75** Escape rows. |
| Access | `occasions` is T1. Members list and view. Editors write. `D:\projects\tripplanner\pb\pb_hooks\collection_rules.js`. |
| Sort | **Brief 05 K13**: start minutes ascending, empty start last, then `label`, then id. `timeline_lib.js` `sortOccasions`. |
| Live channels | Artwork and captions run as descriptors on `AssetChannel` under `D:\projects\tripplanner\client\src\artwork\` after Phase 3 step 3.3, over the asynchronous transport seam and the shared `ArtworkSession`. |
| Artwork occasion GET | `ArtworkChannel::prefetchDayOccasions()` at `ArtworkChannel.cpp:711–740` already `GET /api/collections/occasions/records?filter=day = "<id>"&perPage=50`. That proves the PocketBase 0.39 `day =` filter. It then calls `ensureOccasion` for **postcard art**. That is Brief 08 Stage 4. It is not this diary and it does not persist last-good rows. |
| Caption dirty | `occasions_caption.pb.js` already restamps the hero caption when an occasion write succeeds (**Brief 09 K23–K27**). |
| Brief 10 | `ITripRepository` exposes `visibleDay()` (`id` + `date`), `trip().id`, `days()` (the full calendar), and `visibleSource()`. An idle process never reads the cache file (**Brief 10 K6**). |

### Pain this brief closes

1. **The diary is fixture-only.** A seed edit on `:8091` does not reach the phone.
2. **Halifax is the only thick day.** Other days show two or three template lines that do not match the Brief 05 graph.
3. **Day flip still paints one JSON page.** Brief 10 will change the visible day. The list must follow that day.
4. **Offline must not flash empty.** A failed list must keep the last good rows.

### What this is not

- Day identity (Brief 10). This brief **consumes** `visible()` and `snapshot()`.
- Ashore window (Brief 12), leave-by (Brief 13), group (Brief 14), capture (Brief 15).
- Tabs 16–18.
- Occasion-card artwork (Brief 08 Stage 4).
- Phone edit of occasions. Name a later brief. Do not assign the number here.
- Caption refresh on occasion write. That path already exists.

---

## Goals and non-goals

### Goals

1. **A live list for the visible day.** `GET` `occasions` filtered by `ITripRepository::visibleDay().id`.
2. **A last-good cache** per calendar date. Fail, timeout, or empty live list do not blank painted rows.
3. **A fixture miss path** when idle, when last-good is empty, and when the fixture page date equals the visible date.
4. **A locked map** from seed fields to `Occasion` roles. No new prose. Keep `id`, `dayId`, and raw `start` for Stage 4.
5. **Unchanged QML.** `DiaryEntry` and `OccasionSheet` keep their binds.
6. **One Network stack and one channel.** A descriptor on `AssetChannel` over the asynchronous transport seam. No new channel class and no blocking call.
7. **Gate coverage.** Every seam gets expected, edge, and error cases. Client gate stays separate. Server floor stays 99 / 95. This brief adds no server module.

### Non-goals

- A second Network stack. Network in QML. QML compute.
- Device registration, SQLite store, full sync, Windows installer.
- A `note` or `critical` column. `note` stays `dress_code` and `critical` is derived (**K10**). `eyebrow` and `detail` are the only two new columns (**K9**).
- New collections.
- Client `POST` / `PATCH` / `DELETE` of occasions.
- A worker, a provider, or an occasion bundle export.
- Copy of fixture Halifax prose onto `:8091`.
- Redesign of day identity.
- Occasion-card images.
- Activities inside the sheet.
- Outfit lines on the diary row (product-spec §7.4). Later packing / wardrobe work.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **This channel is read-only.** The client lists `occasions`. It does not create, update, or delete rows. No worker. No enqueue. | Seed already exists. Artwork and caption channels request generation. Occasions do not. |
| **K2** | **Occasions are a descriptor on `AssetChannel`, not a new class.** There is no `OccasionChannel` type. The descriptor names the endpoint, the filter, the mapper, and the cache. `AssetChannel` calls the asynchronous transport seam `IAssetTransport`; that seam returns at once and delivers by signal. **A channel call never blocks a visible screen.** The cache paints first. The network repaints later. No second Network stack. No Network in QML. QML computes nothing. | TDD 01 **I3**: a new subject type is new data, never new code. Four hand-written channels were queued when the architecture stopped them. "The last feature had a class, so this one gets a class" is the copy pattern I3 forbids, and it is why the same 200 lines exist twice today. TDD 01 **I2** forbids the blocking call. |
| **K3** | **No store, no installer, no device registration, no full sync.** | Same cut as **Brief 06b K1**. |
| **K4** | **Last-good never blanks the list, and a 200 with zero items is not a failure.** The two cases are distinct and the code must separate them. (1) **Transport failure** (status 0, non-200, timeout): keep last-good, state `offline` or `failed`, and paint the sync-state chip of `D:\projects\tripplanner\docs\app-spec.md` §5.2. (2) **A 200 with `items: []`**: the server answered, and the answer is "no rows". Replace the cached rows for that date with an empty list, state `empty`, and paint the honest empty day. Stale rows must never survive a successful read. | A curator who deletes a cancelled excursion must see it leave the phone. Treating an empty 200 as a fault paints a deleted occasion forever, and no retry ever clears it. TDD 01 **I5**: a failure must be loud, and a success must not be read as a failure. |
| **K5** | **Fixture JSON remains the miss path through the last PR of this brief.** Fixture rows paint only when `m_fixture->data().date == visibleDate`. A date miss paints empty, not the wrong day (**Brief 10 K14**). | Shared lock. Wrong-day events are a defect. |
| **K6** | **Agents do not author titles or detail copy.** Live `name` is seed `label` else `kind`. Live `note` is `dress_code`. Live `detail` is empty. Do not invent Halifax prose. Do not copy fixture Halifax onto the server. | Product ruling. Brief 05 templates are the live titles. |
| **K7** | **Tests first.** Every new behavior starts as a failing test. Every seam has expected, edge, and error cases. | `D:\projects\tripplanner\CLAUDE.md`. |
| **K8** | **The visible day comes from `ITripRepository`.** The ViewModel reads `visibleDay()` for the date and the day id, `trip()` for the trip id, and `days()` for the prefetch list. It holds no channel pointer of any kind. **There is no date-only `days` lookup.** `filter=date ~ "<iso>"` with no `trip` filter can select another trip's day, and this brief's own risks table already admits that. Delete that fallback. When the repository has no day id, the descriptor performs no request and the diary paints the fixture or the honest empty day. | TDD 01 Phase 3 step 3.1. A filter that can match a second trip's row is a scope defect, not a temporary convenience. The trip id is always available from the same repository, so the fallback buys nothing. |
| **K9** | **One migration, `014_occasion_display_fields.js`, adds `eyebrow` and `detail` to `occasions`.** Both are optional text. The curator fills them on `:8091`. Agents author neither (**K6**). Collection count unchanged. Numbering: Phase 1 step 1.2 holds 012 and Brief 12 holds 013. | The client cannot paint a value the row cannot carry. Without the columns the live path is strictly poorer than the fixture path, and the swap deletes product content. A column the curator owns is not authored copy. |
| **K10** | **Locked field map** (see Proposed design). **No display field is hardcoded.** `critical` is **derived**: true when the occasion is the day's return-to-ship row, that is when its `kind` sits in the locked critical-kind set of the Brief 05 port template, or when its `start` equals the day's `all_aboard` (Brief 12). `eyebrow` and `detail` come from the new **K9** columns; empty means the curator left them empty, never a constant in the mapper. `detailBody` still falls back to `note` (`dress_code`). Map `id`, `dayId`, and raw `start` onto the fields `Occasion` already has. Add only `kind` and `end`. **The live path must not paint less than the fixture path for the same day.** | Halifax's red `Back aboard` row is the one line that stops a traveler missing the ship. A mapper that writes `false` deletes it on the live path and no test catches a constant. Derivation makes the red row follow the seed. Stage 4 already reads `id` / `dayId` / `start` / `name`. A second `id` does not compile. |
| **K11** | **Client sort is Brief 05 K13.** Pure C++ mapper. Do not trust PocketBase order. | Same order as `timeline_lib.sortOccasions`. QML must not sort. |
| **K12** | **Display `time` comes from `start`.** Format zero-padded `HH:MM` to fixture shape `h:mm AM` / `h:mm PM`. Then `clockOf` / `meridiemOf`. Keep raw `start` on the struct. Unparseable `start` yields empty `time` and still stores the raw string. Do not paint `end` in this brief. | List and sheet share one time line. `occasionSubjectKey` needs raw `start`, not `7:30 AM`. |
| **K13** | **Two paints, never a blocking one: cache first, network second.** Configured = `TP_URL` and password both non-empty. **Idle:** do not read last-good; rows empty; one paint (fixture only when dates match, else empty). **Configured:** the repository serves last-good at once and the ViewModel paints it. The request runs behind the repository and returns immediately. When the reply lands, the repository applies **K4** and signals; the ViewModel paints a second time. The first paint never waits on the network. | TDD 01 **I2**: the interface never waits on a network. The old order held the first frame for the whole round trip, which is exactly the nested-event-loop behavior Phase 3 step 3.2 deletes. |
| **K14** | **QML files do not change.** No new bind. No new string literal. | **Brief 06 K7.** Word-budget chrome stays still. |
| **K15** | **Auth is the existing editor login.** `TP_URL`, `TP_ARTWORK_EMAIL`, `TP_ARTWORK_PASSWORD`. Empty URL → idle. Token stays in memory. | **Brief 06b K10 / K17.** T1 list needs a member. The artwork editor is already a member of Scope A. |
| **K16** | **Cache lives under app data `occasions/`, and it is an interim store.** File name `last-good.json` (same name as caption, **new root**, **different shape**). Keys `yyyy-MM-dd`, values `{ day_id, items }` plus top-level `mapper_version`. Remap on every load. Never persist mapped prose as the source. **This file is a stopgap.** TDD 01 Phase 3 step 3.5 folds it, `days/last-good.json` (Brief 10 K26), and `leaveby/{date}.json` (Brief 13 K4) into `LocalStoreRepository`. Keep every read and write behind the repository so that step swaps the implementation and no ViewModel changes. | Caption stores `{ subject_key: "text" }`. Occasion stores raw PocketBase arrays. Three ad-hoc stores with three shapes is the debt Phase 3 pays off; naming it now stops a fourth. |
| **K17** | **Phone edit is out of this brief.** A later brief may add a write surface. That brief must keep this channel read-only until then. | Shared out-of-scope list. |
| **K18** | **`ArtworkChannel::prefetchDayOccasions` is not this diary.** Do not call it from the occasion channel. Do not generate occasion art here. Reuse of that GET as the diary cache is Alternative 5 (rejected). | Brief 08 Stage 4. Different cache, no 60 s diary persist. |
| **K19** | **Do not touch caption hooks.** `occasions_caption.pb.js` already coalesces hero refresh. | **Brief 09 PR 3b**. |
| **K20** | **Channel tests use fake HTTP.** No test opens `:8091`. Production transport is already covered by `tst_artwork_channel` + local `QTcpServer`. | **Brief 06b K11**. |
| **K21** | **Look-lock and idle tests keep the five Halifax fixture rows.** Live seed for Halifax is the six port templates. That swap is expected when the channel is configured and last-good exists. | Honest seed. Do not rewrite `escape_day6.json` to match seed. |
| **K22** | **Selection:** reset to `-1` on visible-day change. On a same-day refresh, keep the row whose `id` still exists. Fixture rows have empty `id`; a live replace of a fixture list resets selection. | `notifyAll()` today always clears selection. A silent poll must not close a live sheet without cause. |
| **K23** | **Prefetch is the repository's job.** The repository already holds the day list from `days()`, so nothing copies a list into a setter. It prefetches the other dates after the visible day resolves, one request per date, cap 17, all asynchronous. The ViewModel queues nothing and starts nothing. | One path, one owner. The first frame waits on no request at all (**K13**), so a prefetch storm cannot reach it. |
| **K24** | **The 60 s refresh lives behind the repository, not in the ViewModel.** The repository owns the timer, re-lists no sooner than every 60 s, applies **K4**, and emits `changed()`. The ViewModel repaints on that signal: `setRows(rows())`, **K22**, `occasionsChanged` / `detailChanged`, `maybeEnsureSelectedOccasion()`. `TodayViewModel` starts no poll timer and issues no request. The 5 s generate timer for artwork and captions is a separate concern and does not move here. | TDD 01 **I4**: business rules and I/O do not live in a projection layer. A ViewModel that owns a network poll cannot be tested without a network, and it re-acquires the poll on every new consumer. |

---

## Proposed design

### High-level architecture

```mermaid
flowchart LR
  subgraph phone [Qt client]
    Repo[ITripRepository]
    Fix[FixtureRepository miss path]
    VM[TodayViewModel]
    Ch[AssetChannel occasion descriptor]
    Map[OccasionMapper]
    Cache[app data occasions/last-good.json interim store]
    QML[DiaryEntry + OccasionSheet]
  end

  subgraph server [SERVER-2019 :8091]
    Occ[occasions T1]
  end

  Repo -->|visibleDay id + date| Ch
  Repo -->|days for prefetch| Ch
  Fix -->|date-matched miss rows| Repo
  Ch -->|auth + GET filter day, asynchronous| Occ
  Ch --> Cache
  Cache --> Map
  Ch --> Map
  Map -->|Occasion rows| Repo
  Repo -->|rows + source tag, on changed| VM
  VM -->|roles + detail getters| QML
```

The client talks only to PocketBase. QML talks to no host. dad2023 is not on this path.

### Sequence — visible day changes

```mermaid
sequenceDiagram
  participant Repo as ITripRepository
  participant VM as TodayViewModel
  participant Ch as AssetChannel occasion descriptor
  participant Disk as last-good.json
  participant PB as PocketBase
  participant QML as DiaryEntry

  Repo->>Ch: visible date and day id
  alt idle not configured
    Note over Ch,Disk: do not read last-good
    Ch-->>Repo: rows empty
    Repo->>VM: changed
    VM->>QML: paint fixture or empty
  else configured
    Ch->>Disk: load key yyyy-MM-dd
    Disk-->>Ch: raw items or miss
    Repo->>VM: changed
    VM->>QML: paint last-good now
    Ch->>PB: GET occasions, returns at once
    PB-->>Ch: reply by signal
    alt status 200
      Ch->>Disk: persist items, empty list included
    else transport failure
      Note over Ch: keep last-good; chip shows offline or failed
    end
    Repo->>VM: changed
    VM->>QML: paint the reply
    Repo->>Ch: prefetch the other dates
  end
```

### Paint algorithm (K13)

`configured` = the descriptor is registered and `TP_URL` and the password are non-empty.

The order is **paint the cache, then request, then paint the reply**. Nothing waits.

`paintDiary()` (ViewModel, called on every `ITripRepository::changed()`):

1. Remember `previousId` when `m_selectedOccasion` has a non-empty `id`.
2. `setRows(repository->occasions())`.
3. Apply **K22**. Emit `occasionsChanged` and `detailChanged`. Call `maybeEnsureSelectedOccasion()`.

`ITripRepository::occasions()` resolves the source once, behind the interface:

1. If configured and the day has cached rows → those rows.
2. Else if the fixture page date equals the visible date → fixture `occasions`.
3. Else empty.

The repository also reports the source (`live`, `lastGood`, `fixture`, `empty`, `none`) so the
sync-state chip can paint (**K4**). The ViewModel never branches on the source itself.

`ensureDay()` (repository, over the descriptor):

1. Clear `lastError`. If the visible date is invalid → state `idle`, rows empty, return.
2. If not configured → state `idle`, **do not read the cache**, rows empty, return.
3. State `checking`. Load the cache for `yyyy-MM-dd` and publish it. Emit `changed()`. Then start the request. Return without waiting.
4. Auth if the token is empty, same `POST /api/collections/users/auth-with-password` as the other descriptors. Status 0 → `offline`. Other fail → `failed`. Do not clear the rows.
5. **No day lookup by date** (**K8**). The repository supplies the day id. An empty day id means no request.
6. `GET /api/collections/occasions/records?filter=day = "<id>"&perPage=50`. Quote with the same `quoteFilter` as captions. This is the same filter `ArtworkChannel::prefetchDayOccasions` already uses (`ArtworkChannel.cpp:711–740`).
7. On reply: status 0 → `offline`, keep rows. Non-200 → `failed`, keep rows. **200 → persist and remap whatever came back, empty list included** (**K4**): non-empty is `ready`, empty is `empty` with the cached rows for that date cleared. Never stay `checking`.

`empty` is a state, not a fault. A later successful list refills the day. The refresh timer runs for
`ready`, `empty`, `offline`, and `failed`.

Idle never opens `last-good.json`. A leftover file from a prior live run cannot reach the diary.

**Refresh** (**K24**): the repository re-lists no sooner than every 60 s while Today is visible,
applies step 7, and emits `changed()`. The ViewModel repaints on that signal and owns no timer.

**Prefetch** (**K23**): the repository walks its own `days()` list, skips the visible date, and
requests each other date asynchronously. Failures skip that date. Nothing runs on the paint stack.

No `POST` of occasions.

### Field map (K10)

Server row → `Occasion`. Mapper owns this table. QML does not.

`Occasion` already has `id`, `start`, `dayId` (`TripData.h:39–41`). Add only `kind` and `end`.

| Destination | Source | Notes |
|---|---|---|
| `id` | item `id` | Already on the struct. Empty on fixture rows that omit it. Selection + Stage 4. Not a QML role. |
| `dayId` | visible day id if non-empty, else item `day` | Already on the struct. `occasionSubjectKey` first segment. |
| `start` | item `start` raw | Already on the struct. Keep `HH:MM`. Do not write the formatted `time` here. |
| `time` | `formatShipTime(start)` | `"07:30"` → `"7:30 AM"`. `"18:30"` → `"6:30 PM"`. `"00:00"` → `"12:00 AM"`. `"12:00"` → `"12:00 PM"`. |
| `clock` | `clockOf(time)` | Existing split on first space. |
| `meridiem` | `meridiemOf(time)` | Existing; lower case (`am` / `pm`). |
| `name` | `label` if non-empty, else `kind` | Same title rule as **Brief 09 K23**. Stage 4 key uses this string. |
| `note` | `dress_code` | May be empty. |
| `detail` | item `detail` (**K9** column) | May be empty. Sheet uses `detailBody` fallback → `note`. Never a constant. |
| `eyebrow` | item `eyebrow` (**K9** column) | May be empty. Never a constant. |
| `critical` | derived (**K10**) | True when `kind` is in `CRITICAL_KINDS`, or when `start` equals the day's `all_aboard` (Brief 12). The red return-to-ship row survives the live swap. |
| `kind` | `kind` | **New field.** C++ only. Not a QML role. |
| `end` | `end` | **New field.** C++ only. Not painted. |
| `artworkKey` | leave empty on live rows | Fixture may still set it. Stage 4 live path uses `id` / `dayId` / `start` / `name`. |

Pin the map in `tst_occasion_mapper.cpp`:

| `id` | `day` | `start` | `label` | `kind` | `dress_code` | `time` | `name` | `note` | `dayId` | raw `start` |
|---|---|---|---|---|---|---|---|---|---|---|
| `o1` | `day-h` | `08:00` | `Ashore / tender` | `transit` | `casual` | `8:00 AM` | `Ashore / tender` | `casual` | `day-h` | `08:00` |
| `o2` | `day-h` | `18:30` | (empty) | `dinner` | `smart casual` | `6:30 PM` | `dinner` | `smart casual` | `day-h` | `18:30` |
| `o3` | `day-h` | (empty) | `Pool / open deck` | `pool` | `casual` | (empty) | `Pool / open deck` | `casual` | `day-h` | (empty) |
| `o4` | `day-h` | `9:00` | `Bad` | `other` | | (empty) | `Bad` | (empty) | `day-h` | `9:00` |
| `o5` | `day-h` | `24:00` | `Bad` | `other` | | (empty) | `Bad` | (empty) | `day-h` | `24:00` |

When the mapper is given an explicit visible day id, that id wins over item `day`. Pin: items say `day-old`, visible id `day-h` → every `dayId == "day-h"`.

`9:00` is unpadded. **Brief 05 K12** rejects it for display. Mapper yields empty `time` and keeps raw `start == "9:00"`.

**Brief 05 K13 sort** pin: three rows `15:00 Return to ship`, empty start `Zeta`, `09:00 Port time / excursion` → order excursion, return, Zeta.

`CRITICAL_KINDS` is a locked set in the mapper, taken from the Brief 05 port template: the
return-to-ship row. It is data, not copy. Pin one live day where the return row maps
`critical == true`, and one sea day where no row is critical.

### New types

#### `OccasionMapper` (pure)

Paths: `D:\projects\tripplanner\client\src\artwork\OccasionMapper.h`, `OccasionMapper.cpp`.

```cpp
struct OccasionDraft {
    QString id;
    QString dayId;
    QString kind;
    QString label;
    QString start; // raw HH:MM
    QString end;
    QString dressCode;
    QString eyebrow;   // K9 column
    QString detail;    // K9 column
    QString allAboard; // the day's all_aboard, for the K10 critical rule
};

QString formatShipTime(const QString &hhmm);
int shipTimeMinutes(const QString &hhmm); // -1 if invalid
QVector<Occasion> mapOccasions(QVector<OccasionDraft> drafts);
QVector<Occasion> mapOccasionItems(const QJsonArray &items,
                                   const QString &visibleDayId);
```

`mapOccasions` sorts with **Brief 05 K13** (**K11**), then fills each `Occasion` with **K10 / K12**. No I/O. No Qt Network. `shipTimeMinutes` accepts only `^\d{2}:\d{2}$` with hour 00–23 and minute 00–59. Same rule as `timeline_lib.parseShipTime`.

Add only `QString kind` and `QString end` to `D:\projects\tripplanner\client\src\fixture\TripData.h` `Occasion`. Do not add a second `id`, `start`, or `dayId`. Parser still leaves omitted JSON fields empty. `OccasionModel` does not add roles for `kind` or `end`.

#### The occasion descriptor

Path: `D:\projects\tripplanner\client\src\artwork\OccasionDescriptor.h`, `OccasionDescriptor.cpp`.
It is a value that `AssetChannel` runs (**K2**). There is no new channel class.

```cpp
const AssetDescriptor kOccasionDescriptor = {
    /* name     */ "occasions",
    /* readOnly */ true,
    /* request  */ occasionsForDay,        // filter=day = "<id>", perPage=50
    /* map      */ &mapOccasionItems,      // pure, K10 / K11 / K12
    /* cache    */ &OccasionCache::instance,// K16, interim store
    /* refresh  */ 60000,                  // K24; the repository owns the timer
};
```

The repository surface the ViewModel sees:

```cpp
// on ITripRepository
QVector<Occasion> occasions() const;      // resolved source, K13
QString occasionState() const;            // idle|checking|ready|empty|offline|failed
QString occasionSource() const;           // live|lastGood|fixture|empty|none
QString lastError() const;
```

`configured()` is a repository property: base URL and password both non-empty.

#### `ArtworkSession`

Register the occasion descriptor beside the artwork and caption descriptors. `configureFromEnvironment()` sets the same `TP_URL` / email / password. Cache root:

`QStandardPaths::AppDataLocation + "/occasions/"`

File name: `last-good.json`.

```json
{
  "mapper_version": 1,
  "2026-09-28": {
    "day_id": "abc",
    "items": [ { "id": "…", "label": "Ashore / tender", "kind": "transit", "start": "08:00", "end": "09:00", "dress_code": "casual", "day": "abc" } ]
  }
}
```

Corrupt JSON or a missing file → empty cache, no crash.

### TodayViewModel wire

`TodayViewModel` holds one non-owning `ITripRepository *` (Brief 10 PR 4 already set it). It holds
no channel pointer and no descriptor. Tests inject a fake repository.

The repository, not the ViewModel, knows the visible date, the visible day id, the trip id, and the
prefetch list. It reads them from its own `visibleDay()`, `trip()`, and `days()` (**K8**).

`notifyAll()`:

1. `paintDiary()`.

That is the whole step list. No push of ids into a channel, no `ensureDay()` call, no
`QTimer::singleShot`, no prefetch flag. The repository ensures, refreshes, and prefetches on its
own schedule and emits `changed()`; `paintDiary()` runs on that signal.

The sync-state chip (**K4**) reads `occasionState()` through the repository, exactly as Brief 10
K5 requires for the day list. One chip serves both.

Do not add a second banner.

Idle Halifax still has **5** fixture rows. Configured last-good Halifax has **6** seed rows. Tests that pin `rowCount() == 5` stay on the idle path, including a leftover cache file under a temp root.

### Brief 10 seam (consumed, not designed)

| `ITripRepository` call | Use |
|---|---|
| `visibleSource()` | Whether a configured day list is present. |
| `visibleDay().date` | Cache key and **K5** date match. |
| `visibleDay().id` | `filter=day = "<id>"`. |
| `trip().id` | Trip scope for the prefetch walk. |
| `days()` | The prefetch list (**K23**). |

Brief 10 lands before this brief in the TDD 01 order, so the repository always exists. Without a
day id the descriptor issues no request (**K8**); the diary paints the fixture or the honest empty
day. There is no date-only lookup and no second trip's rows.

### What the traveler sees

| Mode | Halifax list |
|---|---|
| Look-lock, `TP_URL` empty | 5 fixture rows. Back aboard is red. `DON'T MISS THE BOAT`. Garden Cafe detail. Leftover cache is ignored. |
| Configured, cache miss, network down | Same 5 fixture rows (dates match). |
| Configured, last-good present | 6 seed rows. Titles from Brief 05 templates. Note is dress code. **The return-to-ship row is still red** (**K10**). Chip shows the stale state. |
| Configured, first fetch succeeds | Same 6 seed rows, red return row kept. Fixture Halifax copy leaves the screen. |
| Configured, the curator deleted every row | Honest empty day, state `empty` (**K4**). Not six stale rows forever. |
| Visible date ≠ fixture page, no last-good | Empty list. Never Halifax rows on another day. |

This swap is intended. The fixture Halifax prose is look-lock copy. It is not the product graph.

---

## API / interface changes

### HTTP (client → PocketBase)

Reuse the artwork editor session.

| Call | Path | When |
|---|---|---|
| Auth | `POST /api/collections/users/auth-with-password` | Token empty |
| List | `GET /api/collections/occasions/records?filter=day = "<id>"&perPage=50` | Every `ensureDay` with a day id |
| Prefetch list | same occasions filter per day id from `days()` | After the visible day resolves |

**There is no day lookup by date** (**K8**). The repository already holds the day id, and a
`date ~ "<iso>"` filter with no `trip` clause can select another trip's day.

No create. No expand of `activities`. No `:8091` literal in client source.

Filter quoting copies `CaptionChannel` `quoteFilter` (escape `\` and `"`). Pin an injection case: `dayId` that contains `"` must not break the filter into a second clause.

The `day =` filter is already live in `ArtworkChannel.cpp:711–740`. Risk of `day.id =` is low.

### C++ surface

| File | Change |
|---|---|
| `D:\projects\tripplanner\client\src\artwork\OccasionMapper.h` | New. Pure. |
| `D:\projects\tripplanner\client\src\artwork\OccasionMapper.cpp` | New. |
| `D:\projects\tripplanner\client\src\artwork\OccasionDescriptor.h` | New. A descriptor value, not a class (**K2**). |
| `D:\projects\tripplanner\client\src\artwork\OccasionDescriptor.cpp` | New. |
| `D:\projects\tripplanner\client\src\artwork\ArtworkSession.h` | Register the occasion descriptor. |
| `D:\projects\tripplanner\client\src\artwork\ArtworkSession.cpp` | Env + cache root. No new channel type. |
| `D:\projects\tripplanner\client\src\fixture\DayTripRepository.cpp` | Serve `occasions()`, own the refresh timer and the prefetch walk (**K23**, **K24**). |
| `D:\projects\tripplanner\client\src\fixture\TripData.h` | Add `Occasion.kind` and `Occasion.end` only. |
| `D:\projects\tripplanner\client\src\TodayViewModel.h` | `paintDiary`. No channel setter. |
| `D:\projects\tripplanner\client\src\TodayViewModel.cpp` | **K13** / **K22** paint only. No timer, no request. |
| `D:\projects\tripplanner\client\CMakeLists.txt` | Compile the new `.cpp` into `TripPlannerCore`. No new `find_package`. |
| `D:\projects\tripplanner\client\tests\CMakeLists.txt` | `tst_occasion_mapper`, `tst_occasion_descriptor`, `tst_occasion_repository`. Fake include dir. No `Qt6::Network` on those binaries. |
| `D:\projects\tripplanner\client\tools\verify-ui.ps1` | Comment only if needed. New tests use fake HTTP. Still fail `:8091` / `PocketBase` / `https://` under `src/artwork/`. |

QML: no file change.

### Env

| Name | Role |
|---|---|
| `TP_URL` | PocketBase base. Empty → idle. |
| `TP_ARTWORK_EMAIL` | Default `artwork-client@tripplanner.local` if empty (same as session). |
| `TP_ARTWORK_PASSWORD` | Required for configured. Empty → idle. |

The client never reads `TP_ADMIN_*`.

---

## Data model changes

One migration, `014_occasion_display_fields.js` (**K9**). It adds two optional text fields to
`occasions`: `eyebrow` and `detail`. Nothing else moves.

`occasions` stays T1. `PARENT_OF.occasions → day` stays. Collection count stays. Migration count
+1. Numbering: TDD 01 Phase 1 step 1.2 holds 012 and Brief 12 holds 013, so this brief takes 014.

The curator fills the two fields on `:8091`. The seed writes them empty. Agents author neither
(**K6**). The client reads them and never substitutes a constant (**K10**).

Client: add `kind` and `end` on `Occasion`. The cache on the device is not a schema, and it is an
interim store (**K16**). Wipe is safe: the miss path returns.

---

## Alternatives considered

### 1. Full occasion sync into SQLite

A local replica of `occasions` for the trip. Offline edits. Conflict rules.

**Defer, do not reject.** Last-good JSON is enough for a read list of ~75 small rows today. TDD 01 Phase 3 step 3.5 builds `LocalStoreRepository`, and this cache retires there (**K16**). `ITripRepository` is the seam that makes the swap cheap.

### 2. Author Halifax prose on the server

Would keep the Garden Cafe sheet after the live swap.

**Reject the authoring, keep the columns.** **K9** adds `eyebrow` and `detail` as curator-owned
columns, and **K10** derives `critical`. Agents write no sentence into either. The rejected part is
an agent typing Halifax prose onto `:8091`; the accepted part is a column the curator can fill.
The mapper never substitutes a constant for a value the product needs.

### 3. Export an occasions bundle (caption-manifest twin)

A QRC `occasions_manifest.json` so look-lock matches seed without `TP_URL`.

**Reject as a new artifact.** The fixture already is the miss path (**K5**). A second authored bundle would drift from both seed and fixture. If Kelby later wants seed-shaped look-lock, a later brief can export from `:8091`. Not this slice.

### 4. Let QML fetch or sort

**Reject.** **Brief 06 K7.** Network stays in C++. Sort stays in the mapper.

### 5. Reuse `ArtworkChannel::prefetchDayOccasions` as the diary GET

That function already lists `day = "<id>"` and walks each row (`ArtworkChannel.cpp:711–740`). A second channel will GET the visible day twice.

**Reject.** That path queues occasion **art** (`ensureOccasion`). It has no last-good diary persist, no 60 s refresh, no mapper, and no idle-ignore rule. Sharing it would couple Stage 4 generate to the diary list. Keep two callers of the same proven filter. Dedup of the double GET is later, same stance as **Brief 10 K22**.

---

## Security and privacy

| Topic | Handling |
|---|---|
| Auth | Editor login. Token in process memory only. |
| Access | T1 member list. Scope A itinerary. Not wardrobe. |
| Write | Client cannot write occasions. A stolen token can still list what a member may list. |
| Cache | Itinerary titles and dress codes on device. Acceptable for Scope A. Do not put cache under a world-readable path beyond `AppDataLocation`. |
| Push | No occasion text in notifications. Existing product law. |
| Filter injection | `quoteFilter` on day id. Test a `"` in the id. |
| Production URL | Never hardcode `:8091` or `100.102.12.105`. |
| Superuser | Break-glass for seed. Not a second access model. Channel uses the artwork editor user. |

Threat: an offline cache file is world-readable on a shared desktop. Severity low. Mitigation: same as caption `last-good.json`. No extra encryption in this brief.

---

## Observability

Reuse `ArtworkPipelineLog`. One line per visible ensure:

```
occasion-list <state> <yyyy-MM-dd> <count> <source>
```

`source` is `live`, `cache`, `fixture`, or `idle`. `qInfo` mirrors the line, same as `today-hero`.

No new metric backend. No alert. Failures stay in `lastError()` for tests.

Latency: every transport call is asynchronous. The cache paints first and the reply repaints
(**K13**), so no frame waits for the network. Tailnet target for the visible GET: < 500 ms for
< 5 KB, measured off the paint path.

Storage: one JSON file, ~30–50 KB for 17 days.

---

## Rollout plan

1. Land PRs 1–4. Gates green. `TP_URL` empty in look-lock.
2. Desktop with `TP_URL` set: Halifax swaps to six seed rows after first success. Other days thicken to the Brief 05 graph.
3. Kill switch: unset `TP_URL`. Next launch is idle. **K13** does not read last-good. Fixture Halifax returns.

Rollback: unset `TP_URL`. Tests use temp `setCacheRoot`. No feature flag beyond `TP_URL`.

---

## Risks

| Risk | Severity | Mitigation |
|---|---|---|
| Halifax look-lock fails if a live cache leaks into idle | High | **K13**: idle does not read last-good. Pin leftover-cache + empty URL. |
| A transport failure blanks the diary | High | **K4** case 1. Pin status 0 and 500 with last-good kept and the chip visible. |
| A curator deletes every row and the phone paints it forever | **High** | **K4** case 2. A 200 with `items: []` clears that date and paints the honest empty day. Pin both cases in the same suite so neither collapses into the other. |
| The live swap drops the red return-to-ship row | **High** | **K10**. `critical` is derived, never `false`. Pin a live port day whose return row is red. |
| The live swap drops the eyebrow and the detail sheet | Medium | **K9** columns. Curator fills them. Pin that the mapper copies the column and writes no constant. |
| Brief 10 slips | Low | Brief 10 lands first in the TDD 01 order. Without a day id the descriptor issues no request (**K8**). |
| Blocking call freezes the first frame | High | **K13**. Asynchronous transport. Pin that a read returns before the fake transport replies. |
| `day =` filter rejected | Low | Already live in `ArtworkChannel.cpp:711–740`. |
| Prefetch storms 17 GETs on the first paint stack | Low | **K23**. The repository prefetches after the visible day resolves, and no request blocks a frame. |
| The refresh updates the cache but QML stays stale | High | **K24**. The repository emits `changed()`; `paintDiary()` runs on that signal. |
| `notifyAll` reset closes the open sheet on poll | Medium | **K22**. |
| Pagination default 30 drops a row | Low | `perPage=50`. Escape max per day is 6 templates. |

---

## Test plan (tests first)

### Seam 1 — Mapper (`tst_occasion_mapper.cpp`)

| Case | Kind | Expect |
|---|---|---|
| Port template six-row map | expected | Names, times, `id`, `dayId`, raw `start` match the K10 pin table |
| Visible day id overrides item `day` | expected | `dayId` is the visible id |
| Empty label → kind | expected | `name == "dinner"` |
| Unpadded `9:00` | edge | empty `time`, raw `start` kept |
| `24:00` | error | empty `time`, raw `start` kept |
| Brief 05 K13 sort | expected | start, then empty last, then label, then id |
| Overlap excursion + lunch | expected | both kept, start order |
| Empty drafts | edge | empty vector |
| Return-to-ship row on a port day | expected | `critical == true` from the derived rule (**K10**) |
| Return row whose `start` equals the day's `all_aboard` | expected | `critical == true` |
| Sea-day rows | expected | no row is `critical` |
| `eyebrow` / `detail` present on the item | expected | copied verbatim; the mapper writes no constant |
| `eyebrow` / `detail` absent | edge | empty, and the sheet falls back to `note` |
| `formatShipTime("00:00")` / `"12:00"` / `"18:30"` | expected | `12:00 AM` / `12:00 PM` / `6:30 PM` |

### Seam 2 — Descriptor and repository (`tst_occasion_descriptor.cpp`, fake transport)

| Case | Kind | Expect |
|---|---|---|
| Empty URL | expected | `idle`, rows empty, **no file read**, no GET |
| Invalid date | edge | `idle`, no GET |
| A read returns before the fake transport replies | expected | non-blocking (**K13**) |
| Auth 0 | error | `offline`, last-good kept, chip visible |
| Auth 401 | error | `failed`, last-good kept, chip visible |
| Day id set, list 200 with 6 items | expected | `checking` then `ready`, rows mapped with `id`/`dayId`/`start`, file written |
| List 200 with `items: []` and last-good | **expected** | rows for that date cleared, state `empty`, file rewritten (**K4** case 2) |
| List 200 with `items: []` and no last-good | edge | rows empty, state `empty`, not `checking` |
| List 500 with last-good | error | rows kept, state `failed` (**K4** case 1) |
| List status 0 | error | rows kept, state `offline` |
| Empty day id | edge | **no request at all**; no `days` lookup exists (**K8**) |
| Filter quotes `"` in id | edge | filter contains escaped quotes |
| Prefetch writes other dates, does not change visible rows | expected | visible count stable |
| Refresh before 60 s | expected | no second list |
| Refresh after the interval | expected | second list, then `changed()` |

### Seam 3 — ViewModel (`tst_today_view_model.cpp`)

| Case | Kind | Expect |
|---|---|---|
Every case drives a fake `ITripRepository`. No case builds a descriptor, a transport, or a file.

| Case | Kind | Expect |
|---|---|---|
| Source `fixture` | expected | Halifax `rowCount() == 5`, Garden Cafe in `detailBody` |
| State `idle` | expected | same 5 rows |
| Source `lastGood`, 6 seed rows | expected | `rowCount() == 6`, first name `Ashore / tender`, `detailBody == "casual"`, `start == "08:00"`, chip visible |
| Live then transport down | expected | still 6 last-good, not fixture 5, chip visible |
| Source `empty` after a 200 with no items | expected | `rowCount() == 0`, no stale rows, chip silent |
| Day change to sea fixture, no cache | expected | sea fixture rows (2), not Halifax 5 |
| Visible date ≠ fixture date, no last-good | error | `rowCount() == 0` |
| Selection keep by id on same-day refresh | expected | index follows id |
| Selection reset on date change | expected | `-1` |
| `TP_URL` empty with a leftover cache file | error | still fixture 5 (idle ignores cache) |
| `changed()` from the repository | expected | model row count follows the new list |
| `notifyAll` | expected | starts no timer and issues no request on the fake repository |

Do not put `:8091` in these files. The migration of **K9** adds one server test file for
`014_occasion_display_fields.js`; name it in the explicit list in `D:\projects\tripplanner\tools\verify.ps1`.

---

## Open questions

None that block the build brief. Two notes for Kelby, not blockers:

1. **Live Halifax keeps the red return row and loses the authored sentences.** `critical` is derived, so the red row survives (**K10**). The Garden Cafe and Old Town walk sentences come back only when the curator fills the **K9** `eyebrow` and `detail` columns on `:8091`. Agents fill neither (**K6**).
2. **Phone edit brief number** is unassigned. This channel stays GET-only until that brief.

---

## PR Plan

Each PR is independently reviewable. Tests land in the same PR as the code, written first. Both
gates stay green. PR 1 adds one server migration (**K9**), so the server gate runs.

### PR 1 — Pure occasion mapper and the two display columns

- **Title:** Add OccasionMapper, ship-time format, and the occasion display columns
- **Files:** `D:\projects\tripplanner\pb\pb_migrations\014_occasion_display_fields.js`; `D:\projects\tripplanner\tests\occasions\display_fields.test.js`; `D:\projects\tripplanner\tools\verify.ps1`; `D:\projects\tripplanner\client\src\artwork\OccasionMapper.h`; `D:\projects\tripplanner\client\src\artwork\OccasionMapper.cpp`; `D:\projects\tripplanner\client\src\fixture\TripData.h`; `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`; `D:\projects\tripplanner\client\tests\tst_occasion_mapper.cpp`
- **Depends on:** none. Migration number 014; Phase 1 step 1.2 holds 012 and Brief 12 holds 013.
- **Changes:** **K9** adds optional `eyebrow` and `detail` to `occasions`; the curator fills them and the seed writes them empty. **K10–K12** map and Brief 05 K13 sort. `critical` is derived from `CRITICAL_KINDS` or the day's `all_aboard`; the mapper writes no constant into `critical`, `eyebrow`, or `detail`. Add `Occasion.kind` and `Occasion.end` only. Keep existing `id` / `start` / `dayId`. No HTTP. No `TodayViewModel` paint change. Seam 1 cases, including the red return row. Name the new server test in `verify.ps1`.

### PR 2 — Occasion descriptor and repository hookup

- **Title:** Add the occasion descriptor on AssetChannel
- **Files:** `D:\projects\tripplanner\client\src\artwork\OccasionDescriptor.h`; `D:\projects\tripplanner\client\src\artwork\OccasionDescriptor.cpp`; `D:\projects\tripplanner\client\src\artwork\ArtworkSession.h`; `D:\projects\tripplanner\client\src\artwork\ArtworkSession.cpp`; `D:\projects\tripplanner\client\src\fixture\DayTripRepository.h`; `D:\projects\tripplanner\client\src\fixture\DayTripRepository.cpp`; `D:\projects\tripplanner\client\tests\tst_occasion_descriptor.cpp`; `D:\projects\tripplanner\client\tests\CMakeLists.txt`; `D:\projects\tripplanner\client\CMakeLists.txt`
- **Depends on:** PR 1. Brief 10 PR 2 (`ITripRepository`, `AssetChannel`, the asynchronous transport).
- **Changes:** **No new channel class** (**K2**). A descriptor value plus the repository's `occasions()`, `occasionState()`, and `occasionSource()`. **K13** cache-first, request-second, never blocking. **K4** separates a transport failure from a 200 with zero items. **K8**: no day lookup by date, and no request without a day id. Today still paints the fixture. Seam 2 cases with the fake transport. No `Qt6::Network` on the new test binary. No `:8091` literal.

### PR 3 — Today paints from the repository

- **Title:** Bind the Today diary to ITripRepository
- **Files:** `D:\projects\tripplanner\client\src\TodayViewModel.h`; `D:\projects\tripplanner\client\src\TodayViewModel.cpp`; `D:\projects\tripplanner\client\tests\tst_today_view_model.cpp`
- **Depends on:** PR 2. Brief 10 PR 4 already set the repository on `TodayViewModel`.
- **Changes:** `paintDiary()` on `changed()`. No channel setter, no `ensureDay()` call, no timer, no request. **K5** date-matched miss. **K13**, **K21**, **K22**. QML unchanged apart from the shared sync chip. Pins: fixture-source Halifax 5 + Garden Cafe; leftover cache + empty URL still 5; date mismatch → 0 rows; `lastGood` 6 + `Ashore / tender` + raw `start` + a red return row; source `empty` → 0 rows.

### PR 4 — Prefetch other days and 60 s refresh

- **Title:** Prefetch trip occasions and refresh the visible day
- **Files:** `D:\projects\tripplanner\client\src\fixture\DayTripRepository.cpp`; `D:\projects\tripplanner\client\tests\tst_occasion_repository.cpp`; `D:\projects\tripplanner\client\tests\tst_today_view_model.cpp`
- **Depends on:** PR 3
- **Changes:** The repository owns the prefetch walk (**K23**) and the 60 s refresh (**K24**). `TodayViewModel` gains no timer and no request; it repaints on `changed()`. Pipeline log `occasion-list`. Pin: a refresh changes the model row count through the signal. Day-flip test: a sea date with prefetched cache paints seed sea rows with no new GET on the flip stack.

PRs 1–3 are useful alone. PR 4 still leaves the fixture miss path in place.

---

## References

- `D:\projects\tripplanner\docs\design-brief-09-hero-captions.md` — header table and channel last-good shape
- `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md` — transport, env, no second Network stack
- `D:\projects\tripplanner\docs\design-brief-05-trip-day-occasion.md` — seed templates, **Brief 05 K12 / K13**
- `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-d00b31e7.md` — Brief 10 `visible()` / `snapshot()` / **Brief 10 K6**
- `D:\projects\tripplanner\docs\channel-pr-tracker.md` — fixture item 4, depend on Brief 10
- `D:\projects\tripplanner\docs\access-control-contract.md` — `occasions` T1
- `D:\projects\tripplanner\client\src\TodayViewModel.h` — `OccasionModel`
- `D:\projects\tripplanner\client\src\TodayViewModel.cpp:517–568` — `detailBody`, `detailHeroSource`, `maybeEnsureSelectedOccasion`
- `D:\projects\tripplanner\client\src\fixture\TripData.h` — `Occasion.id` / `start` / `dayId`
- `D:\projects\tripplanner\client\qml\components\OccasionSheet.qml`
- `D:\projects\tripplanner\client\qml\components\DiaryEntry.qml`
- `D:\projects\tripplanner\client\src\artwork\CaptionChannel.h` — sibling to copy
- `D:\projects\tripplanner\client\src\artwork\ArtworkChannel.cpp:711–740` — proven `day =` filter
- `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` — occasions fields
- `D:\projects\tripplanner\pb\pb_migrations\008_timeline_fields.js` — `label`
- `D:\projects\tripplanner\pb\pb_hooks\timeline_lib.js` — templates and sort
- `D:\projects\tripplanner\tools\seed-escape-timeline.mjs` — production upsert
- `D:\projects\tripplanner\client\fixtures\escape_day6.json` — 47 miss-path rows

---

*End of Design Brief 11.*
