# Channel PR tracker

**Project:** TripPlanner
**Owner:** Kelby (`kelbyvp@gmail.com`)
**Date:** 2026-08-14
**Purpose:** One row per phone fixture item. Tracks the design brief, later build brief, and each PR. Build briefs are not written in this pass.

Designs landed in `D:\projects\tripplanner\docs\` on 2026-08-14 after the design loop.

**Revised 2026-08-14** for `D:\projects\tripplanner\docs\tdd-01-architecture.md`: the build order,
the shared locks, the descriptor model, and the migration numbers all follow that document.

Status words used here:

| Status | Meaning |
|---|---|
| `done` | Live channel or bundle already on `master` |
| `hold` | Keep as miss path. No new brief. |
| `design-reviewed` | Reviewer reported 0 open issues |
| `build-brief-later` | Design locked. Build brief not started |
| `no-pr` | No PR exists yet |

---

## Already shipped

| Item | Channel | Design | Build brief | PRs | Status |
|---|---|---|---|---|---|
| 1 | Hero image | `D:\projects\tripplanner\docs\design-brief-08-artwork.md`, `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md` | `D:\projects\tripplanner\docs\build-brief-08-artwork.md`, `D:\projects\tripplanner\docs\build-brief-06b-artwork-channel.md` | GitHub PR 11 | `done` |
| 2 | Hero caption | `D:\projects\tripplanner\docs\design-brief-09-hero-captions.md` | none (design PRs landed as GitHub PR 12) | GitHub PR 12 | `done` |

These two still read fixture `portTitle` / `date`. Brief 10 removes that.

---

## Hold (no brief this pass)

| Item | Channel | Why |
|---|---|---|
| 9 | Artwork bundle | Miss path after Brief 06b. Keep until live art covers the trip. |
| 10 | Caption bundle | Miss path after Brief 09. Keep until live captions cover the trip. |
| 11 | Kind plates | Empty-hero fallback. Keep. |

---

## Remaining items (this design pass)

Items 3–8 and 12–14 are `design-reviewed`. Build briefs stay later.

| Item | Channel | Brief | Design path | Scratch design | Build brief path | Status |
|---|---|---|---|---|---|---|
| 3 | Day identity | 10 | `D:\projects\tripplanner\docs\design-brief-10-day-identity.md` | `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-d00b31e7.md` | `D:\projects\tripplanner\docs\build-brief-10-day-identity.md` | `build-brief-later` |
| 4 | Occasion diary | 11 | `D:\projects\tripplanner\docs\design-brief-11-occasion-diary.md` | `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-bf2dff3b.md` | `D:\projects\tripplanner\docs\build-brief-11-occasion-diary.md` | `build-brief-later` |
| 5 | Ashore window | 12 | `D:\projects\tripplanner\docs\design-brief-12-ashore-window.md` | `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-132c4b64.md` | `D:\projects\tripplanner\docs\build-brief-12-ashore-window.md` | `build-brief-later` |
| 6 | Leave-by | 13 | `D:\projects\tripplanner\docs\design-brief-13-leave-by.md` | `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-731673b2.md` | `D:\projects\tripplanner\docs\build-brief-13-leave-by.md` | `build-brief-later` |
| 7 | Group positions | 14 | `D:\projects\tripplanner\docs\design-brief-14-group-positions.md` | `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-59bf3da3.md` | `D:\projects\tripplanner\docs\build-brief-14-group-positions.md` | `build-brief-later` |
| 8 | Capture | 15 | `D:\projects\tripplanner\docs\design-brief-15-capture.md` | `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-03d5be17.md` | `D:\projects\tripplanner\docs\build-brief-15-capture.md` | `build-brief-later` |
| 12 | Ports tab | 16 | `D:\projects\tripplanner\docs\design-brief-16-ports.md` | `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-8f8fe3e1.md` | `D:\projects\tripplanner\docs\build-brief-16-ports.md` | `build-brief-later` |
| 13 | Pack tab | 17 | `D:\projects\tripplanner\docs\design-brief-17-pack-list.md` | `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-a871b8f4.md` | `D:\projects\tripplanner\docs\build-brief-17-pack-list.md` | `build-brief-later` |
| 14 | Memories tab | 18 | `D:\projects\tripplanner\docs\design-brief-18-memories.md` | `C:\Users\kelby\AppData\Local\Temp\grok-S-1-5-21-1569140879-2096156071-798582976-1001\grok-design-doc-04d464ff.md` | `D:\projects\tripplanner\docs\build-brief-18-memories.md` | `build-brief-later` |

Build brief files in the table do not exist yet. Do not write them in this pass.

---

## PR index

Filled from each design `## PR Plan`. Titles match the `### PR` heading. Depends-on matches the brief. Code is not written, so every row is `no-pr`. Count: 42.

### Brief 10 — Day identity

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Pure day-identity projection and last-good cache, `ship_time_offset_min` included | none | `no-pr` |
| 2 | Day-identity descriptor and `DayTripRepository` | PR 1. Phase 3 steps 3.1–3.3. | `no-pr` |
| 3 | Session, env, and loopback transport | PR 2 | `no-pr` |
| 4 | Today over `ITripRepository`, pager, sync chip, `FixtureTrip::selectDate` | PR 3 | `no-pr` |
| 5 | Artwork and caption keys from the repository | PR 4 | `no-pr` |

### Brief 11 — Occasion diary

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Pure occasion mapper and migration `014_occasion_display_fields.js` | none | `no-pr` |
| 2 | Occasion descriptor and repository hookup | PR 1. Brief 10 PR 2. | `no-pr` |
| 3 | Today paints from `ITripRepository` | PR 2. Brief 10 PR 4. | `no-pr` |
| 4 | Prefetch other days and the 60 s refresh, both in the repository | PR 3 | `no-pr` |

### Brief 12 — Ashore window

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Pure ashore library | none | `no-pr` |
| 2 | `days` fields (migration **013**), dispatch check, Escape seed with per-day ship-time offsets | PR 1. **Phase 1** (model hooks, `dispatch/` split, migration 012). | `no-pr` |
| 3 | Client format helper over `TimeDomain`, fixture structured times | none (can land in parallel with PR 1–2) | `no-pr` |
| 4 | Extend `DayIdentityRow` and bind the window | PR 3. Brief 10 repository and `days/last-good.json`. | `no-pr` |

### Brief 13 — Leave-by

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Pure engine, walk pack JSON, twin, and qrc asset (no generated `.cpp`) | none (injects structs). `TimeDomain` from Plane 4. | `no-pr` |
| 2 | Bind pack after Brief 12 columns | Brief 12 `013_day_ashore_window.js` in tree. PR 1. | `no-pr` |
| 3 | ViewModel over `ITripRepository`, ship clock, `hasLeaveBy`, blocked states, pin update | PR 1. Phase 3 step 3.1. Reads fixture `allAboardHhmm` (Brief 12 **K12**) or the repository's `all_aboard`. Does not parse display `allAboard`. Does not require PR 2 if tests inject walk 18. | `no-pr` |
| 4 | Last-good cache only (interim store) | PR 3. Brief 10 + Brief 12 for live fields. | `no-pr` |
| 5 | Subtraction sheet, primary action, chrome cap | PR 3. May land with or after PR 4. | `no-pr` |
| 6 | Android local notifications and the `alarms off` state | PR 3 and PR 5. `IPlatformServices` from Plane 4. | `no-pr` |

### Brief 14 — Group positions

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | `checkins` collection and hook | **Phase 1 step 1.2.** A new collection needs the `created` and `updated` autodate fields and the model-hook enforcement; both land in that step. Server-only; Brief 13 not required. | `no-pr` |
| 2 | Compose, hide-empty, share chrome | none. Does not need PR 1. Does not need a live Brief 13 channel — only the existing slack ladder. | `no-pr` |
| 3 | Group check-ins as a **descriptor** on `AssetChannel` | PR 1 (collection to POST). PR 2 (compose / hide-empty). Asynchronous transport seam and the existing session env. **No `GroupChannel` class.** No new `find_package` Network. No `patch` method. No `TP_GROUP_EMAIL`. | `no-pr` |

### Brief 15 — Capture

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | CaptureIndex and clock math | none | `no-pr` |
| 2 | CaptureController, two-button bar, overlay | PR 1 | `no-pr` |
| 3 | Voice via Qt Multimedia (app target) | PR 2 | `no-pr` |
| 4 | Photo via Qt Multimedia (app target) | PR 2 (can land with or after PR 3) | `no-pr` |
| 5 | Video 1080p 60, cap, poster, storage | PR 4 | `no-pr` |

### Brief 16 — Ports tab

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Honest Ports destination | none | `no-pr` |
| 2 | Land-day filter and row format | PR 1 | `no-pr` |
| 3 | Bind the trip repository | PR 2 and Brief 10 `ITripRepository::days()` full-trip list | `no-pr` |
| 4 | Tap a port to open that Today | PR 3 and Brief 10 `ITripRepository::selectDate` | `no-pr` |
| 5 | Ashore window third line | PR 2, Brief 12 `AshoreWindow::format`, Brief 10 last-good pass-through of `gangway_open` / `all_aboard` | `no-pr` |

### Brief 17 — Pack tab

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Transport PATCH on the asynchronous seam | none | `no-pr` |
| 2 | Packing **descriptor** read and last-good (no `PackingChannel` class) | PR 1 (links). Does not need PATCH behavior. | `no-pr` |
| 3 | Check-off write | PR 2 | `no-pr` |
| 4 | `PackViewModel` over `ITripRepository`, and why-coverage | PR 2 (reads). PR 3 for `setPacked` bind. Phase 3 step 3.1. | `no-pr` |
| 5 | Pack screen and Destinations | PR 4. Live trip id from `ITripRepository::trip()`; until Brief 10 lands, `--page pack` shows last-good or an honest empty. | `no-pr` |

### Brief 18 — Memories tab

DAG from `D:\projects\tripplanner\docs\design-brief-18-memories.md`: PR 1 → PR 2 → PR 3; PR 1 → PR 4; Brief 15 `CaptureIndex` → PR 5.

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Destub Memories (honest empty) | none | `no-pr` |
| 2 | Detail sheet and user caption | PR 1 | `no-pr` |
| 3 | Confirm-trash, restore, 7-day expiry | PR 2 | `no-pr` |
| 4 | Optional traveler list channel | PR 1. Production list is the local index. Optional GET stays idle without traveler env. | `no-pr` |
| 5 | Glue Brief 15 index into Memories | PR 1 and Brief 15 PR that ships `D:\projects\tripplanner\client\src\capture\CaptureIndex.h` | `no-pr` |

---

## Build order (revised for TDD 01)

`D:\projects\tripplanner\docs\tdd-01-architecture.md` §8 sets the order of work. The briefs sit
inside it:

```
1. Phase 0                      stop the bleeding
2. Phase 3, steps 3.1 to 3.4    ITripRepository, async transport, AssetChannel, link split
3. Brief 10                     day identity, the first repository consumer
4. Phases 1 and 2, in parallel  access kernel + derivation pipeline (server only)
5. Briefs 11 to 18
```

The reason is the client seam. Briefs 10 to 18 write against the client transport and the ViewModel
shape. A brief that lands before step 3.4 writes against a seam Phase 3 then moves. Phases 1 and 2
are server-only, so they run beside the brief work rather than ahead of it.

Brief dependencies inside step 5:

```
10 day identity (already landed at step 3)
 ├─ 11 occasion diary
 ├─ 12 ashore window ── 13 leave-by ── 14 group positions
 ├─ 16 ports tab
 └─ 15 capture ── 18 memories tab
17 pack tab (server Brief 07 exists; needs the trip id from 10)
```

Two briefs also wait on server phases:

- **Brief 12** waits on **Phase 1**. Its `assertDayAshore` check runs on `AFTER_WRITE`, which
  `app.save()` skips today, and its `AFTER_WRITE_IMPL` wrapper belongs in the `dispatch/` module
  that the Phase 1 split creates.
- **Brief 14** waits on **Phase 1 step 1.2**. Its new `checkins` collection needs the `created` and
  `updated` autodate fields and the model-hook enforcement from that step.

**Migration numbers.** Phase 1 step 1.2 holds **012** for the autodate fields. Brief 12 renumbers
its day-window migration to **013**. Brief 11 takes **014** for the two occasion display columns.

Artwork and captions keep working. After Brief 10 they take `date` / `portTitle` from
`ITripRepository`, not from `escape_day6.json`.

---

## Shared locks (do not relitigate in a brief)

- **One channel, many descriptors.** A new subject type is a descriptor on `AssetChannel`, never a new channel class. `DayIdentityChannel`, `OccasionChannel`, `GroupChannel`, and `PackingChannel` are all struck (TDD 01 **I3**).
- **The transport is asynchronous.** A channel call returns at once and delivers by signal. **A channel call never blocks a visible screen.** The cache paints first; the network repaints later. Do not cite `QNetworkArtworkTransport`; Phase 3 step 3.2 deletes its nested `QEventLoop`. No second Network stack. No Network in QML.
- **ViewModels depend on `ITripRepository`, not on a channel.** The repository chooses live, last-good, or fixture and reports which. No getter carries a "live else fixture" branch, and no ViewModel performs I/O or owns a poll timer.
- No device registration, SQLite store, or Windows installer in Briefs 10–18. **The local stores those briefs add are interim:** `days/last-good.json`, `occasions/last-good.json`, and `leaveby/{date}.json` all fold into `LocalStoreRepository` at Phase 3 step 3.5.
- Last-good cache never blanks a painted line, **and stale data is always visible** through the sync-state chip of `D:\projects\tripplanner\docs\app-spec.md` §5.2.
- **Ship time has one owner,** the `TimeDomain` module of Plane 4. No brief re-declares `parseShipHhmm` or `formatShip12`.
- **No generated code lands in a source directory** (Phase 0 step 0.5). Generated assets ship through qrc.
- Fixture JSON remains the miss path until that item’s last PR.
- Agents do not author product copy.
- Tests first. Server gate 99% line / 95% branch. Client gate stays separate.
- Superuser is break-glass for seed, not a second access model.
- Notification text stays generic.

---

*End of tracker. Update this file when a design review closes or a PR lands.*
