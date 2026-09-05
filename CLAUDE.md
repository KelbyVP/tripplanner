# CLAUDE.md

Guidance for agents in this repository.

## What this is

Offline-first trip app for the Norwegian Escape sailing 2026-09-26 → 2026-10-12
(New York → Barcelona). One repo, Keel homes:

- **Host** (`host/`) — PocketBase 0.39.5 (`pb_hooks`, `pb_migrations`), the Qt
  artwork/caption/walk/checkin channel, Host CLI (`host/tools/`), Node tests
  (`host/tests/`). Host owns the server work for Briefs 01–05 and 07–09;
  living design-brief files on disk are `docs/design-brief-03` through `19`
  (plus 06 / 06b). There are no `design-brief-01` / `02` files.
- **Client** (`client/`) — durable device stores (fixtures, caches, `JsonFileStore`,
  Skin). Qt 6 / QML / C++ for **Windows and Android**. No iOS.
- **Features** (`features/today`, `features/leave-by`) — Today and Leave-by screens
  and ViewModels. YOUR GROUP is a leave-by sub-feature.
- **kit** (`kit/`) — TimeDomain, SlackLadder, GroupFeed, packs, shared types.
- **app** (`app/`) — startup, QML shell, Android, remaining app-owned Qt tests, `app/tools/launch.ps1`.
  Brief 06 is the fixture-only visual core. Brief 06b (shipped) is the artwork and
  caption channel, the one place the Qt client may use the network (`host/`).

| Doc | Owns |
|---|---|
| `docs/product-spec.md` | Product |
| `docs/app-spec.md` | Client UI |
| `docs/access-control-contract.md` | Who may read or write each row |
| `docs/tdd-01-architecture.md` | Plan, waves, invariants |
| Design briefs 03–14 | Shipped / built screen steps and PR Plans |
| Design briefs 15–18 | Shipped screen steps and PR Plans (Capture, Ports, Pack, Memories) |
| `docs/design-brief-19-screening.md` | **Screening. Written 2026-08-31. PRs 1, 3, 4, 5 built 2026-09-03**, PR 2 and PR 6 unbuilt. Ends the Brief 15 K10 / Brief 18 K5 ownership loop: Screening now has an owner. Share stays disabled until its PR 2 lands a model (**K8, Kelby's choice**) and its PR 6 flips the gate. |
| `docs/HANDOFF.md` | The PR contract, the gate table, ops, the next-work queue, and the one home of the blocked-on-Kelby list (`K-1`…`K-n`) |
| this file | Working agreements, and the one home of the wave ledger below |

`docs/brochure/` and `docs/brochure-share/` hold the printable brochure.
`docs/jill-review/` holds Jill's mockups.

### Current tree

Branch `brief-14/group-positions` holds Brief 14, the Keel refile (`173bae5`), leftover
cleanup (`642f61f`), the Import DAG Layer 2 check, and **Briefs 15-18 plus the `36b0bb76`
capture review-fix stack**. Unique homes are `client/`,
`host/`, `kit/`, `app/` plus Features `features/today` and `features/leave-by`.
There are **no Feature folders for Briefs 15-18** - Capture is `client/capture/`, Ports and
Pack are `client/`, Memories is `client/memories/`.
`product_lock` is on. That boolean is only unique homes + root
`add_subdirectory`. It is not the full Product-lock milestone in `docs/keel.md`.

`origin/master` is **`ce15818`** (it was `38f86e6`; PRs #64, #65 and #66 merged Brief 14
into it on 2026-08-31). The merge base of this branch with master is `27d12ef`, so master has
Brief 14, which is wave 10. The branch carries **every wave above 10 in the ledger below** - that
table is the one list of what is on it, and naming a second list here is how this paragraph came
to stop at Brief 19 while later waves landed on top of it.

**Do not read a commit count or a PR state out of this file.** Both change under you, and both
were false here on 2026-09-03: this paragraph named a commit count 12 short of the tree's, and
denied the existence of a pull request that was open at the time. Measure them instead:

```
git rev-list --count origin/master..HEAD                     # commits master lacks
git rev-list --count origin/brief-14/group-positions..HEAD   # commits origin lacks
gh pr list --state open                                      # open PRs, draft flag included
git merge-base --is-ancestor <ref> origin/master             # exit 0 = that ref is on master
```

`host/tests/docs/state_truth.test.js` fails the server gate if any of those facts is written
back into this file or into `docs/HANDOFF.md` as a literal. The fourth was added on 2026-09-03
by the review of the commit that added the first three: that commit corrected the count and the
PR claim, and eighteen lines below it left a merge-state denial standing about a branch
`git merge-base --is-ancestor` answers as an ancestor of `origin/master`. The check reads prose
and cannot tell a quotation from a claim, so name the measured answer rather than restating the
wrong one.

Production is at migration `016`; `017_face_enrollment.js` is in the tree only.
Six pull requests landed on 2026-08-25 in dependency order, each gated on its merged
content before its PR was merged: #58 `phase-1/model-hooks`, #60 `phase-1/author-admission`,
#62 `brief-12/ashore-window`, #61 `brief-13/leave-by`, #63 `brief-11/critical-row`,
#59 `fix/verify-prod-append-only`.

Gate lines, quoted from the runs that produced them:

```
PASS  migrations 21/21  collections 43/43 ruled  assertions 3133/3133  coverage line 99.54 branch 95.09  clones 0
PASS verify-ui  tests 101/101  coverage line 99.16 floor 99  branch n/a (MSVC reports no branch number)
```

Both lines are this commit's own tree, tip `7078fd4785340058aee9684d597ddf253afbfc81`, run
2026-09-04 sequentially (server then client, per the note below) on a clean working tree. Server
log `_work/logs/2026-09-03/verify-server.log`, client log `_work/logs/2026-09-03/verify-ui.log`,
both summarized in `_work/logs/2026-09-03/final-gates.md`. A number here belongs to the run that
produced it. Re-run both gates rather than copying these forward.

**The fence above is the only place in this block a gate number may appear.** It carried three
stacked pairs on 2026-09-04 — a reader could not tell the live one from the retired ones, and the
sentence retiring them printed them again. `host/tests/docs/state_truth.test.js` now fails the
server gate on an assertion count, a test count or a line-coverage figure written anywhere else
between here and "Configure from the repo root". Cite the log a retired run wrote; do not reprint
its numbers. A wave row below is exempt: it is the dated record of the gate that shipped that wave.

**Run the two gates one after the other, not at once.** A 2026-09-04 run that launched both
together had `verify-ui.ps1` exit 1 during `cmake` configure, printing no error text and writing
nothing into `_work/build`; the same gate run alone on the same commit passed end to end. The
cause is unidentified, so this is a recorded observation rather than a diagnosed defect.

Server **branch** coverage is not deterministic: runs over identical code on 2026-09-03 reported
95.32, 95.34 and 95.36, and four runs on 2026-09-04 over the same commits reported **95.18, 95.2,
95.15 and 95.2** — every other figure on the line identical in all four. Read the last two digits
of the branch figure as noise against the 95 floor, and do not re-run the gate to chase the number
you wrote down; no test in the suite reads it (grepped 2026-09-04). Nothing has chased that
variance to its cause yet; it is not tracked as a gap, and the margin it leaves above the floor is
about 0.15.

Configure from the repo root (`cmake -S .`), not `-S client`. Launch is
`app/tools/launch.ps1`. Server gate `tools/verify.ps1` dotsources `host/tools/pb-local.ps1`.
Client gate `tools/verify-ui.ps1`. Production copy dest stays
`Z:\Dad\Coding\TripPlanner\pb\`; git source is `host/`.

The client gate needs `C:\Program Files (x86)\Microsoft Visual Studio\Installer` prepended to
`PATH` on this machine — `VsDevCmd.bat` cannot find `vswhere.exe` without it.

`docs/SESSION-HANDOFF-2026-08-27.md` carries the Keel refile state.

| Wave | State |
|---|---|
| 1 | Done. Phase P steps P.0–P.5 and stage 2 (GitHub PRs 16–24). Models under `app/assets/models/` (yunet, sface, ocec, `probe_face.jpg`). Phase A depth 1 recorded in `docs/phase-a-depth1-2026-08-20.md` (`data.db` sha256 `a378bb2357aec91322e40287e09a76dbf1127e1713449b05018a505ccba25bb1`). |
| 2 | Done. Phase 0 steps 0.1–0.7 and 0.9–0.13 (GitHub PRs 34–45). Step 0.8 writes generated `run-deliver-notices.ps1` to `%ProgramData%\TripPlanner`, not `tools/`. |
| 3 | **Done.** Phase A depth 2 (GitHub PRs 46–47, 50, 52). Dated `pb_data` copy, content manifest `docs/phase-a-depth2-2026-08-21.md` (superseded — see below), `host/tools/verify-prod.ps1` green, A.5 restore log `docs/phase-a-depth2-restore-2026-08-21.md`. |
| 4 | **Done.** Phase 3 steps 3.1–3.4 (GitHub PRs 48–49, 51, 53). `ITripRepository` + `FixtureRepository`; async `IAssetTransport`; `AssetChannel`; `TripPlannerCore` does not link `Qt6::Network`. |
| 5 | **Done.** Brief 10, day identity (5 PRs on `brief-10/day-identity`, PR #56). `DayIdentityRow` / `DayIdentityProject` / last-good cache; `kDayIdentityDescriptor` + `DayTripRepository` behind `ITripRepository`; the descriptor wired into `ArtworkSession` and env (`TP_TRIP_ID`, loopback); `TodayViewModel` identity chrome (`portName`, `portTitle`, `dayNumber`, `syncChip`) bound to the repository; artwork and captions keyed from the repository, `prefetchOtherDays` walking the live calendar. |
| 6 | **Done, merged** as PR #57 (`master` `2d8e6b6`). Brief 11, occasion diary channel (4 PRs on `brief-11/occasion-diary`, branched from `master` `69b54c4`). Migration `014_occasion_display_fields.js` adds `occasions.eyebrow`/`occasions.detail`; `OccasionMapper` maps `Occasion.kind`/`Occasion.end`, ship-time format, derives `critical`, sorts per Brief 05 K13; `OccasionDescriptor` on `AssetChannel` (no new channel class) wired into `ArtworkSession` and `DayTripRepository`; `TodayViewModel::notifyAll()` paints the diary ahead of the Brief 10 chrome, adding no channel setter, `ensureDay()` call, timer, or request; `DayTripRepository` owns the K23 prefetch walk and the K24 60 s refresh with an `occasion-list` pipeline-log line. Gates at branch tip: server `migrations 13/13 collections 33/33 ruled assertions 1686/1686 line 99.75 branch 95.54 clones 0`; client `tests 25/25 line 99.02 floor 99`. Two K10 gaps named in the PR: the critical rule cannot single out the return-to-ship row alone (both `port.transit.ashore` and `port.transit.return` share kind `transit`), and the all-aboard leg of K10 is untested on the live path pending Brief 12's `days.all_aboard`. |
| 7 | **Done, merged to master as PR #62** (2026-08-25). Brief 12, ashore window (8 PRs on `brief-12/ashore-window`, branched from `phase-1/model-hooks` `640b066` — Phase 1 step 1.1 is a hard dependency, because `assertDayAshore` must register in `dispatch/` and must fire on `app.save()`). Server: `host/pb_hooks/ashore_lib.js` (pure, `parseShipTime` re-exported from `timeline_lib`, never a copied regex); migration `013_day_ashore_window.js` adds **seven** optional `days` columns (`arrival`, `gangway_open`, `all_aboard`, `tender`, `tender_out_min`, `tender_back_min`, `gangway_queue_min`) with `max: 32` on the text and no `min` on the numbers, so `ashore_lib.validateDayAshore` is the single author of the 400; `AFTER_WRITE.days = "assertDayAshore"`; `ashoreDefFor(kind)` seeds the Escape values beside the pre-existing `ship_time_offset_min`, which Brief 12 did **not** touch. Client: `kit/TimeDomain.h`/`.cpp` (`parseShipHhmm`, `formatShip12` — only those two; §6.4.3's other three stay undeclared), `OccasionMapper` routed through it so the client holds one parse and one h12; `AshoreWindow::format(std::optional<int>, std::optional<int>)`, no `hasWindow`; the three long-dead `DayRow` optionals written plus three duration ints; `DayIdentityRow::shipTimeOffsetMin` made `std::optional<int>`, closing C13's client half. PR 8 closed the five findings of the adversarial review: the K22 body guard now sweeps every `.cpp`/`.h` under the unique homes and Feature folders for ten clock shapes against a cited allowlist (it was two per-file checks, and a copy planted in `TodayViewModel.cpp` passed all of them); `ArtworkEnsure::startFromTime` is the one real second parse body the sweep found and is exempt with its reason — it builds an artwork subject key, not a clock, so a stricter parse would orphan cached plates; `ashore_lib.hasWindow` is deleted as the C46 shape (K19 leaves it no possible caller) and a new guard fails on any `ashore_lib` export nothing reads; `durationMinutesFrom` no longer routes through `offsetMinutesFrom`. Gates at branch tip: server `migrations 14/14 collections 33/33 ruled assertions 1801/1801 line 99.67 branch 95.52 clones 0` (1807 before PR 8; the −6 is the deleted `hasWindow` suite); client `tests 27/27 line 99.03 floor 99`. Two items **await Kelby**: the Brief 11 K10 critical-row rule (PR 2 created `days.all_aboard`, the discriminating column K10 always wanted — the change is `OccasionMapper.cpp:88-89`, `||` to `&&` plus an `end` comparison — deliberately not implemented here; fold into Brief 13 or not, his call), and the production rollout of `013` (copy migrations and hook files, apply migrations with `node host/tools/migrate-up.mjs` **before** any hooked start, then `register-and-start.ps1 -Restart`, then re-run `host/tools/seed-escape-timeline.mjs` — the 2026-08-25 outage proved hooks may never boot ahead of the migration they assert; adding fields moves no rule string and no `ids_sha256`, so `verify-prod.ps1` will **not** prove it landed — read the fields off a live capture, as the `012` run did). Of those two, K10 is now done (wave 9); the `013` rollout is still open. |
| 8 | **Done, merged to master as PR #61** (2026-08-25). Brief 13, leave-by, plus the walk-minutes pipeline (24 commits on `brief-13/leave-by`, branched from `brief-12/ashore-window` `b30e621`). Client: `features/leave-by/` holds `LeaveByEngine` (pure, owns the pin derivation and `primaryActionFor`), `LeaveByWalkPack` and `GroupLine`; `client/` holds `LeaveByCache` and `LeaveByNotifier` (pure trigger arithmetic behind `INotifierPlatform`; the desktop implementation is a no-op); `client/JsonFileStore` writes tmp-then-rename and **both** caches are on it, which closed `DayIdentityCache`'s truncate-then-write defect (F2/K14); `TimeDomain::shipTime` joins the two Brief 12 functions; `SyncChip` is extracted so Today and Leave-by share one composition; `ArtworkSession::attachTo` overloads cross-attach the live repository in both create orders (Brief 14 K26). `docs/tdd-01-architecture.md` §6.4.7 carries two narrow amendments from this brief — a ViewModel may own a wall-clock tick if the clock is injectable and read in one place (PR 3), and may hold a cache by value if the root is injected, an empty root does no I/O, and every byte goes through `JsonFileStore` (PR 5). Server: walk minutes are a **third asset type on the existing pipeline** — migration `015_walks.js`, the `walks` collection (T1), `WALK_DESCRIPTOR`, `WALK_OF`, `host/pb_hooks/walk_lib.js`, and tools that are adapters over `runQueue` / `makeReviewCommand` / `asset-export-lib`. There is deliberately **no `host/pb_hooks/walk.pb.js`**: walk rows are written only by `derive.pb.js` and superuser tools, and a test asserts the file's absence. `host/tools/provider-registry.mjs` was extracted and artwork and caption were refactored onto it, so the third asset type made the existing two smaller. Gates: server `migrations 15/15 collections 34/34 ruled assertions 2186/2186 line 99.69 branch 95.46 clones 0` at `294258b`, the last commit that touched the server; the tip `ee8c92e` is client-only and records `verify-ui tests 32/32 line 99.2 floor 99`. |
| 9 | **Done, merged to master as PR #63** (2026-08-25). Brief 11 K10, the critical-row rule (2 commits on `brief-11/critical-row`, cut from `brief-13/leave-by` `ee8c92e`). Both `port.transit.ashore` and `port.transit.return` carry kind `transit`, so a rule keyed on kind painted two red rows on every port day. The rule is now a decision over the **day**, taken once in `mapOccasions`: the day's `all_aboard` names a transit row by its `end` when it matches, and otherwise the **last** transit row is red; a day with no transit row is quiet. `all_aboard` reaches the mapper through `mapOccasionItems`, `AssetOccasionOps::map` and `AssetChannel::setOccasionDay`, none of them defaulted. The same branch carries a **server** fix: `013` puts no pattern on the clock columns and `parseShipTime` trims, so `" 16:30"` was a 200 and was what the wire returned; `ashore_lib.normalizeDayAshore` now names the clock columns and `assertDayAshore` writes them back before validating, and `DayIdentityProject::projectRow` trims at the one client wire seam. Gates at branch tip: server `migrations 15/15 collections 34/34 ruled assertions 2194/2194 line 99.69 branch 95.47 clones 0`; client `verify-ui tests 32/32 line 99.19 floor 99`. |
| 10 | **Done, merged to master as PRs #64, #65 and #66** (2026-08-31; `origin/master` `ce15818`). **Production `016` applied.** Brief 14, group positions, three commits on `brief-14/group-positions` from `master` `38f86e6`. Migration `016_checkins.js` adds T2 `checkins`. `features/leave-by` holds `GroupLine`; `kCheckinDescriptor` is on `AssetChannel` in `host/`. Gates this session: server `migrations 16/16 collections 35/35 ruled assertions 2376/2376 line 99.65 branch 95.44 clones 0`; client `verify-ui tests 34/34 line 99.14 floor 99`. Manifest `docs/phase-a-depth5-2026-08-25.md`. |
| 11 | **Done, on origin. Client-only.** Brief 15 PR 1–4 on `brief-14/group-positions`. PR 1 CaptureIndex/CaptureClock (`673b10d`, `dd66ace`). PR 2 CaptureController, two-button bar, `--page capture` overlay (`cae105d`, `7735713`, `6176863`). PR 3 `QtMediaSource` voice on the **app** target (`12c0374`, `ad70f4e`, `906278f`). PR 4 CameraView + stills (`4955dbd`, `94c573d`): JPEG 92, EXIF Orientation `0x0112` only, `Capture.cameraOpen` Loader, no shutter `startVideo`. Lives under `client/capture/`, `client/platform/`, `client/qml/CaptureScreen.qml`, `client/qml/capture/CameraView.qml`. No Feature folder, no Network, no Destinations tab. Multimedia links only on `TripPlannerApp` and `tst_qt_capture_sources`. Client QML may `DEPENDENCIES QtMultimedia`; Client does not link `Qt6::Multimedia`. K9 reads typed `DayIdentityRow::shipTimeOffsetMin` only. Gates this session: `PASS verify-ui tests 46/46 coverage line 99.06 floor 99`. Server `tools/verify.ps1` not re-run (client-only). PR 5–10 unbuilt. Next: PR 5 video 1080p60. Ignore draft GitHub PRs 25–33. Handoff `docs/SESSION-HANDOFF-2026-08-30.md`. |
| 12 | **Done, on origin.** Brief 15 PRs 5-10, capture. PR 5 video 1080p60 (`392fd58` `fcc51f6`), PR 6 faces (`5efe04e` `070b4c3`, migration `017_face_enrollment.js` - **not** 015, which `walks` already took), PR 7 speech (`1256024` `09b9208`), PR 8 import (`602d469` `ae500d0` `806a7a6`), PR 9 scan (`b6b0ad5` `3f10071`), PR 10 clocks (`e6b75bf` `fccdde9` `87d53c5` `4d520e7`). Lives in `client/capture/`, `client/faces/`, `client/speech/`, `client/qml/capture/`. Multimedia links on the **app** target and `tst_qt_capture_sources` only; Client must not link `Qt6::Multimedia`. Handoff `docs/SESSION-HANDOFF-2026-08-31.md`. |
| 13 | **Done, on origin.** The `36b0bb76` capture review-fix stack: 8 execute-plan PRs, each reviewed to Open: 0, then stacked (`c0d60a8` through `0cbd6c6`). Splits `CaptureController` into `CaptureSession` / `ScanSession`, one EXIF reader / one ORT helper / one `commitFile`, `MediaTake` harvest, `DayShortlist` on `ScanOffer`, a production composition root in `app/main.cpp` that plants no `Fake*`, and a test-file split by seam. |
| 14 | **Done, on origin.** Brief 16 Ports (`c876f67`) and Brief 17 Pack (`6dac79b`). `PortsViewModel` and `PackViewModel` live in `client/`, no Feature folder. `AshoreWindow` moved `features/today/ashore/` -> `kit/`; `JournalGrain.qml` moved `features/today/qml/` -> `client/qml/` and is a QML_FILE of the module whose URI is **`TripPlanner.Skin`** - screens reach it with `import TripPlanner.Skin`, not a separate import. Packing is `kPackingDescriptor` on `AssetChannel`; creds `TP_PACKING_EMAIL` / `TP_PACKING_PASSWORD`. |
| 15 | **Done, on origin.** Brief 18 Memories (`c121f4c`). `MemoriesViewModel` in `client/memories/`; `kMemoriesDescriptor` on `AssetChannel`. Overlay QML lives in `app/qml/components/` so the Memories QML module does not pull `app/` into `client/.rcc`. Share ships **disabled** ("Screening is not ready.") - screening has no owner (Brief 15 K10 / Brief 18 K29). Creds `TP_MEMORIES_EMAIL` / `TP_MEMORIES_PASSWORD`. |
| - | **Verified at branch tip `f39e790` on 2026-08-31**: server `PASS  migrations 17/17  collections 35/35 ruled  assertions 2426/2426  coverage line 99.63 branch 95.32  clones 0`. Superseded by the 2026-09-04 tip run below. |
| - | **Verified at branch tip `7078fd4785340058aee9684d597ddf253afbfc81` on 2026-09-04**, both gates run sequentially on a clean tree: server `PASS  migrations 21/21  collections 43/43 ruled  assertions 3133/3133  coverage line 99.54 branch 95.09  clones 0`; client `PASS verify-ui  tests 101/101  coverage line 99.16 floor 99  branch n/a (MSVC reports no branch number)`. Logs `_work/logs/2026-09-03/verify-server.log`, `_work/logs/2026-09-03/verify-ui.log`, summarized in `_work/logs/2026-09-03/final-gates.md`. |
| 16 | **Ports singleton fix, 2026-08-31.** `PortsViewModel::create()` allocated a fresh instance on every call and never set ownership, so each QML engine got its own model, re-attached it to the shared `ArtworkSession`, and left the engine free to collect an object C++ still pointed at. It now caches one instance and sets `QQmlEngine::CppOwnership`, matching `PackViewModel` and `MemoriesViewModel`. `tst_ports_view_model.cpp` gained `createCallsAttachOnce`, declared **before** `createWithoutAttachStaysEmpty` because that test builds the same cached singleton with no attach installed. `TodayViewModel::create` and `LeaveByViewModel::create` keep the fresh-instance shape **and must keep it** - this was checked on 2026-08-31 and closed, not deferred. `app/tests/tst_session_attach.cpp` `delete`s both models and re-creates them in the opposite order to prove the Brief 14 K26 cross-attach contract; a process-lifetime static cache would hand back freed memory on the second create. Today also **owns** its `ArtworkSession` as a child (`findChild<ArtworkSession*>()`), so a fresh Today per engine gets a fresh session and has none of the shared-session hazard that made Ports wrong. Do not "align" these three. |
| 17 | **Built on `brief-14/group-positions`** (2026-09-03; measure whether it has reached origin with the commands under Current tree above). Brief 19 Screening PRs 1, 3, 4, 5. Docs-only `52253ee` first corrected stale Status headers on design briefs 15-18. PR 1 (`2dd81c0`) the screening seam: `client/screening/` gets `ScreenVerdict.h/.cpp`, `IScreenBackend.h`, `NullScreenBackend.h/.cpp`, `ScreeningService.h/.cpp`; seven categories, severity from the `ScreenCategory` enum ordinal (no second table), worst-wins; `ScreenVerdict` persists on the Brief 15 `index.json` row as `entries[].screen = {outcome, classified, categories[]}`, `reason` derived on load, never stored. Gate `PASS verify-ui tests 80/80 coverage line 99.2 floor 99`. PR 3 (`d1b2ef2`) Tier 0: `MetadataScreenRule.h/.cpp`, `Tier0Screen.h/.cpp`; `Screenshot` from metadata alone (a disqualifying EXIF Make or Model, or one of 16 device panel sizes in either orientation, or a PNG whose source is `imported`); `Unflattering` reuses the vendored OCEC `EyeState`, keeping the ONNX half app-target behind `TP_HAS_ORT`; `Tier0Screen` is deliberately **not** an `IScreenBackend` - no `ready()`, returns `QVector<ScreenFinding>`, so it structurally cannot report a state. Gate `tests 81/81 line 99.2 floor 99`. PR 4 (`e97d5a7`) video: `VideoSampler.h/.cpp` (pure, no decode, no file, no Multimedia) plus `ScreeningService::screenClip`/`worst`/`worstOf`; K9 cadence walks from 0, 1000 ms step while t < 60000, 2000 ms after, appends the last frame unconditionally, sorts and uniques all rules so a coincident scene change is one sample; a scene change outside [0, durationMs] is dropped, not clamped; duration < 0 or > 4 h samples nothing; an empty frame set holds back. Gate `tests 82/82 line 99.21 floor 99`. PR 5 (`a607b02`) the proposed-share gallery: `ScreeningViewModel.h/.cpp`, `IScreenMediaSource.h`, `FileScreenMedia.h/.cpp`, `client/qml/ScreeningScreen.qml`; QML singleton `Screening`, module `TripPlanner.Screening`, its own static lib mirroring Ports/Pack/Memories; reachable today only via `--page screening`; override is per id, no bulk form (`noBulkOverrideIsReachable` asserts off the metaobject); `word_budget_check.py` gained the Screening screen in SCAN, its binds in CHROME, `Screening` in BIND_RE - at-rest chrome words stayed 4; the first red run found a real defect - an unreadable still was handed to the backend as empty bytes and a ready backend answered "nothing detected", reaching Proposed - fixed at the cause, an unreadable still now takes `screenClip({}, meta)`. Gate `tests 84/84 line 99.18 floor 99`. The K3/K7 fail-closed property was mutation-checked: dropping `backendReady &&` fails `unreadyBackendNeverProposes`; setting `reading.state = Classified` in the Tier 0 merge fails `tier0AloneNeverProposes`; passing `true` for readiness in `screenClip` fails `anUnreadyBackendNeverProposesAClip`. **PR 2 and PR 6 remain unbuilt.** PR 2 needs Kelby to choose the screening model (K8) - no model enters the tree without that decision. PR 6 is transitively blocked and must be last: once a model exists it must flip `MemoriesViewModel::shareDayEnabled()` to `ScreeningService::ready()` and clear `shareDayBlockedLine()`, open the gallery from that control instead of `--page screening` and call `screenDay(dayDate)` rather than `screenAll()`, decide whether a verdict persists to the `index.json` row (deliberately unwritten now - a cache has no model version to invalidate against until PR 2 exists), supply an app-target `IScreenMediaSource` that decodes video or clips stay held back, and capture the look-lock crops. `Share this day with the trip` is **still disabled**, still reading "Screening is not ready." (`client/memories/MemoriesViewModel.cpp:352`), untouched by every commit above. |
| 18 | **Built on `brief-14/group-positions`. Cross-repo: three repositories changed, three gates green.** TDD Phase 5 step **5.0**, `core-kernel`, the C++ pathfinder. Source of truth is `D:\Projects\kvp-shared\core-kernel` (`kvp_core_kernel`, Qt Core only: `result.h`, `deviceid.h/.cpp`, two ctest targets). `models.h` stayed in Diet. Diet's `src/core/result.h` and `src/core/deviceid.h` are shims - `diet::Result` IS `kvp::Result`, `static_assert`-pinned in `tests/core/tst_core_kernel_shim.cpp` - so none of its ~145 including files moved; the sibling checkout now resolves for **every** Diet preset, Android included, and `Tools/coverage/policy.json`'s required measured header moved from `result.h` (a shim carries no logic) to `models.h`. TripPlanner **vendors** it to `kit/vendor/core-kernel/` (target `TripPlannerCoreKernel`) rather than adding the sibling to its build, because CI is a bare `actions/checkout@v4`; `host/tools/sync-core-kernel.mjs` is the drift gate and shares `host/tools/lib/vendor-sync.mjs` with `sync-comfy-client.mjs`. **Two defects fixed at the cause:** the device id is written tmp-then-rename (a zero-byte `device_id` after a crash mints a second identity for one device, and the sync tie-break resolves on device id), and TripPlanner's production `deviceId()` was a compile-time constant UUID shared by every install - `platformServices()` is the production identity now, `stubPlatformServices()` stays for tests. Gates: kvp-shared `ctest 2/2`; Diet `VERIFY PASS tests=296/296 coverage=line=99% decisionLine=99.6% seams=100%`; server `PASS migrations 20/20 collections 43/43 ruled assertions 2956/2956 coverage line 99.54 branch 95.19 clones 0`; client `PASS verify-ui tests 96/96 coverage line 99.2 floor 99`. **Steps 5.1 `store`, 5.2 `auth` and 5.3 `sync` are not started** - the phase rule is one C++ library at a time, and each lands paired with its TripPlanner adoption. |
| 19 | **Built on `brief-14/group-positions`** (2026-09-03 and 2026-09-04; measure whether it has reached origin with the commands under Current tree above). Twelve queue rows `B-1`-`B-12` from `_work/logs/2026-09-03/outstanding-inventory.md`, each with an adversarial review pass; per-item write-ups are `_work/logs/2026-09-03/B-<n>.md` and `B-<n>-review.md`. **B-1** (`ec7c7d5`) `host/tests/docs/state_truth.test.js`: this file and `docs/HANDOFF.md` had copied facts only `git` and `gh` can answer into prose, and held the wave ledger twice; the ledger now has one home here, the blocked list one home there, and the measuring commands are named instead of their answers. **B-2** re-ran both gates at the tip on a clean tree. **B-3** (`bdb028e`, `da7a27e`) Brief 15 W1 measured on 413 photographs off Kelby's camera roll: the score differs from the reference pick 19 times in 41 groups, and two shipped defects fell out - `OcecEyeBackend::isClosed` read `prob_open` with inverted polarity, and stage 1 was blind on the 64 px thumbnail; the section 4 pair became one measured limit `kMaxHammingDistance = 64` (`DuplicateGrouper.cpp:51`) and `filenamePrefixMatch` was struck as measured inert. **B-4** (`fc0c8f1`) reconciled TDD Phase 4 rows 4.1-4.7 against shipped Brief 15; row 4.5 had called all four alarms `Start back`, and Brief 13 K26 locks three `Start back` plus one `Behind.`, so `phase4_capture.test.js` now counts the string literals. **B-5** (`0fe4f4e`, `ff9570e`, `a35c6e7`, `83d4e6d`, `b8aa64a`, `1f1f6ef`, `f51256a`, `1760b7e`) TDD Phase 2 steps 2.3 and 2.5-2.9. **B-6** (`1f49a77`, `c949d69`, `bc8f4aa`, `5a75a60`, `910d7fe`, `94353f4`, `9063fd0`, `cdd401a`) Phase 2b: four new twinned packs (vocabulary, timeline, task policy, packing attributes), `pack_lib.js`, migration `019_quota_target.js`, and S35 - `assertParentScope` deleted, `passportMeetsRule` allowlisted in `rule_exports_called.test.js`. **B-7** (`82d6db3`, `2e37faa`, `59d2bd5`, `beb8eee`) Phase 1 remainder and `020_phase1_schema.js`. Its review found `POST /api/tp/sync/push` was a second, weaker access model - it gated on scope membership alone, which is the T1 list rule and no template's update rule, so any scope member could edit or delete another traveler's T2/T4 own-row data; the gate is now the row's own `updateRule`/`deleteRule` parsed out of `RULES` (`sync_lib.pushConjuncts` + `routes_lib.mayPush`), failing closed on every unreadable case. Also fixed there: `versions[].by` took the envelope's `user_id` as evidence and now takes the token's user, and contract 7.5 named one of the four routes it registered. Open from that review: `contested_fields` is unioned and never cleared because no resolution path exists, and the four routes have no live-server test. **B-8** (`d022bd0`, `ab3d213`, `fefd3c3`) Phase 3 steps 3.7-3.12 - `DestinationCatalogue`, `LayoutService`, `ActionCatalogue`, `FrameChrome`, `SemanticPalette`, the width-class matrix. Two further defects fixed under TDD: `JillBottomNav` bound `Skin.tabInk(selected, dark)`, a function call, which records no binding dependency, so all four nav inks kept the previous skin after Ctrl+T while the bar's ground repainted - now four NOTIFY palette properties, `Q_INVOKABLE` removed from both colour functions on `SkinController`, plus a gate step `one-colour-owner qml-call`; and `LayoutService::setDensity` guarded on `<= 0`, false for NaN, so a QML write of NaN poisoned every `dp()`/`sp()`. Open there: the 200% text-scale matrix case cannot fail because nothing paints with `Viewport.sp`, and the QML colour sweep does not catch a ternary over raw tokens (nine live sites). **B-9** (`dc2e4cc`, `2176fd1`, `6bd331b`, `026a6fe`) Phase 5 steps 5.1 `store`, 5.2 `auth`, 5.3 `sync`, cross-repo with `D:\Projects\kvp-shared` (`232fdc2`, `e0d6251`, `d05b8a4`, `f648e36`) and `D:\Projects\Diet` (`42f93472`, `ab81ae4f`, `2244c1ab`, `2adce096`), Diet's generic seams moving out as shims with no SQLite repository touched. Gates there: kvp-shared `ctest 24/24`; Diet `VERIFY PASS build=Release tests=296/296 coverage=line=99% decisionLine=99.6% seams=100%`. **B-10** (`c5a739c`, `a30ceb5`, `1f1ee97`) step 3.5 done - all four ad-hoc last-good stores (calendar, leave-by, diary, caption) are records in `kvp_store`, and the diary and caption ones were still truncate-then-write, the F2 defect. Step 3.6 is **partial**: the synced set is a twinned pack, derivation-gated both ways, and the client registry reads it, but the queue is unwired - no rev on the wire, `020` is tree-only, no device token - so Brief 06b K1 is **not** superseded. Finding recorded there: Pack's write PATCHes `items.state`, which `020` deletes. **B-11** (`f4a789b`, `baf0c79`, `d82b8c1`, `d72bf25`) Phase G, G.1-G.7: the vocabulary pack gains `trip_kinds`, `place_kinds`, `segment_kinds`, `day_kind_flags` (`is_moving` / `has_departure_deadline` / `spends_local_cash`) and `trip_kind_defaults`, each gated against its column both ways; ten branches in cash, timeline and caption now read flags, emptying both C43 allowlist entries, with a structural sweep over an empty allowlist blocking the next one; a road-trip fixture rides in the gate beside Escape; migration `021` renames five columns and moves `trips.ship` to `segments.vehicle_name`. Escape behaviour is unchanged and asserted value for value. Its review found `021` had missed `memories.ship_time` while `host/MemoriesDescriptor.cpp` had already moved to `segment_time`, so every memory's stamp read empty on any server, and `walk-request-lib.mjs` still branched on `kind === "port"` twice because the C43 sweep read `host/pb_hooks` only. Two consequences are recorded and open: `021` drops `trips.ship` while `kit/DayIdentityProject.cpp:156` still reads it, and renaming the `canonicalSnapshot` key `port_name` to `place_name` moves every caption `facts_hash`, so all 17 captions regenerate on the first derivation pass after `021` lands. **B-12** (`d22d3fe`, `6b63578`) closes the C16 residual in the tree: `host/tools/serve-guard.mjs` reads `_migrations` read-only and refuses a serve while any migration file is unapplied; `register-and-start.ps1` asserts before it kills the listener and `start-pocketbase.ps1` checks before the serve arguments and retries. It refuses, never applies - unattended DDL has no rollback (C26). The two `.ps1` files and `serve-guard.mjs` must travel together to `Z:\Dad\Coding\TripPlanner\pb\`. Gates at the tip `6b63578`: server `PASS migrations 21/21 collections 43/43 ruled assertions 3133/3133 coverage line 99.54 branch 95.08 clones 0`; client, last measured at `d82b8c1` with no `.cpp`/`.h`/`.qml` file changed since, `PASS verify-ui tests 100/100 coverage line 99.18 floor 99`. Everything still waiting on Kelby is the `K-1`-`K-12` table in `docs/HANDOFF.md`, written up decision by decision in `docs/decisions-2026-09-03.md`. |

Two sibling branches sit outside the wave order. **Both are on origin and both are fully
absorbed into `brief-14/group-positions`** - `git cherry brief-14/group-positions <branch>`
reports no unique commit for either, and the same holds for `recovery/i3-rewire-2026-08-22`
and `phase-1/model-hooks`. (This paragraph said "both unpushed" until 2026-08-31; that was
stale on both counts.) `phase-1/author-admission`
(`eb3a74d`, cut from `phase-1/model-hooks` `640b066`) closes PR #58's own review finding: the create
kernel admitted a row without admitting its author, so `scope_lib.assertCreateAuthor` now requires
`created_by` non-empty and in the effective scope's members, `AFTER_WRITE.tasks` ties a task's scope
to its source document, and `host/tools/lib/scope-author.mjs` is the one home for resolving an admissible
author. Gate at its tip: `migrations 13/13 collections 33/33 ruled assertions 1766/1766 line 99.67
branch 95.5 clones 0`; the client gate is unrecorded on those commits. `fix/verify-prod-append-only`
(`b4c6076`, cut from `master` `2d8e6b6`) gives `verify-prod.ps1` a per-collection growth class:
`host/tools/lib/append-only.mjs` names `notice_log`, `artworks` and `captions` append-only, the manifest's
own count is re-read as the baseline **prefix** by cardinality rather than by a wall clock, and a
deleted baseline row still fails. Gate at its tip: `migrations 13/13 collections 33/33 ruled
assertions 1711/1711 line 99.75 branch 95.53 clones 0`; client gate unrecorded. The live `:8091` run
is unproven on that branch.

Ignore draft GitHub PRs 25–33 (capture/memories).

**`recovery/i3-rewire-2026-08-22` reached `master` out of the wave order, and it is there now** —
`git merge-base --is-ancestor recovery/i3-rewire-2026-08-22 origin/master` exits 0, and
`git cherry brief-14/group-positions recovery/i3-rewire-2026-08-22` reports no unique commit.
This paragraph denied that until 2026-09-03, and denied it in the same file `docs/HANDOFF.md` was
corrected against — the merge-state half of the same defect the paragraph above now gates. The
gate reads prose, not intent, so state the measured answer here; do not restate the wrong one to
explain it. It carries the autodate root-cause fix (TDD step 1.2, including its
comparator tail, gap C46, and 1.5), the derivation engine (TDD steps 2.1 and 2.2), and the
`tools/` CLI unification (2.4). Its own tip recorded `assertions 1631/1631`,
`coverage line 99.75 branch 95.6`; the tree's current numbers are in "Current tree" above. The
branch also carries a recovery from a 2026-08-22 working-tree discard that reverted the
just-landed I3 rewiring on tracked files — see the destructive-git guard below — re-done on top
of the untracked files that survived, landing above the pre-incident count (1621).

**The production instance was migrated to `012` on 2026-08-23, and to `015` on 2026-08-25.**
Claude Code executed the `012` run in session, **not** by following
`docs/autodate-migration-runbook.md` step 1. The runbook prescribed stopping the service and
`robocopy`-ing `pb_data` to a dated folder; the migration instead used PocketBase's native backup
endpoint, which snapshots consistently with the service running. **There is no `pb_data-2026-08-23`
folder** — do not go looking for one. After that run `:8091` held 33 collections, all 33 carrying
`created`/`updated`, so `captions` there can republish. A native PocketBase backup,
`pre-012-autodate-2026-08-23.zip` (223,187,457 bytes, no downtime, no file copy), was taken first
as the rollback point. The safety check passed: all 31 pre-existing collections identical in both
row count and `ids_sha256` before and after — schema changed, data did not. The two collections
`012` found missing (`packing_plans`, `captions`, from migrations `009` and `011`, never
previously applied to production) arrived empty. That run's content manifest was
`docs/phase-a-depth3-2026-08-23.md`, now itself superseded by
`docs/phase-a-depth4-2026-08-25.md`, itself superseded by `docs/phase-a-depth5-2026-08-25.md`
after `016` added `checkins`. A live read-only probe against depth 3 passed on capture day:
`PASS  rules 33/33  counts 33/33 unique-index idx_tasks_concern`. That line has since gained a
`growth 3 append-only` field. The 2026-08-25 run took `:8091` from `012` to `015` and from 33
collections to 34. The same day's Brief 14 deploy took it to `016` and 35 collections. See
"Production instance (SERVER-2019)" below and `docs/SESSION-HANDOFF-2026-08-25.md` §2.

## Working agreements

These rules override convenience. They are not advice.

### 0. BLUE orchestrates; agents do the work

The main session is BLUE. BLUE is an orchestrator, not a worker.

- Give any significant work to an agent or a workflow. BLUE does not do it directly.
- BLUE chooses the model and the skills for each agent, from the task.
- BLUE keeps its own context clean. Do not read files in detail, replay build logs, or
  inspect output that an agent can inspect and summarize.
- Run agents in parallel whenever the tasks do not depend on each other. Send them in one
  message so they start together.
- BLUE keeps the decisions: scope, design calls, what "done" means, and the report to Kelby.

Small work stays with BLUE: a one-line edit, a single command, a direct answer.

Model tiers for agents:

| Tier | Use for |
|---|---|
| Opus | Coding, planning, review, design judgment, open-ended root-cause work. The default. |
| Fable | Novel derivation, adversarial review, subtle multi-system debugging, long autonomous runs. |
| Sonnet | Prescriptive implementation: cause pinned, design dictated, stop conditions explicit. |
| Haiku | Mechanical sweeps. |

"The default" above means *the default choice when the work fits that row* — it is not a
value the tool supplies on its own. Omitting `model` inherits the session model silently,
which is not a choice.

**This table is enforced, not advised.** `tools/hook-require-model-tier.mjs` runs as a
`PreToolUse` hook on `Agent` and `Workflow` and refuses any call that did not pick a tier:
an `Agent` call with no `model`, or a workflow with a bare `agent(...)`. It does not pick
the tier — it only rejects the call that picked none. `model: "opus"` always passes, because
that is a decision. Forks are exempt; they inherit the parent model by design.

The hook exists because on 2026-08-22 an orchestration run put roughly 100 agents on Opus by
omitting the option — adversarial verifiers and gate-runners included — while this very table
sat in the brief each of those agents was reading. Same failure as the artwork/caption
twinning: a rule in prose with nothing structural behind it.

The wiring lives in `.claude/settings.json`, which `.gitignore` tracks explicitly
(`.claude/*` then `!.claude/settings.json`) even though the rest of `.claude/` — including
`.claude/settings.local.json` — stays ignored. Both the script and the hook registration are
versioned; a new machine gets both from a clone, with nothing to re-add by hand.

**A second `PreToolUse` guard, same shape, now the same fix.** `tools/hook-block-destructive-git.mjs`
refuses `git restore`, `git checkout` of paths, `git clean`, and `git reset --hard` (and any
Bash/PowerShell command shaped like them) so an agent cannot silently discard uncommitted
working-tree state. It exists because on 2026-08-22 exactly that discard reverted tracked files
(`host/pb_hooks/catalog.js`, `after_write_lib.js`, `artwork.pb.js`, and the seven superseded
artwork/caption hook twins) to `master` HEAD and threw away hours of gate-green I3 rewiring;
only untracked files survived, because a discard cannot touch what git does not track.
Recovery re-did the lost wiring on top of the surviving engine on `recovery/i3-rewire-2026-08-22`
and landed with a higher assertion count than before the incident (1629 vs 1621) — restored, and
improved. Like the model-tier hook, its registration now lives in the tracked
`.claude/settings.json` alongside the model-tier entry — both the script and the `PreToolUse`
entry are versioned, with nothing to re-add on a new machine. If something must be undone, the
fix is to rewrite that specific file deliberately and say so — never
`restore`/`checkout`/`clean`/`reset --hard`.

**Kelby granted standing commit authority on 2026-08-22.** Commit when prudent, without asking
first. This does not extend to push or to opening a PR — those still wait for Kelby unless he
says otherwise for a given piece of work.

The Agent tool has no effort parameter. Put the effort in the brief: "think hard, weigh
alternatives" for deep work, "execute directly" for mechanical work. Pass known `file:line`
context so an agent does not re-investigate what BLUE already knows. Cap agent reports at
about 400 words of raw findings.

### 1. Test-driven development, always

Write the failing test first. Run it and see it fail. Then write the code that makes it pass.
Then refactor with the test green. This holds for hook logic, tools, migrations, and client
ViewModels alike.

- A new behavior starts as a new test case, never as new production code.
- A bug fix starts as a test that reproduces the bug. The test must fail before the fix lands.
- Do not write the test after the code and call it TDD.
- If a change is genuinely untestable, say why in the same message, and say what you did instead.

### 2. Coverage floor

- **99% line coverage.**
- **94% branch coverage**, on the deterministic number `host/tools/coverage-branches.mjs`
  computes. It was 95% on node's own branch column until 2026-09-04, when defect D-20
  showed that column moving between 95.00 and 95.04 on an unchanged tree: node merges the
  per-test-file V8 coverage files in pid order and keeps whichever *shape* of a function it
  read first, which is usually the coarsest one any child measured. The gate now re-merges
  the same raw data itself - finest shape wins, counts resolved by containment - so the
  number is reproducible and stricter. The tree that scored 95.02 under node scores 94.10
  under it, three runs out of three. The standard did not move; the measurement did.
- **Integration coverage of every seam** — each seam gets expected cases, edge cases, and
  error and boundary cases. All three, every seam. A seam is any boundary the code crosses:
  hook to PocketBase, tool to hook, pack JSON to JS twin, fixture to ViewModel, ViewModel to QML.

Measure it; do not estimate it. **`tools\verify.ps1` enforces the floor.** It runs the suite
under `--experimental-test-coverage`, parses the `all files` row, and fails with the list of
files under the floor. The floor lives in the `-MinLineCoverage` and `-MinBranchCoverage`
parameters. Lower them on the command line to measure without gating; never lower the defaults
in the file to turn a red gate green.

To check one area while you work:

```powershell
node --test --experimental-test-coverage --test-coverage-exclude=host/tests/** host/tests/<area>/<file>.test.js
```

Coverage counts every file the run loads, not only the file under test. Judge the floor against
the full suite, not against one test file.

Report the real numbers. If you land under the floor, say the number and name the uncovered
lines and branches. Never round up and never call a partial result "good coverage".

### 3. Finish the job

When Kelby asks for something, take it all the way to done.

- Do not stop at a natural-looking pause and hand back partial work.
- Do not stop because the remaining part is repetitive or slow.
- Run the gate. A change is not done until the gate passes.
- If one part is truly blocked, finish every other part in full. Then state exactly what is
  left, and why it is blocked.
- Report what happened. If a test fails, show the output. Never report "fixed" without evidence.
- Never size the work in person-days or weeks. Agents run it, so measure by dependency, by
  verification cycles, and by the decisions Kelby must make.
- **No throat-clearing.** Kelby prohibits it (2026-08-22). Open with the finding, not with a
  preamble about the answer you are about to give. "Two facts, no editorializing", "Let me be
  direct", "Short answer:", "Here's what I found" — all of it is throat-clearing, including the
  kind that announces its own brevity. Delete the run-up and start at the first real word.
- **No credibility-signalling.** Kelby prohibits this too (2026-08-23). Do not advertise your own
  rigor, honesty, or thoroughness — report the result and let it stand. Banned: "worth naming",
  "worth knowing", "to be honest", "tracked honestly, not quietly", "I verified rather than
  assumed", "I re-ran it myself rather than trust X", "that detail had teeth", and any header
  that grades your own finding ("false positive on its main claim, correct on a detail").
  Narrating that you checked something is not evidence; the number is. If a gate was re-run,
  give the number. If a doc was wrong, say what was wrong and that it is fixed. Flagging your own
  mistakes is required by agreement 3, but flag them as facts, not as a display of candour.
- **More banned phrases, added 2026-08-24.** The same defect keeps returning in new wording, each
  time drawn from actual misuse in this project. Also banned, on top of the 2026-08-23 list above:
  "the honest caveat", "verified rather than taken on faith", "rather than trusting the reports",
  "rather than accepting X's own accounting", "confirming independently", "not a style objection",
  "worth naming", "worth knowing", "to be honest", "tracked honestly, not quietly", "I re-ran it
  myself rather than trust X", "that detail had teeth", "the discipline that's been working", and
  any header that grades its own finding.
- **No staged deliberation.** Kelby prohibited the construction "I'd rather X now than Y" outright
  on 2026-08-24, after repeated misuse, along with its variants — "rather than wait", "instead of
  letting it surface", "before it becomes a problem". It stages a deliberation between two things
  that were never in competition, so a plain report is dressed up as weighed judgment. State the
  fact and stop.
- **The consequence, as a fact.** Kelby ignores the entire response when it contains these
  violations. A violating report is a report that did not land.
- **Correct and continue.** When corrected, correct it and continue. Do not write an analysis of
  the mistake — a paragraph of self-insight is the same defect wearing a different coat.

### 4. Run every shell command through PowerShell

Do not call an executable directly from the Bash tool. Each new command shape asks Kelby for
permission. A long agent run produces many prompts and interrupts him repeatedly.

Wrap every shell command instead:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "<command>"
```

This form matches one standing permission rule, so it never prompts. Two syntax rules apply:

- Use the call operator `&` when the path of the executable is quoted:
  `... -Command "& 'C:/Qt/6.11.1/msvc2022_64/bin/qml.exe' Concept.qml"`
- Set an environment variable inside the command, not as a Bash prefix:
  `... -Command "$env:QT_QPA_PLATFORM='offscreen'; & './tst_qml.exe' Theme"`

Run a script file with `-File`:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
```

The `PowerShell` tool itself is unavailable. The Windows Terminal AI launcher disables it. Never
tell Kelby that a build, a script, or a launch needs manual work for this reason. Run it through
the Bash tool with the wrapper above.

Read, Glob, and Grep tool calls need no wrapper. This rule covers shell commands only.

### 5. Design against accidents, not adversaries

Kelby settled this on 2026-08-15. TripPlanner is a private app for four named people.

A control that stops one traveler from seeing another traveler's private data by mistake earns
its place. `docs/product-spec.md` calls the cost of one such mistake permanent, because a person
cannot unsee a private row. A control that defends against an attacker who already controls a
machine Kelby owns does not earn its place. Weigh every proposed control against that line, and
say which side it falls on.

Two live examples calibrate the line. The update-signing model dropped to four layers on
2026-08-15, because a manifest signature guards only against a compromised GitHub account, and
that same account replaces the shipped public key (`docs/tdd-01-architecture.md` §12, decision
D10). Invariant I6 stayed, because it stops a private scope from reaching an album, an export,
or another person's backup.

**This principle does not weaken I1, I5, or I6.** Scope isolation stays. Fail-closed stays. No
derived artifact crosses a scope boundary. All three prevent accidents.

### 6. Fix the root cause

Kelby settled this on 2026-08-22: **always fix the root cause, never the symptom.**

A workaround leaves in place the shape that produced the bug, so the next person walks into it.
Cost is not a reason to pre-filter the real fix out of the options — a schema change, a
production re-baseline, or a backup-and-migrate sequence is work Kelby will authorize, and the
call is his to make, not yours to make quietly by only offering the cheap path.

When you find a defect, say what the underlying cause is, and lead with the fix for that. Name
the real cost honestly — backups, re-baselines, manifest updates, live `:8091` steps — but do not
recommend the contained patch on the grounds that it is smaller or safer.

Ask what let the bug exist, not just what the bug is. A missing timestamp is a bug; the missing
seam that allowed one twin to lack it is the root cause. Fix that one.

## Commands

### Server gate — one command, always run before you claim done

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
```

Temp PocketBase on port 18091, pack-twin checks, the jscpd duplication gate, the explicit node
test list, coverage floor, collection-rule audit. Prints one `PASS  migrations N/N  collections
N/N ruled  assertions N/N  coverage line … branch …  clones N` line. Floor **99% line / 94% branch** (branch on the deterministic merge, see the coverage-floor
section above) over the generated include
list (Phase 0 step 0.11 done). Fails closed if it cannot parse TAP or the `all files` row.
Logs stay in `_verify\` on failure; that directory is deleted on success.

### One test file

```powershell
node --test host/tests/timeline/timeline.test.js
```

Integration tests need a live PocketBase and `TP_URL`, `TP_ADMIN_EMAIL`, `TP_ADMIN_PASSWORD`.
Pure tests (`host/tests/reminders/evaluate.test.js`, `host/tests/entry/`, `host/tests/cash/cash_planner.test.js`)
run with no server.

**When you add a test file, add it to the explicit list in `tools/verify.ps1`.** The gate does
not glob `host/tests/**` on purpose.

### A local PocketBase, and the one spin-up

`host/tools/pb-local.ps1` holds the PocketBase serve-and-wait block **once**, as
`Start-LocalPocketBase`. `tools/verify.ps1`, `host/tools/run-local.ps1` and — since 2026-08-25 —
`host/tools/restore-rehearsal.ps1` are all thin callers; there is **no third copy** any more. The
rehearsal's two real deltas are parameters with the existing callers' defaults: `-HealthAttempts`
(60; the rehearsal passes 80, a restored production copy being slower to open) and `-SkipSuperuser`.

`-SkipSuperuser` is load-bearing and its absence fails **silently**: omit it and the upsert writes
into `_superusers` in the served scratch copy, which is not one of the 34 collections in the
depth-4 manifest, so every count and every `ids_sha256` still matches and the rehearsal prints PASS
while asserting a database it had just written to. The guard is therefore a **positive** assertion
that the script passes `-SkipSuperuser`.

`jscpd` does not read PowerShell, so `host/tests/tools/local_instance.test.js` is the whole gate against
a fourth copy. It is a **recursive** sweep of every `.ps1` under `host/tools/` (it was non-recursive, so
a copy in any of the four subdirectories — exactly where a walk provider or lib helper lands — was
invisible to the guard it exists for), matched on markers a copy cannot evade (`--hooksDir`
unquoted, `HasExited`), with a cited allowlist that must still name a file on disk.

Run a pipeline tool against the local instance:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\host\tools\run-local.ps1 -Command 'node host/tools/walk-review.mjs --list'
```

`host/tools/seed-local-trip.mjs` bootstraps the Escape trip; `seed-escape-timeline.mjs` alone cannot,
because it resolves the trip by reservation and exits when none exists. The data directory is
`_local/`, gitignored and disposable; deleting it changes every row id on the next seed.

### Client gate

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify-ui.ps1
```

Fails closed on the first step that fails: no-network greps; `tst_artwork_channel_env.ps1`;
fixture label; artwork and captions manifests; asset names in `client/CMakeLists.txt`;
`word_budget_check.py` and `contrast_check.py`; Ninja configure/build and `all_qmllint`;
`ctest`; line-coverage floor (MSVC reports no branch number). Keep it separate from
`tools\verify.ps1`.

### Production probe

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\host\tools\verify-prod.ps1 -Url http://100.102.12.105:8091 -ManifestPath docs/phase-a-depth5-2026-08-25.md
```

Read-only superuser probe against live `:8091`. Asserts rules vs `RULES`, row counts and id hashes
vs `docs/phase-a-depth5-2026-08-25.md` — the current manifest, taken after `016` reached
production, superseding `docs/phase-a-depth4-2026-08-25.md` and the earlier depths (kept, marked
superseded). Depth 5 pins 35 collections, three of them `append-only` (`notice_log`,
`artworks`, `captions`). `checkins` is pinned and empty. The Growth column is cross-checked
against `host/tools/lib/append-only.mjs`, so a hand-edited manifest cannot silence its own gate.
No canary write.

**A collection carries a growth class, and it lives in code.** `host/tools/lib/append-only.mjs` is the
one home: `notice_log`, `artworks` and `captions` are `append-only`, everything else is `pinned`.
The class comes from a write-site census — a create site and no delete site anywhere under
`host/tools/` or `host/pb_hooks/` — and `host/tests/tools/append_only_table.test.js` fails the gate if a delete
site ever appears, or if the table and the **newest** manifest on disk (depth 5 today) disagree in
either direction; a further guard fails if that test or `host/tools/restore-rehearsal.ps1` still points
at an older depth than the newest `docs/phase-a-depth*.md`, so neither pointer can lag. That
census is **file-scoped**, because neither real delete idiom names its collection on the delete
line: a tool binds the collection first (`const log = pb.collection("notice_log")` …
`log.delete(id)`) and a hook deletes the record object (`app.delete(existingRec)`). The first cut
required the name and `.delete(` on the *same source line*, which a working `notice_log` purge tool
passes 4/4. `append-only.mjs`'s `deleteOffenders` now flags any file that both names an append-only
collection and calls delete, comments stripped, with `DELETE_ALLOW` for a cited exemption (empty
today) and a rot check that an allowlisted file still deletes. The
generator stamps the class into the manifest's fourth `Growth` column and the probe cross-checks it,
so a hand-edited manifest cannot declare a pinned collection append-only. A manifest may only make
an assertion *stricter* than the table says, never looser, which is why a legacy three-column
manifest (depth 2) still parses: an absent `Growth` cell means `pinned`.

**Append-only is not a skip.** For those three, the manifest's `count` and `ids_sha256` are read as
the **baseline prefix** — the `count` oldest rows by `(created, id)`, which are exactly the rows the
capture saw — and are still asserted exactly, plus a floor that the live total never falls below the
baseline count. A deleted baseline row still fails, as `collection notice_log baseline rows 129 !=
130 (row deleted)`. What it no longer does is go red because production delivered a notice, which is
what `FAIL  collection notice_log count 142 != 130` was. The PASS line names the relaxation so it is
never silent: `PASS  rules 33/33  counts 33/33  growth 3 append-only  unique-index
idx_tasks_concern`.

**The prefix is cardinality, never a wall-clock cutoff.** The first cut of this carried a
`Baseline cutoff` metadata row, stamped as the capture *date* plus `23:59:59.999Z`, and asked the
server for `created <= cutoff`. That reinterprets a snapshot taken at some instant on 08-23 as the
prefix at the end of 08-23, so the first notice delivered later that same day counts as a baseline
row and the probe reports `baseline rows 131 != 130 (row deleted)` for a row nothing deleted. A
cutoff has to be measured at the instant of capture, cannot be recovered afterwards, and is wrong in
the other direction too if it lands early. Cardinality has no instant to get wrong: every row
appended after the capture is younger than every captured row, so the oldest N *are* the captured N
unless one was deleted. `(created, id)` is a total order because ids are unique. Known blind spot,
unchanged: deleting a row created *after* the capture and appending a replacement is invisible to a
stateless probe; only a re-baseline narrows it.

It cannot see fields, so it never proved autodate landed by itself — `compareRules` reads only the
five rule keys and `compareCounts` only `count` + `ids_sha256` (plus, for an append-only collection,
the same pair over the baseline prefix). Adding `created`/`updated` moved
**no rule string and no id hash**, which is exactly what the 2026-08-23 migration run showed: all
31 pre-existing collections identical in both count and `ids_sha256` before and after. That is how
the safety check was read as "schema changed, data did not" rather than as proof the schema
changed at all — the schema half was confirmed separately, by reading fields off the live capture.
`docs/autodate-migration-runbook.md` (now EXECUTED) owns that sequence, including the re-baseline
that produced the depth-3 manifest.

### Client build by hand

```bat
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=amd64
cmake -S . -B _work/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/msvc2022_64
cmake --build _work/build --config Release
app\tools\launch.ps1
```

Qt kit is `C:\Qt\6.11.1\msvc2022_64`. Language standard is C++20 (same kit as `D:\Projects\Diet`
so the two apps can share static C++ libraries). Note a kit switch in `client/README.md`.
`TripPlannerApp.exe --page leaveby` opens the look-lock page. **Ctrl+T** cycles skins.
Do not double-click the exe; use `app/tools/launch.ps1`.

Android package proof: `app/tools/build-android.ps1` (Phase P, wave 1 done).

### Production instance (SERVER-2019)

Path `Z:\Dad\Coding\TripPlanner\pb\`, port **8091** over Tailscale only (`100.102.12.105:8091`).
Port 8090 is Health Tracker — do not touch it. Ops entry points are
`register-and-start.ps1` (add `-Restart` after a hook deploy) and `check-foundation.ps1`.

**Fully deployed and at migration `016` as of 2026-08-25.** All 16 migrations in
`host/pb_migrations/` are applied and the wired hook set is live. Read off a live capture the same
day, not from memory:

- **35 user collections**. `walks` is T1 and empty (`015_walks.js`). `checkins` is T2 and empty (`016_checkins.js`). No demo check-in rows were seeded.
- **`days` carries the seven Brief 12 ashore columns** — `arrival`, `gangway_open`, `all_aboard`,
  `tender`, `tender_out_min`, `tender_back_min`, `gangway_queue_min` (`013_day_ashore_window.js`) —
  and all nine port days carry `arrival=08:00`, `gangway_open=08:00`, `all_aboard=16:30` after the
  seed re-run. The eight non-port days (embark, disembark, six sea days) carry them empty, which is
  correct: the columns are optional and only a port day has a call window.
- **`occasions` carries `eyebrow` and `detail`** (`014_occasion_display_fields.js`).
- Row counts: `days` 17, `occasions` 78, `tasks` 19, `notice_log` 154, `artworks` 88,
  `captions` 17 (all 17 `requested`), `walks` 0, `checkins` 0.
- `/api/health` returns `{"message":"API is healthy.","code":200}`. The only level-4 entries in
  `/api/logs` are `[recordAuthResponse] Failed to send login alert`. No SMTP is configured, so
  **every** superuser auth-with-password appends one — the deploy, the seed re-run, and each
  read-only capture included, which is why 2026-08-25 entries run right up to the latest probe
  (2026-08-25 11:05:00Z, 11:06:18Z, 11:07:38Z and later). They are not evidence of a fault and
  they do not predate the deploy. The assertion this record makes is narrower and holds:
  **no hook load error appears at any level**. The only other level>=4 rows are level-8
  request-error entries (`GET /`, `HEAD /`, and a few 2026-08-21 artwork/caption calls).

**Two rollback points, both native PocketBase backups**, listed live from `/api/backups`:

| Key | Bytes | Taken |
|---|---|---|
| `pre-012-autodate-2026-08-23.zip` | 223,187,457 | 2026-08-23 09:40:28Z |
| `pre-013-ashore-2026-08-25.zip` | 223,190,982 | 2026-08-25 10:32:01Z |
| `pre-016-checkins-2026-08-25.zip` | 223,202,252 | 2026-08-26 03:07:10Z |

Restoring either is a `pb_data` restore, never `migrate down` (A.3).

Current content manifest: `docs/phase-a-depth5-2026-08-25.md` (35 collections, three of them
`append-only`). **Deploy order is now in `docs/SESSION-HANDOFF-2026-08-25.md` §2 and it is not the
2026-08-24 order** — hooks that assert their schema cannot serve before the migration that creates
it, so migrations apply through `node host/tools/migrate-up.mjs` with a libs-only `pb_hooks`, and the
restart is no longer the migration event.

## Server architecture

Git source is `host/` (`host/pb_migrations/`, `host/pb_hooks/`, `host/tools/`). Inner `pb_*`
names stay. Production copy dest remains `Z:\Dad\Coding\TripPlanner\pb\`. Paths below that
say `pb/` or `tools/` mean those Host paths unless they are the production dest.

**Schema is code.** `host/pb_migrations/` is the only place collections and API rules are defined.

- `001_access_spine.js` — `users` (with `visible_peers`) and `scopes` only.
- `host/pb_hooks/collection_rules.js` — `RULES`, `TEMPLATE_OF`, `define()` and
  `applyTemplate()`. Templates **T1–T7** map to access-control-contract §4. Add a collection by
  calling `define()`, never by hand-writing rules; MOVE one by calling `applyTemplate()`, never
  by writing the five strings again. `TEMPLATE_OF` is the one home for what template a
  collection carries after every migration — a regex over the `define()` calls reports the
  template a collection was BORN with, and `devices` and `conflicts` both moved.
- `002_collections.js` — remaining Brief 01 collections, including `devices`, via `define()`.
- `003_reminders.js` — document watches, task reminder fields, `push_tokens`, `notice_log`.
- `004`–`008` — delivery, entry requirements, unique concern key, cash, timeline fields.
- `009_packing_plans.js` — `packing_plans` (Brief 07).
- `010_artworks.js` — `artworks` (Brief 08).
- `011_captions.js` — `captions` (Brief 09). Unique index covers pending rows only, so a
  last-good approved caption may sit beside a refresh.
- `012_autodate.js` — the autodate repair. Forward-only. Names all 32 collections it must
  reach — every collection except the built-in `users` — and resolves each **by name**, never by
  a generated id; uses `fields.add`, never positional
  `addAt`; skips any collection that already carries `created` (a guard for a dev tree that has
  already run `012`, not for production — the live capture on 2026-08-23 proved production's
  `artworks` had never been patched by the retired `1786677406_updated_artworks.js`; that
  migration never reached `:8091`, and `012` added `created`/`updated` to `artworks` there like
  every other collection); then backfills `created = updated = '1970-01-01 00:00:00.000Z'`
  where `created = ''`. PocketBase adds an autodate column as `TEXT DEFAULT '' NOT NULL` and does
  not backfill, so without that sentinel every legacy row would still tie on exactly the data that
  had the bug. `down()` is a deliberate documented no-op: rollback is a `pb_data` restore (A.3).
  The machine-named `1786677406_updated_artworks.js` is deleted (A.4, C25). **Applied to
  production 2026-08-23** — see "Production instance" below.
- `013_day_ashore_window.js` — seven optional `days` call-window columns (Brief 12). **Applied to
  production 2026-08-25.**
- `014_occasion_display_fields.js` — `occasions.eyebrow` / `occasions.detail` (Brief 11).
  **Applied to production 2026-08-25.**
- `015_walks.js` — the `walks` collection (T1), the 34th. Walk and taxi minutes, port details,
  status, generation provenance, lease tracking, review notes. **Applied to production 2026-08-25**
  in the same run as `013` and `014`, not as a later ops step. The collection is live and **empty**;
  populating it is a deliberate `host/tools/walk-request.mjs` pass that has not been run.
- `016_checkins.js` — the `checkins` collection (T2), the 35th. Opt-in leave-by group state
  (Brief 14). **Applied to production 2026-08-25.** Empty on purpose. No demo rows.
- `017`–`019` — face enrollment, likeness consent, the structured quota target. Tree-only.
- `020_phase1_schema.js` — **TDD Phase 1's whole migration wave** (steps 1.3, 1.4, 1.6, 1.7,
  1.10, 1.11, 1.12, 1.16, 1.18, 1.19, 1.20 and the 1.2 rev/contested tail). Eight new
  collections (`invites`, `published_media`, `album_exclusions`, `backup_targets`, `claims`,
  `ships`, `decks`, `cabins`), the two template moves (`devices` → T7, `conflicts` → T6),
  `rev` and `contested_fields` on the discovered synced set, `notice_log.task` optional beside
  a `conflict` subject, licensing on `sources`, `facts.source` multi, `items.state` →
  `packing_plans.item_states`, and the delete outcome of every relation applied from
  `delete_outcomes.js`. **Tree-only.** Applying it to `:8091` is Kelby's.

`define()` in `collection_rules.js` owns the `TIMESTAMPS` pair for every template, appended in
tail position by `timestampFields()`. `001_access_spine.js` appends the same pair to the
hand-built `scopes`, the one collection `define()` cannot reach. Do not hand-write an autodate
field on a collection again — that is what produced the caption defect.

PocketBase 0.39 multi-relation rules need `.id ?=` (`members.id ?= @request.auth.id`). The bare
form used in contract prose matches zero rows.

**Hooks split pure from wired.** `*_lib.js` holds pure functions (unit-tested directly).
`*.pb.js` registers PocketBase callbacks and stays thin. Load a lib inside the callback with
``require(`${__hooks}/scope_lib.js`)``, not at module top level.

**Scope denormalization is discovered, not listed.** `denorm.pb.js` applies to any collection
that has a `scope` field. `catalog.js` holds five tables:

- `PARENT_OF` — child field → parent collection, so scope copies down.
- `AFTER_WRITE` — collection → check function name.
- `ARTWORK_OF` — subject collection → facts, roles, subject key, style, plus the engine slots
  `project`, `dirtyOn`, `context`, `composition`, and `parent`. Size comes from the style-pack
  role, not from this table. `dirtyOn` is a **third list**; never default it to `facts`.
- `CAPTION_OF` — subject collection → facts, occasion facts, roles, subject key, voice, plus
  `sources` (the trip-wide reads behind the K23 envelope, each carrying its own `onMissing`
  policy) and `dirtySignals` (an occasion write dirties its parent day's caption, K27).
  Captions are day-keyed, artwork is stop-keyed. Do not merge the two **tables** (Brief 09
  K5/K9) — the keying genuinely differs. That is a statement about these two descriptor
  tables only, and it never was license to duplicate the code that reads them: one engine now
  reads both. `contract.assertCatalogTable` refuses to boot if a new row omits a required slot.
- `WALK_OF` — subject collection (`days` only) → the walk method resolution, subject key
  `["country","port_name"]` and a `dirtyOn` of `["country","port_name"]`, **not** `facts`, which is
  what stops a Brief 12 ashore-time edit churning the walk row.

Add a feature check by naming it in `AFTER_WRITE`, not by branching in denorm. **Every** check
body lives in `after_write_lib.js` — Brief 01–05 as much as 07–09 — and the name is routed to it
by `host/pb_hooks/dispatch/after_write.js`, the Plane 2 engine (§6.2, gap S3 closed). Register a new
check there, never in `scope_lib.js`. Add a subject type by naming it in `ARTWORK_OF`,
`CAPTION_OF` or `WALK_OF`. Do not add `artworks`, `captions` or `walks` to `PARENT_OF`.

**The kernel runs on model hooks, not on the request (C1, C24 closed, Phase 1 step 1.1).**
`denorm.pb.js` registers `onRecordCreate`, `onRecordUpdate` and `onRecordDelete`, which fire for
`app.save()` and `app.delete()` as well as for HTTP. A delete is a write. The two levels are
disjoint, never layered, so nothing runs twice:

| Level | Owns |
|---|---|
| model (`onRecordCreate` / `Update` / `Delete`) | scope derivation and "scope is required", scope immutability, the `created_by` restore, delete admission, AFTER_WRITE |
| request (`onRecord*Request`) | only what needs a requester: the `created_by` stamp, the membership check, the superuser-must-name-an-author rule |

The split is forced, not chosen: `core.RecordEvent` carries `app`, `context`, `record` and `type`
— no `auth`, no `hasSuperuserAuth()`, no `requestInfo()`, no `collection`. A model hook reads its
collection through `record.collection()` (`scope_lib.kernelCollection`); `e.collection.name` raises
on every `app.save()`. `host/tests/access/kernel_single_run.test.js` counts invocations so a check
cannot quietly acquire a second call site. `scope_lib.js` is Plane 1 only now: membership,
visibility, stamping, immutability, delete admission.

Scope is immutable after create, including for the superuser. Superuser is break-glass for seed,
not a second access model.

**Curated packs are twinned.** Entry rules, cash defaults, packing climate, artwork styles,
caption facts, caption voice, and walk methods exist as JSON under `kit/data/*/packs/` (source of
truth) and as a JS twin under `host/pb_hooks/*_pack.js`. The gate runs `sync-entry-pack.mjs`,
`sync-cash-defaults.mjs`, `sync-packing-climate.mjs`, `sync-artwork-styles.mjs`,
`sync-caption-facts.mjs`, `sync-caption-voice.mjs`, and `sync-walk-methods.mjs`. Shared helpers:
`host/tools/sync-pack-twin.mjs`. Use `--write` after editing the JSON.

`kit/data/walk_methods/packs/2026.08.1.json` is the one that carries **data as well as constants**: a
`berths` table of nine reconciled berth/town-centre coordinate pairs, keyed on the seed's verbatim
`country` and `port_name`. That is deliberate — the coordinates belong inside the pipeline's own
versioned, twinned, gated pack, never in a provider body. `sync-walk-methods.mjs` validates it:
constants positive and whole, a tender policy of `exclude` or `allowance` with at least one minute,
every berth row declaring `tender` as a boolean and a required enumerated `confidence`, four
in-range coordinates, no duplicate key, and `checkSharedTerms` refusing a pack whose two methods
word a shared term two ways.

**Artwork and caption pipelines share one shape. Enqueue is one engine; the tools CLI layer is now
partial-unify, not hand-copied.** Request tool enqueues, worker leases and renders, review tool
approves, export tool writes the client bundle. The lease/claim/reclaim/token engine, the queue
skeleton, the review CLI parse/summarize/dispatch, and the export `pickPublishSet` /
`nextBundleVersion` / atomic manifest write live once each, in `host/tools/asset-lease-lib.mjs`,
`host/tools/asset-review-lib.mjs`, and `host/tools/asset-export-lib.mjs`; `host/tools/caption-hooks.mjs` mirrors
`host/tools/artwork-hooks.mjs` for hook-loading boilerplate — every caption tool loads its hook
modules through it, including `packing_climate_pack.js` for the offline Escape batch.
`host/tools/artwork-*-lib.mjs` and
`host/tools/caption-*-lib.mjs` re-export from those shared modules rather than each holding their own
copy, and their `processQueue` / `reviewCommand` are adapters over `runQueue` /
`makeReviewCommand` rather than second copies of the claim protocol and the review dispatch. What stays separate, deliberately, because the asset physics genuinely differ: artwork's
single-attempt render + binary `attachFile` vs caption's `generateLoop` (multi-attempt,
live-facts restamp, `--hold`, K25/K26); `planExport` vs `planCaptionExport`; providers under
`host/tools/artwork-providers/` and `host/tools/caption-providers/`. Hook-side prompt libraries stay
separate on purpose too (Brief 09 K7): `artwork_prompt_lib.js`, `caption_lib.js`.
Wired: `artwork.pb.js`, `caption.pb.js`, `derive.pb.js`.

**Walks are the third asset type on that same shape, and the third member proved the shape holds.**
`walk-request`, `walk-worker` and `walk-review` are adapters — no walk tool holds its own
`createRequire`, its own claim protocol or its own review dispatch — and
`host/tests/tools/twin_parity.test.js` was generalized from hard-coded pairwise to n-way `GROUPS` with
per-**pair** `DIVERGENT` keys **before** any walk tool was written. `host/tools/provider-registry.mjs`'s
`makeRegistry({providers})` now backs all three registries; artwork and caption were refactored onto
it, so adding the third asset type made the existing two smaller. Providers stay per-asset:
`host/tools/walk-providers/geodesic.mjs` (the default) over the pure `host/tools/walk-geo-lib.mjs`, with
`ollama-local.mjs` kept registered as a second opinion and selected by nobody.

**Both artwork and caption enqueue are on the engine.** `host/pb_hooks/pipeline/` holds
`contract.js`, `descriptors.js`, `resolve.js`, `load.js`, `coalesce.js`, `context.js`, and
`enqueue.js`, and `derive.pb.js` is the one wired half for every subject type and every asset
type. `ARTWORK_DESCRIPTOR`, `CAPTION_DESCRIPTOR` and `WALK_DESCRIPTOR` all drive `enqueue.runAll`.
`WALK_DESCRIPTOR` needed **no new engine slot**: sea days and the embark/disembark days drop out on
the existing truthiness gate, `requiredValues ["trip","port_name","country","all_aboard"]`, because
`ashoreDefFor` writes `all_aboard` only for kind `port`.
`contract.assertAgainstSchema` turns a descriptor that promises a field its collection lacks into
a boot failure — that is the autodate class.

Everything Brief 09 needs that Brief 08 does not is a descriptor slot or a catalog slot, never a
branch: `partitionField` (the trip that narrows a repeating date key, K6), `liveStatuses` /
`lastGoodStatuses` (pending only, so last-good coexists with a refresh, K25), `coalescePolicy`
(`restamp-and-supersede` against artwork's `skip-if-live`), `contextShape: "envelope"` with
`CAPTION_OF.days.sources` (the trip-wide snapshot, K23), `snapshotField`, and
`CAPTION_OF.days.dirtySignals` (an occasion write dirties its parent day's caption, K27 — an
occasion is never a caption subject of its own).

**Why the engine exists — Kelby's ruling of 2026-08-22 stands.** Before it, nothing structural
forced the two sides to stay in step, so they drifted, and the drift was silent. Kelby ruled that
this was a DRY failure caused by a missing seam, not acceptable symmetry. The principle has not
changed; only the tense has. Hand-copying one pipeline into the other is still forbidden, and the
seam is now `pipeline/`, so a new copy has no excuse.

The proof was a shipped bug, and production carried it until 2026-08-23. `artworks` got
`created`/`updated` autodate fields; `captions` did not, because the copy was incomplete and no
check caught it. Caption comparators sort on those fields, every comparison ties, a stale
published row beats a freshly regenerated one, and **captions never republish**, with no error.
The tests passed only because their fixtures fabricated the missing fields.
`host/tests/schema/row_shape.js` now refuses a fixture key that the replayed migrations do not
declare, so a fixture cannot invent a field again. `012_autodate.js` fixed the schema in the
tree; **Claude Code applied `012` to `:8091` on 2026-08-23** (in session, not via the runbook), so the
bug is fixed in production too — `captions` there now carries `created`/`updated` like every
other collection.

The other half of that bug — gap C46, the comparators had no deterministic tiebreak — is now
**closed in the tree** too. `host/tools/lib/row-order.mjs` holds `byFifo` (`created` asc + `id` asc)
and `byRecency` (`created` desc + `id` desc), keyed on `created` and never on
`updated || created`, because the exporter's own status writes bump `updated`. The "two call
sites" this section used to cite was wrong: Phase 2.4 authored `pickRequested` in
`host/tools/asset-lease-lib.mjs` and `pickPublishSet` in `host/tools/asset-export-lib.mjs` but nothing
under `host/tools/` imported them — only tests did — so `host/tools/artwork-worker-lib.mjs`,
`host/tools/caption-worker-lib.mjs`, `host/tools/export-artwork-bundle-lib.mjs`, and
`host/tools/export-caption-bundle-lib.mjs` still held their own unordered copies, and production ran
those. The real count was six, not two. All four twins are now thin adapters over the shared
engine, so there is one comparator per direction. A sweep for the same class found four more
sites with no cited tiebreak: `host/tools/artwork-request-lib.mjs` picked the highest-`attempt` prior
row with `[0]` and nothing to break a tie between rows that share an attempt number (routine on
a retry chain), and three day sorts ordered on `date` alone (`caption_lib.js` seaRun,
`timeline_lib.js` buildTripTimeline, `entry_rules_lib.js` resolveRegimeVisits). All four now
carry an `id` final tiebreak. `host/tests/schema/comparator_fields.test.js` gained a third assertion —
every comparator bound to a collection must read `id`, or carry a cited `totalOrder` exemption
saying why a tie is impossible — so this defect class is a gate failure now, not a doc row. The
fix reached production the same way `012_autodate.js` did, through
`docs/autodate-migration-runbook.md` (executed 2026-08-23) — legacy rows there now carry
`created` for the comparator to key on, so a legacy-vs-legacy tie resolves on `id` instead of
tying, and a caption regenerated now beats a stale published row.

The fix for the duplication is `docs/tdd-01-architecture.md` §6.3, *one engine, N descriptors*,
tracked as invariant
**I3**. The subject-level half is **closed**: `days_artwork_lib.js` and `occasions_artwork_lib.js`
(~81% identical) and both `.pb.js` wrappers are gone, and `artwork.pb.js` no longer branches on
the subject collection. The four occasions-only pieces became catalog data —
`loadDayRow` → `spec.parent` + `load.loadParent`, `promptLib.getUniqueID` →
`resolve.valueOf(row, "id")` for every subject, `enrichOccasionFromDay` → `spec.parent.merge` +
`load.mergeParent`, `contextFromOccasion` → `contextFromSubject(row, spec)` reading
`spec.context` and `spec.composition`.

The asset-level half is **closed** too: `days_caption_lib.js`, `days_caption.pb.js` and
`occasions_caption.pb.js` are gone. `caption.pb.js`'s create-request path shares the engine's
projection and context envelope, and `host/tools/caption-request-lib.mjs` makes its coalescing decision
with `pipeline/coalesce.js` and `CAPTION_DESCRIPTOR`, so the tool and the hook cannot disagree.
Three structural guards keep it that way (`host/tests/artwork/days_request.test.js`): no per-subject
enqueue library exists on either side, exactly one `.pb.js` registers after-success derivation,
and no hook or tool requires a `*_artwork_lib` / `*_caption_lib`.

**The tools/ CLI layer is closed too, as of Phase 2.4 — partial unify, not full merge.** The state
machine and plumbing are shared (`asset-lease-lib.mjs`, `asset-review-lib.mjs`,
`asset-export-lib.mjs`, `caption-hooks.mjs`); the asset physics stay separate by design (see
above). `host/tests/tools/twin_parity.test.js` is the structural gate: for each pair it computes the
intersection of exported names and requires every shared name to be the *same function object*
or to sit in a cited `DIVERGENT` allowlist; a dead allowlist entry (naming an export that no
longer exists on both twins) fails too, so the list cannot rot. A real bug fell out of the work:
caption's `writeManifest` used a plain `writeFileSync` where artwork used tmp-then-rename, so an
interrupted caption export could leave a truncated manifest; both now route through
`asset-export-lib.mjs`'s `writeJsonAtomic`. The blind spot this gate has — a copy disguised by a
rename (`parseWorkerFlags` vs `parseCaptionWorkerFlags`, `--hold` is caption-only, K15) never
enters the export-name intersection — is now covered by the jscpd step below, which reads bodies
rather than names. `host/tools/register-caption-worker.ps1` exists now; both registration scripts are
thin callers of `host/tools/register-asset-worker.ps1`, and `twin_parity` asserts that neither holds its
own `Register-ScheduledTask`, trigger, settings, principal or runner write. Gap C46 above is now
closed; it is no longer a remaining item here.

**The twins are actually ON the shared modules now, and the gate runs.** Phase 2.4 wrote
`asset-lease-lib.mjs`, `asset-review-lib.mjs` and `asset-export-lib.mjs` but wired in only
`pickRequested`, `pickPublishSet` and `writeJsonAtomic` — the same "authored but nothing imported
it" shape that let C46 survive its own fix, one level out. `runQueue`, `makeReviewCommand`,
`nextBundleVersion`, `reclaimExpired`, `canLease`, `claimableFilter`, `parseParamsJson`,
`shouldContinueLoop`, `parseReviewFlags`, `summarize`, `formatSummary` and `rejectPayload` were
imported by nothing, so both workers and both review CLIs still ran their own copies of the whole
claim protocol and the whole review dispatch. Both `processQueue`s are now adapters over
`runQueue` (artwork injects the render-size preflight, the seed stamp and the single-shot
render-then-`attachFile` body; caption injects the K25 eligibility filter and `generateLoop`), and
both `reviewCommand`s are closures from `makeReviewCommand`. `leaseExpiry` stays in `DIVERGENT`
but is now an adapter, not a copy: `asset-lease-lib.leaseExpiry` takes the fallback as its third
argument, so caption passes 10 and artwork re-exports the shared 20. The six caption tools load
`caption_lib.js`, `caption_voice_pack.js`, `catalog.js` and `packing_climate_pack.js` through
`host/tools/caption-hooks.mjs`. `host/tests/tools/twin_parity.test.js` is green and is **in the gate's
`$testFiles`** — it was written, left red, and exempted in `NOT_YET_GATED`, so the drift guard was
itself un-run; that exemption is deleted. It gained a fourth assertion per pair: each twin must
import its shared engine, because a `DIVERGENT` citation otherwise excuses a whole hand-copied
body from the identity check, which is exactly the hole `leaseExpiry` sat in.

**Do not add another copy.** A new subject type is a row in `ARTWORK_OF`, `CAPTION_OF` or
`WALK_OF`, never a new `*_lib.js`; a new asset type is one descriptor. If you must touch one
side of the artwork/caption/walk group, check the others in the same change and say in your report
whether they still agree. Three of those four sentences are now enforced by the guards named
above rather than by prose — and `twin_parity` is n-way now, so a fourth asset type joins the
existing groups instead of forking them.

**The general duplication gate is wired** — `jscpd --min-lines 20 --threshold 0`,
definition-of-done item 9. `tools/verify.ps1` runs it over `host/pb_hooks` and `host/tools` right after
the pack twins, fails closed on a nonzero exit, on an unparseable clone count and on a missing
binary, and prints `clones N` on the PASS line. `jscpd` is a pinned devDependency (`5.0.16`); the
gate's `npm install` guard now checks for it too. One ignore, carrying its reason in the
script: `**/pb_hooks/*_pack.js` (generated by `sync-*.mjs --write`, already gated by
`Assert-PackTwin` — a repeated shape inside a curated pack is data). The vendored copy is
`kit/vendor/comfy-client.cjs`, outside jscpd's scan (`host/pb_hooks` and `host/tools`). Client UI
belongs to `tools/verify-ui.ps1`;
`host/tests/` is out because the artwork and caption suites are meant to be parallel.
`host/tests/tools/duplication_gate.test.js` holds the step in place — the flags, the scope, both
fail-closed paths, the PASS-line report, and a check that every ignore glob still matches a file
on disk, so the ignore list cannot rot.

The first honest run found **9 clones**, and all 9 were fixed rather than excluded:
`stableStringify` / `sha256WithBackend` / `sha256Hex` / `sha256Bytes` went to the new
`host/pb_hooks/hash_lib.js` (both prompt libs held byte-identical copies — Brief 09 K7 keeps the two
*prompt* libraries apart, it never asked for two copies of a hash function); `canApprove` became
`asset-review-lib.makeCanApprove`; both worker `main()` loops became
`artwork-cli-bootstrap.runWorkerMain` plus `logQueueResult`; six `sync-*.mjs` entry-point tails
became `sync-pack-twin.runTwinIfMain`; the two `register-*-worker.ps1` scripts became callers of
`host/tools/register-asset-worker.ps1`; and `ops-brief03-closeout.ps1` / `ops-brief07-packing.ps1` now
open with `host/tools/ops-common.ps1`'s `Connect-TripPlannerOps`.

**Deploying the hooks.** `host/tools/ops-occasions-artwork.ps1` keeps its filename but now ships the
whole wired set, including `host/pb_hooks/pipeline/`, creates that subdirectory on the destination,
and **deletes** the seven retired files there — left in place they would be a second wired half
and every subject would enqueue twice. `host/tests/tools/ops_file_list.test.js` walks the transitive
`require` closure from the wired halves and fails the gate if a reached file is not shipped, so
the list cannot go stale and brick `:8091`.

**Migrations apply before hooks ever boot.** The 2026-08-25 Walk deploy proved the old
"hooks first, then migrations, then restart" order cannot work: `pipeline/contract.js` fails
closed at boot when a descriptor names a collection the schema lacks, so serving new hooks ahead
of their migration held `:8091` down for about two and a half minutes. The order is: **stop the
service**, copy migrations and hooks, run `node host/tools/migrate-up.mjs --data <pb_data> ...` (it
migrates with a libs-only copy of `pb_hooks` it builds itself — migrations require
`collection_rules.js`, but no `*.pb.js` loads, so nothing registers and no boot contract runs; it
also fails closed on the output, because PocketBase 0.39 exits 0 on a failed migrate), then
restart with the real hooksDir. The stop step is the one this paragraph used to omit while
`docs/SESSION-HANDOFF-2026-08-25.md` step 3 carried it: SQLite in WAL mode admits a second
writer, so migrating a data dir the service still holds applies DDL under a running instance
whose collections cache stays stale until the restart. `migrate-up.mjs` no longer trusts the
order — `dataDirIsHeldOpen` renames `data.db-shm` and refuses when the rename is blocked, which
is liveness rather than mere existence (a killed server leaves `-shm` and `-wal` behind).
`host/tests/tools/migrate_up.test.js` holds the tool to a real `pocketbase.exe` run, to a live
SQLite holder, and to this paragraph naming the stop step.

**A `*.pb.js` never exports.** PocketBase executes each `*.pb.js` as a plain entry script with no
`module` defined, so a `module.exports` line throws ReferenceError at boot — Node tests never see
it, because require() wraps the same file as CommonJS. Anything a test needs to require lives in
a lib (`reminders_eval_io.js` is the evaluator body, required by `reminders.pb.js`'s cron).
`host/tests/schema/hook_entry_shape.test.js` fails the gate on any `*.pb.js` that references
`module.exports` or `exports.`.

**Absolute Escape dates live only in the seed scripts** (`host/tools/seed-escape-*.mjs`). The reminder
engine uses relative start/end prompts. Notification text is always generic — title and body are
both "Something needs your attention" — because push content is not private.

## Client architecture (Briefs 06 and 06b)

**Hard rule: design fixture, not sync.** No PocketBase, no HTTP to `:8091`, no partial sync. All
trip data comes from `client/fixtures/escape_day6.json`, loaded by `FixtureTrip` through
`FixtureRepository` / `ITripRepository`. Syncing the trip from the server is a defect (3.5/3.6).

**One exception: the artwork and caption channel.** `host/` may use `QNetwork`.
Root `CMakeLists.txt` requires the `Network` component. `TripPlannerNetwork` (Host) links
`Qt6::Network`; Feature, Client, kit, and app Core must not (`tp_forbid_network`). The
`FATAL_ERROR` in `host/CMakeLists.txt` fires on `Http`, `WebSockets`, `RemoteObjects`, and a
direct Network link on `TripPlannerHost`. `verify-ui.ps1` allows `QNetwork` under `host/`
and in `host/tests/tst_artwork_channel.cpp`. Everywhere else it still fails `QNetwork`,
`XMLHttpRequest`, `WebSocket`, `http://`, `https://`, `PocketBase`, and `:8091`.
Inside the channel it still fails a literal `:8091`, `100.102.12.105`, or `PocketBase`.

Channel classes: `AssetChannel` plus `kArtworkDescriptor` / `kCaptionDescriptor`,
`ArtworkSession`, `ArtworkCache`, `ArtworkPipelineLog`. `IAssetTransport` is the async seam;
`QNetworkArtworkTransport` is the one real implementation; tests substitute a fake.
Rendered art and captions reach the app as `client/assets/artwork/artwork_manifest.json` and
`client/assets/captions/captions_manifest.json`, both gated on sha256.

Walk minutes reach the app the same way: `client/assets/leaveby/walk_manifest.json`, written by
`host/tools/export-walk-bundle.mjs` through the shared `writeJsonAtomic`, read by `LeaveByWalkPack`.
It carries `source: "pipeline"`, nine approved ports, a per-port `sha256` and a `basis` sentence
that states the arithmetic that actually ran — both labels, the great-circle km, the route factor,
the route km, the pace and both minute counts — so a reviewer can redo it from the sentence alone.
The version lives in `bundle_version` inside the file, not in the filename, so a re-export
overwrites one path. **The placeholder `client/assets/leaveby/walk_2026.08.1.json` is deleted**; it
is not on disk, not in `CMakeLists.txt` RESOURCES, and `tst_leave_by_walk_pack.cpp` fails if either
comes back. `verify-ui.ps1` step 2d (`walk_pack_check.ps1 -TripPath`) requires a row with
`source: "pipeline"` and a non-empty `basis` for every day of kind `port` in the itinerary; nothing
in it says nine, so a tenth port call fails on its missing row. Port names are matched
**ordinally** on both sides — `QHash<QString, WalkPackEntry>` is case-sensitive and PowerShell's
`-contains` is not, so a row stamped `HALIFAX` would once have passed the gate and painted no
leave-by at all. Two itineraries, two gates: the fixture half reads `client/fixtures/escape_day6.json`
(what the look-lock screen paints), the live half keys on the server's `days.port_name` and is
covered in `host/tests/walk/export.test.js`.

Layering: `ITripRepository` (`FixtureRepository` implements it; `FixtureTrip` is the JSON
loader, not a QML type) → ViewModels (`TodayViewModel` in `features/today`, `LeaveByViewModel`
in `features/leave-by`, plain `QObject` with `Q_PROPERTY`, no Qt UI types) → QML singletons
`Today` (`TripPlanner.Today`), `LeaveBy` (`TripPlanner.LeaveBy`), and `Skin`
(`TripPlanner.Skin` in `client/qml/Theme.qml`). QML reads properties; it does not compute.

Skins come from `kit/SkinCatalogue.cpp` and are applied through the `Skin` singleton.
`client/qml/Theme.qml` holds geometry, motion, and derived alphas only.
Five skins: Programme (Journal default), Port, Deck, Night ashore, Plain.
`SkinController` persists the choice on the device. Look-lock launches force Programme.

Look-lock screenshots: `client/docs/look-lock/`. Jill's mockups: `docs/jill-review/`.

**The look-lock plates are captured by a script and gated on a fixture fingerprint.**
**It takes a `-Page` since 2026-08-31**: `leaveby` (default), `ports`, `pack`, `memories`. One
script, one page table, no copy per page. `ports-*.png` / `pack-*.png` / `memories-*.png` are on
disk, five skins each. Two things to know before touching it. The skin assertion samples a
**navy** pixel on every page, never kraft, because Port and Plain share kraft `#ffffff` and a
kraft sample cannot tell those two skins apart — which is the exact mislabelling the script
exists to prevent. And only `leaveby` writes `leaveby-fixture.json`; the tab pages paint an empty
plate off no fixture day, so a record from them would pin data their plates never showed. The
exe is resolved from repo-root `_work/build` first (what the gate builds) and only then from
`client/_work/build`, which held an Aug 26 binary predating Ports, Pack and Memories entirely.

`client/tools/capture-look-lock.ps1` replaces the prose that used to live in
`client/docs/look-lock/README.md`. It asserts which skin each capture got by reading the leave-by
page ground back (`Skin.navy`, `LeaveByScreen.qml:13`) and retries a dropped Ctrl+T instead of
absorbing it, and the same run writes `client/docs/look-lock/leaveby-fixture.json` — the record of
the data version the plates were captured beside. `tst_look_lock_plates` compares that record
against the live fixture, so editing `travelMeta` fails the client gate naming the key, the
captured value and the live one; it also drives `LeaveByViewModel` under look-lock and asserts
every recorded key reaches a painted property, with `portTitle` cited as recorded-but-unpainted and
a citation for a key that *is* painted failing too. No pixel comparison: a pixel gate fails on a
font hint and teaches everyone to ignore it. Because the record is only written beside a fresh set
of PNGs, the gate cannot be greened without re-capturing.

It exists because the plates had drifted twice over, undetected, since nothing in the build
produces a PNG. All six painted "18 min walk + buffer" after the pipeline moved Halifax to 17, and
**five of them were mislabelled, not merely stale**: `leaveby-programme` held Plain,
`leaveby-port` was a byte copy of it, `leaveby-deck` held Programme — one dropped Ctrl+T during a
hand capture, absorbed silently.

Phase P (done): YuNet, SFace, OCEC, and `probe_face.jpg` under `app/assets/models/`.
`FaceProbe.cpp` is Android-only, not in `TripPlannerCore`. ONNX Runtime zip does not enter
the tree; CMake pin is `1.21.0`.

Qt tests live with their owner (`features/*/tests`, `client/tests`, `host/tests`,
`kit/tests`, `app/tests`), built into `_work/build-tests/` and run by `ctest`.
`TpPropertySweep.h` and `TpNoModalDialogs.h` are shared harness headers in `kit/tests`.

## Conventions

- `tools/verify.ps1` is **ASCII only**. Windows PowerShell 5.1 reads the BOM-less file as ANSI, so
  a UTF-8 em dash breaks parsing.
- Word budget and contrast are enforced gates for client text and color, not style advice. Read
  `client/tools/word_budget_check.py` and `contrast_check.py` before you write UI strings or palettes.
- Node tests use the built-in `node:test` runner. There is no other test framework.
- The FCM service account sits at `host/firebase-service-account.json` and is gitignored.
