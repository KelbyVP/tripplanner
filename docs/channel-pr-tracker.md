# Channel PR tracker

**Project:** TripPlanner
**Owner:** Kelby (`kelbyvp@gmail.com`)
**Date:** 2026-08-14
**Purpose:** One row per phone fixture item. Tracks the design brief, later build brief, and each PR. Build briefs are not written in this pass.

Designs landed in `D:\projects\tripplanner\docs\` on 2026-08-14 after the design loop.

**Revised 2026-08-14** for `D:\projects\tripplanner\docs\tdd-01-architecture.md`: the build order,
the shared locks, the descriptor model, and the migration numbers all follow that document.

**Revised 2026-08-15.** Three corrections. The live PR count rises from 42 to **49**, because Brief
15 grew to **eleven numbered, ten live** and Brief 18 grew to **seven numbered, seven live**. Brief
15 **PR 0 is struck**; **Phase P** owns the Android package proof, and it runs in wave 1 beside
Phase A depth 1. The face-enrollment migration is **015**, not 012.

**Revised 2026-08-15, second pass.** Four rulings landed. Every count now gives both numbers. Brief
15 PR 1 and Brief 18 PR 4 gained the dependencies their briefs already carried. Brief 18 PR 4 lost
the word "channel" from its title. Every PR title now matches its brief.

**Revised 2026-08-17.** The build order lists every TDD wave. Phase P is on `master`. Phase A,
Phase 2b, Phase G, Phase 5, Phase 3 steps 3.5 to 3.12, and Phase 4 return to the list. Briefs 11
to 18 stay in wave 11.

**The precedence rule. Apply it to the next disagreement, and do not relitigate it.**

- `D:\projects\tripplanner\docs\tdd-01-architecture.md` **owns the plan, the waves, and the
  phases.** It wins on build order, wave numbers, phase content, and migration numbers.
- **A design brief's `## PR Plan` owns the step list for that brief's own screens.** It wins on PR
  titles, PR dependencies, and PR counts.
- **This tracker owns neither. It reports both.** A cell here that disagrees with its source is a
  defect in this file. Correct the cell; do not edit the source to match.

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

Filled from each design `## PR Plan`. Titles match the `### PR` heading, word for word. Depends-on
matches that PR's **Depends on** line. Code is not written, so every row is `no-pr`.

**A title carries no qualifier of its own.** Earlier rows added architecture facts to the title
text: a migration number, `ITripRepository`, a struck class name. A title is how somebody picks up
a job, so a title that differs from the brief sends the work down the wrong path. Each qualifier
moved to the **Depends on** cell of the same row, or it already sat in **Build order** or in
**Shared locks** below. No fact was dropped. Do not put one back in a title.

**The count: 50 numbered, 49 live.** One number is struck, Brief 15 PR 0, and Phase P owns that
job. **Always give both numbers together.** A bare count reads as a disagreement, because 50 and 49
are each correct by a different counting.

Per brief, in the same form:

| Brief | Numbered | Live | Numbers | Note |
|---|---|---|---|---|
| 10 | 5 | 5 | 1 to 5 | |
| 11 | 4 | 4 | 1 to 4 | |
| 12 | 4 | 4 | 1 to 4 | |
| 13 | 6 | 6 | 1 to 6 | |
| 14 | 3 | 3 | 1 to 3 | |
| 15 | **11** | **10** | 0 to 10 | **PR 0 is struck.** It points at Phase P. |
| 16 | 5 | 5 | 1 to 5 | |
| 17 | 5 | 5 | 1 to 5 | |
| 18 | **7** | **7** | 1 to 7 | None struck. |

The old count of 42 read Brief 15 and Brief 18 as five each, and both had grown.

### Brief 10 — Day identity

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Pure day-identity projection and last-good cache | none | `no-pr` |
| 2 | Day-identity descriptor and the trip repository | PR 1. Phase 3 steps 3.1–3.3. | `no-pr` |
| 3 | Session, env, and loopback transport | PR 2 | `no-pr` |
| 4 | Today over the repository, pager, and `FixtureTrip::selectDate` | PR 3 | `no-pr` |
| 5 | Artwork and caption keys from day identity | PR 4 | `no-pr` |

### Brief 11 — Occasion diary

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Pure occasion mapper and the two display columns | none | `no-pr` |
| 2 | Occasion descriptor and repository hookup | PR 1. Brief 10 PR 2. | `no-pr` |
| 3 | Today paints from the repository | PR 2. Brief 10 PR 4. | `no-pr` |
| 4 | Prefetch other days and 60 s refresh | PR 3 | `no-pr` |

### Brief 12 — Ashore window

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Pure ashore library | none | `no-pr` |
| 2 | `days` fields, dispatch check, Escape seed | PR 1. **Phase 1** (model hooks, `dispatch/` split, migration 012). Takes migration **013**. | `no-pr` |
| 3 | Client format helper and fixture structured times | none (can land in parallel with PR 1–2) | `no-pr` |
| 4 | Extend `DayIdentityRow` and bind the window | PR 3. Brief 10 repository and `days/last-good.json`. | `no-pr` |

### Brief 13 — Leave-by

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Pure engine, formatters, and walk pack files | none (injects structs). `TimeDomain` from Plane 4. No generated `.cpp`; the pack ships as JSON, a twin, and a qrc asset. | `no-pr` |
| 2 | Bind pack after Brief 12 columns | Brief 12 `013_day_ashore_window.js` in tree. PR 1. | `no-pr` |
| 3 | ViewModel, ship clock, `hasLeaveBy`, pin update | PR 1. Phase 3 step 3.1. Reads fixture `allAboardHhmm` (Brief 12 **K12**) or the repository's `all_aboard`. Does not parse display `allAboard`. Does not require PR 2 if tests inject walk 18. | `no-pr` |
| 4 | Last-good cache only | PR 3. Brief 10 + Brief 12 for live fields. Interim store; it folds into `LocalStoreRepository` at Phase 3 step 3.5. | `no-pr` |
| 5 | Subtraction sheet, primary action, chrome cap | PR 3. May land with or after PR 4. | `no-pr` |
| 6 | Android local notifications | PR 3 and PR 5. `IPlatformServices` from Plane 4. Carries the `alarms off` state. | `no-pr` |

### Brief 14 — Group positions

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | `checkins` collection and hook | **Phase 1 step 1.2.** A new collection needs the `created` and `updated` autodate fields and the model-hook enforcement; both land in that step. Server-only; Brief 13 not required. | `no-pr` |
| 2 | Compose, hide-empty, share chrome | none. Does not need PR 1. Does not need a live Brief 13 channel — only the existing slack ladder. | `no-pr` |
| 3 | the `checkins` descriptor on the shared transport | PR 1 (collection to POST). PR 2 (compose / hide-empty). Asynchronous transport seam and the existing session env. **No `GroupChannel` class.** No new `find_package` Network. No `patch` method. No `TP_GROUP_EMAIL`. | `no-pr` |

### Brief 15 — Capture

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | CaptureIndex and clock math | **Brief 10 and Brief 12** for `extra.ship_time_offset_min` (**K9**, hard). **TDD 01 §6.4 `IPlatformServices`** for the device id (**K21**); PR 1 may ship a stub, but never a second identity file. | `no-pr` |
| 2 | CaptureController, two-button bar, overlay | PR 1 | `no-pr` |
| 3 | Voice via Qt Multimedia (app target) | PR 2 | `no-pr` |
| 4 | Photo via Qt Multimedia (app target) | PR 2 (can land with or after PR 3) | `no-pr` |
| 5 | Video 1080p 60, cap, poster, storage | PR 4 | `no-pr` |
| 6 | Global enrollment, face detection, embedding, and a per-scope index | **Phase P stage 2**, which proves the Android package and the native face library on a phone. PR 4 for a photo. PR 5 for a poster. Migration `015_face_enrollment.js`. | `no-pr` |
| 7 | Voice transcription through the adopted `SpeechController` | PR 3. Lands beside PR 6. | `no-pr` |
| 8 | Import a photo the phone's own camera app took | PR 1 and PR 2. No sensor, so not PR 3–5. Not PR 6; the face index reads an imported row like any other row (**K36**). | `no-pr` |
| 9 | Scan the device library on open, suggest a frame, import on approval | PR 1 and PR 8. The eye stage also needs PR 6. Brief 18 PR 7 paints the tray. | `no-pr` |
| 10 | Clock anchors and the day shortlist | PR 1 for `clocks[]` and the **K9** offset. PR 9 for the "Needs a day" bucket. **K21 `IPlatformServices`**, which gains the monotonic accessor. Brief 18 PR 7 paints the chips. | `no-pr` |

**Brief 15 PR 0 is struck.** It built the Android package. **Phase P** of
`D:\projects\tripplanner\docs\tdd-01-architecture.md` §8 owns that job and runs in **wave 1, beside
Phase A depth 1**, while this brief runs in **wave 11**. A wave-11 brief cannot own a wave-1 job.
No PR number is reused, so **Brief 15 carries eleven numbered pull requests and ten live ones,
numbered 0 to 10.**

**Phase P runs two stages, and only stage 2 binds this brief.** Stage 1 needs no device, and it is
the gating exit. Stage 2 needs a physical phone, per prerequisite **PP1**, and it gates **PR 6**
alone. The emulator cannot boot an `arm64-v8a` image on this host: it prints `PARTIAL` and exits
nonzero, and **a `PARTIAL` line is not a broken toolchain.** Phase P owns these values; read them
there.

### Brief 16 — Ports tab

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Honest Ports destination | none | `no-pr` |
| 2 | Land-day filter and row format | PR 1 | `no-pr` |
| 3 | Bind Brief 10 last-good | PR 2 and Brief 10 `ITripRepository::days()` full-trip list | `no-pr` |
| 4 | Tap a port to open that Today | PR 3 and Brief 10 `ITripRepository::selectDate` | `no-pr` |
| 5 | Ashore window third line | PR 2, Brief 12 `AshoreWindow::format`, Brief 10 last-good pass-through of `gangway_open` / `all_aboard` | `no-pr` |

### Brief 17 — Pack tab

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Transport PATCH | none. It lands on the asynchronous seam. | `no-pr` |
| 2 | packing descriptor, read and last-good | PR 1 (links). Does not need PATCH behavior. No `PackingChannel` class. | `no-pr` |
| 3 | Check-off write | PR 2 | `no-pr` |
| 4 | PackViewModel and why-coverage | PR 2 (reads). PR 3 for `setPacked` bind. Phase 3 step 3.1. Runs over `ITripRepository`. | `no-pr` |
| 5 | Pack screen and Destinations | PR 4. Live trip id from `ITripRepository::trip()`; until Brief 10 lands, `--page pack` shows last-good or an honest empty. | `no-pr` |

### Brief 18 — Memories tab

DAG from `D:\projects\tripplanner\docs\design-brief-18-memories.md`: PR 1 → PR 2 → PR 3; PR 2 → PR 6;
PR 1 and PR 3 → PR 4; PR 1 and PR 5 → PR 7; Brief 15 `CaptureIndex` → PR 5.

**PR 4 is a descriptor, never a channel.** Its title says so, because the shared lock below forbids
a new channel class. The word "channel" in a PR 4 title reads against that lock, so do not restore
it.

| PR | Title | Depends on | Status |
|---|---|---|---|
| 1 | Destub Memories (honest empty) | none | `no-pr` |
| 2 | Detail sheet and user caption | PR 1 | `no-pr` |
| 3 | Confirm-trash, restore, 7-day expiry | PR 2 | `no-pr` |
| 4 | Optional traveler list, as a descriptor | PR 1 and PR 3 (tombstones). **TDD 01 §6.4** for `AssetChannel` and the asynchronous transport. Production list is the local index. The optional GET stays idle without traveler env. | `no-pr` |
| 5 | Glue Brief 15 index into Memories | PR 1 and Brief 15 PR that ships `D:\projects\tripplanner\client\src\capture\CaptureIndex.h` | `no-pr` |
| 6 | Enrollment sheet and person search | PR 2 and Brief 15 PR 6, which owns migration `015_face_enrollment.js`, the signature, `faces/index.json`, the detector, and the models. | `no-pr` |
| 7 | The review tray, the badge, and the Today banner | PR 1 and PR 5. Brief 15 PR 9 fills the tray. Brief 15 PR 10 fills the chips. Paints an honest empty tray without either. | `no-pr` |

---

## Build order (revised for TDD 01)

`D:\projects\tripplanner\docs\tdd-01-architecture.md` §8 sets the order of work. The briefs sit
inside it. Every wave is listed. Do not drop a wave.

```
1. Phase A, depth 1             owner work K1. Phase P ran beside it and is on master.
2. Phase 0                      stop the bleeding
3. Phase A, depth 2             restore rehearsal and the production probe
4. Phase 3, steps 3.1 to 3.4    ITripRepository, async transport, AssetChannel, link split
5. Brief 10                     day identity, the first repository consumer
6. Phase 1, Phase 2, Phase 2b   access kernel + derivation pipeline (server)
7. Phase G                      trip generalization
8. Phase 5 C++                  steps 5.0 to 5.5
9. Phase 3, steps 3.5 to 3.12   Phase 4, capture, runs beside them
10. Phase 5 remainder           steps 5.6 to 5.10
11. Briefs 11 to 18
```

Waves 4 and 5 start beside waves 2 and 3. Those waves are client-only.

The reason is the client seam. Briefs 10 to 18 write against the client transport and the ViewModel
shape. A brief that lands before step 3.4 writes against a seam Phase 3 then moves. Phases 1 and 2
are server-only. They do not block Brief 10. Briefs 11 to 18 wait for wave 9 steps 3.7 to 3.10.

Brief dependencies inside wave 11:

```
10 day identity (already landed in wave 5)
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
Brief 15 takes **015** for `015_face_enrollment.js`, the face-enrollment fields on `users`, which
Brief 18 PR 6 also cites. **012 through 014 are all claimed, so 015 is the first free number.**
Do not renumber it back.

**Brief 15 PR 6 depends on Phase P stage 2.** Phase P is on `master`. Stage 1 needed no device,
and it is the gating exit. Stage 2 needs a phone, and it gates Brief 15 PR 6 alone. Brief 15
**PR 6** consumes that proof; it does not repeat it. Prerequisite PP1 is the remaining act.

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
