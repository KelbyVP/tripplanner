# Session handoff 2026-08-31 — Brief 16 Ports (uncommitted) on Brief 15

Give the next session this file. Do not deploy. Do not push. Do not open a PR unless Kelby says so.

`docs/SESSION-HANDOFF-2026-08-30.md` is the PR 4 stamp (CameraView + stills). The first 2026-08-31 stamp below (PRs 5–10, tip `bf8bdee`) stays as the Brief 15 product close. This file then records the `36b0bb76` capture review-fix loop, then **Brief 16 Ports** (working tree, not committed). Dated `SESSION-HANDOFF-2026-08-23` through `08-30` stay historical. Root `handoff.md` is kelby-mode council, **not** this product path. `docs/keel-leftover-map.json` already `allow`s that untracked root file so keel-check does not fail; do not stage `handoff.md`.

## Where you are

Repo `D:\projects\tripplanner`. Branch `brief-14/group-positions`, **ahead of origin** (PRs 5–10 plus the `36b0bb76` stack). Origin already holds PR 4 `07bfdf9`. Brief 16 is **in the working tree, not committed**. Do not push.

```
## brief-14/group-positions...origin/brief-14/group-positions [ahead 32]
?? handoff.md
0cbd6c6 Merge PR 8 test split onto the capture review-fix tip.
```

| What | State |
| --- | --- |
| Work | Brief 15 PRs 5–10 plus execute-plan `36b0bb76` PRs 1–8, tip `0cbd6c6` / `efac1a7`. Brief 16 Ports **uncommitted** on that tip. |
| Also local | PR 1–4 already on origin at `07bfdf9`. |
| Origin tip | `07bfdf9` Record Brief 15 PR 4 CameraView on the 2026-08-30 handoff. |
| This file | Records Brief 16 as built locally. Confirm with `git status` — Ports files are unstaged. |
| Production | Still `:8091` at `Z:\Dad\Coding\TripPlanner\pb\`. Copy dest unchanged. Do not restart/deploy. Migration `017_face_enrollment.js` is **in the tree only**. |

`master` is still `38f86e6`. No GitHub PR for this branch. Ignore draft GitHub PRs 25–33.

## Capture review-fix loop (`36b0bb76`) — closed

Grok plan `36b0bb76` (design `f4f80a1c`). Eight execute-plan PRs, each independently reviewed to Open: 0, then stacked. Fast-forwarded onto `brief-14/group-positions` from `bf8bdee` (that commit is an ancestor; 0 unique on the product side). Not pushed.

| PR | Branch tip (before stack merge) | Review |
| --- | --- | --- |
| 1 ScanOffer per member | `33a57f2` | 0 open |
| 2 One EXIF / ORT / commitFile | `9291e93` | 0 open |
| 3 MediaTake harvest | `da1894b` | 0 open |
| 4 DayShortlist on ScanOffer | `c0d60a8` | 0 open |
| 5 CaptureSession / ScanSession | `0255382` | 0 open |
| 6 Composition root | `d3755be` | 0 open (re-review) |
| 7 Speech path, metadata enumerate, face skip | `d8ec9a6` | 0 open (re-review 2) |
| 8 Split 1k test files | `ae1688f` | 0 open (re-review) |

PR 8 merged `--no-ff` onto PR 7 as `0cbd6c6`. `d3755be` and `ae1688f` are both ancestors.

Client gate on the stacked tip (worktree matching ctest + OpenCppCoverage; `verify-ui.ps1` start-menu-shortcut still looks for `client\_work\build` inside a `_work` checkout — do not edit `repair-start-menu-shortcut.ps1`):

```
PASS verify-ui tests 67/67 coverage line 99.04 floor 99 branch n/a (MSVC reports no branch number)
```

Held from that loop:

- `LibraryScan::open` does not enumerate while `trip.days` is empty. `TodayViewModel::notifyAll` plants `tripWindowFrom(m_repo->days())` through `setTripWindow`; the first non-empty window opens scan. Fixture `days().size()==17`.
- `wireProduction` in `app/main.cpp` plants no `Fake*`. Null speech backend when `available()` is false.
- Folder enumerate reads a 256 KiB prefix. JPEG uses `parseJpegExif`. Video stamps `dateTakenMs` only for V1–V3 and stores that `MediaInstant` on `prefixInstant`; boxless files bind V5 mtime, not V4 `forceNeedsDay`. Bytes stay empty until `loadBytes` / approve.
- `FaceIndex` remembers zero-face captures in `m_seenCaptures`; a second `indexVisible` does not reopen them.
- Client must not link `Qt6::Multimedia` (`target_link_libraries(TripPlannerClient …)` after stripping `#` comments). QML `DEPENDENCIES QtMultimedia` is allowed. `QtMediaSource.cpp` stays off Client.
- `tst_ashore_window` skip is repo-relative, not a raw `\_work\` path match.
- PR 8 is test-only. `bareSessionPublishesZeroRankedOffers` stays on `tst_capture_session.cpp`.

## Brief 15 — all ten live PRs built

PR 0 remains struck (Phase P). PRs 1–4 were already on the 08-30 handoff. This session built 5–10.

| PR | Commits | Gate (quoted from the run that closed it) |
| --- | --- | --- |
| 5 video | `392fd58` `fcc51f6` | `PASS verify-ui  tests 48/48  coverage line 99.08 floor 99` |
| 6 faces | `5efe04e` `070b4c3` | client `51/51` line 99.1; server `PASS  migrations 17/17  collections 35/35 ruled  assertions 2417/2417  coverage line 99.63 branch 95.31  clones 0` |
| 7 speech | `1256024` `09b9208` | `PASS verify-ui  tests 53/53  coverage line 99.09 floor 99` |
| 8 import | `602d469` `ae500d0` `806a7a6` | `PASS verify-ui  tests 54/54  coverage line 99.01 floor 99` |
| 9 scan | `b6b0ad5` `3f10071` | `PASS verify-ui  tests 59/59  coverage line 99.07 floor 99` |
| 10 clocks | `e6b75bf` `fccdde9` `87d53c5` `4d520e7` | `PASS verify-ui  tests 61/61  coverage line 99 floor 99` |

Each PR: TDD first-red, implementer, independent review, fix until Open: 0. Reviews in `_work/brief-15-prN-review.md`.

Locked orchestrator decision: the brief named the face migration `015_face_enrollment.js`. `015_walks.js` and `016_checkins.js` already exist. The tree has **`017_face_enrollment.js`**. Do not reuse 015.

## Shipped this session (keep true)

- **PR 5.** `QtMediaSource::start(Video)` 1080p60 HEVC else H.264, AAC, 180 s cap, poster JPEG + `duration_ms`, hold-to-video on CameraView, `CaptureStorage` K24. `cameraOpen` stays through `recording`/`saving`. Video stills fill poster only (never harvest JPEG as `video/mp4`). Offscreen fail-closed. No 4K. No Settings.
- **PR 6.** `EnrollmentPhoto` ≠ capture. Five vectors, not averaged, best cosine. Idle-only `faces/<scopeId>/index.json`. `OnnxFaceBackend` app-only (YuNet/SFace under `TP_HAS_ORT` on Android). No UI. `017` adds `enrollment_photos` / `face_signature` / `face_signature_model` on `users`. Collections still 35.
- **PR 7.** `TripPlannerSpeech` static lib. Null backend default. File + index + clock before recognizer. Failures keep audio, empty `transcript`. Do not retarget pending while listening.
- **PR 8.** Copy-whole import. Android `PICK_IMAGES` + `DISPLAY_NAME`. Windows folder picker. Duplicate toasts `Already imported`. No stored URL. K29 live fake transport count stays zero.
- **PR 9.** Scan proposes; traveler approves. `blockhash.c` on thumbnails. Eye preselects, never hides. Watermark after index commit. No device-zone reads in `MediaInstant`/`DayBinder`. V4 low permanently. `OcecEyeBackend.cpp` app-only.
- **PR 10.** Anchors extend `clocks[]`. `QueryInterruptTime` / `elapsedRealtimeNanos` through `IPlatformServices`. Windows R1/R2/R5 off. R0 before GPS session 5b. Failed OS boot-id query caches one process-static id. C45 tests name 2026-10-12 and 2026-10-13.

Capture still under `client/capture/`, `client/faces/`, `client/speech/`, `client/qml/capture/`. **No Feature folder.** Multimedia on the **app** target and `tst_qt_capture_sources` only. Client QML may `DEPENDENCIES QtMultimedia`. Client must **not** link `Qt6::Multimedia`. **Do not touch `Destinations.qml` for Capture.** Brief 16 already set Ports to `page: "ports"` and `stubLine: ""`. Pack and Memories stay stubs.

## Brief 16 — Ports, all five PRs in one tree (uncommitted)

`docs/design-brief-16-ports.md`. No Feature folder. ViewModel under `client/`. `AshoreWindow` moved `features/today/ashore/` → `kit/` so Client does not include a Feature header. `JournalGrain.qml` moved `features/today/qml/` → `client/qml/` (`TripPlanner.Skin`) so PortsScreen does not import `TripPlanner.Today`.

| PR | What landed |
| --- | --- |
| 1 | `PortsScreen` replaces the stub. Empty plate `Ports.emptyLine` = `No ports yet`. `--page ports` opens it. |
| 2 | Land-day filter: `kind` in `{port,embark,disembark}` with non-empty `portName` (11 Escape rows). Roles `name` / `dateLine` / `window` / `isLive` / `date`. |
| 3 | `setTripRepository` from `ArtworkSession::attachTo`. Fixture/Idle → empty plate (K8). Overlay only LastGood/Live. `refresh()` paints snapshot then `repo->refresh()`. |
| 4 | Tap → `Ports.activateRow` → `rowActivated(QDate)` → AppFrame `destination = "today"` + `Today.selectDate`. |
| 5 | Third line `AshoreWindow::format(gangwayOpenMin, allAboardMin)`. Omit when empty. |

Adaptations from the 2026-08-14 brief (tree had already moved):

- Rows are `DayRow` / `ITripRepository::days()`, not `DayIdentityRow` / `identityState()`.
- `ITripRepository::selectDate` already existed. Today wrapper calls it then `notifyAll()`.
- No `TodayViewModel::instance()`. Share the repo via `CreateAttach` / `app/SessionAttach.cpp` (Leave-by pattern). `create()` never plants `FixtureRepository`.
- `DayTripRepository::days()` returns fixture rows when identity is idle. Ports early-returns empty when `source() == Fixture` **or** `state() == Idle`.

Look-lock crops (`--page ports`) from the brief were **not** captured.

Client gate after Brief 16:

```
PASS verify-ui  tests 68/68  coverage line 99 floor 99  branch n/a (MSVC reports no branch number)
```

`tst_ports_screen.qml` pins `showingEmpty` and `empty.text === Ports.emptyLine`. It does not assert `empty.visible` (offscreen Qt has no font directory; `Text.visible` stays false).

## Tree (Keel)

Unique homes: `client/`, `host/`, `kit/`, `app/`. Features: `features/today`, `features/leave-by`. **No `features/group`.** **No Feature folders for briefs 15–18.**

`product_lock` is `true`. That boolean is **only** unique homes + root `add_subdirectory`.

## Gates (quoted)

Latest client (Brief 16 working tree):

```
PASS verify-ui  tests 68/68  coverage line 99 floor 99  branch n/a (MSVC reports no branch number)
```

Stacked `36b0bb76` tip `0cbd6c6` (before Brief 16):

```
PASS verify-ui tests 67/67 coverage line 99.04 floor 99 branch n/a (MSVC reports no branch number)
```

PR 10 close, before the review-fix stack:

```
PASS verify-ui  tests 61/61  coverage line 99 floor 99  branch n/a (MSVC reports no branch number)
```

Latest server (PR 6; later PRs client-only):

```
PASS  migrations 17/17  collections 35/35 ruled  assertions 2417/2417  coverage line 99.63 branch 95.31  clones 0
```

Coverage skip **and** OpenCppCoverage exclude (exact name): `QtMediaSource.cpp`, `OnnxFaceBackend.cpp`, `OcecEyeBackend.cpp`, vendored `blockhash.c`. Do not exclude `CaptureStorage.cpp`, `MediaInstant.cpp`, `MediaImport.cpp`.

keel-check needs **pwsh**. Wrapper: `_work/run-verify-ui.cmd`. PATH must include `C:\Program Files (x86)\Microsoft Visual Studio\Installer`.

## Next session

1. **Brief 16 Ports is built locally, uncommitted.** Next product briefs are **17 Pack, 18 Memories**. Specs: `docs/design-brief-17` / `18`. Brief 18 consumes CaptureIndex (review, purge, albums, share). Screening still has no owner (K10): no promotion path and no share path until it does. Commit Brief 16 only if Kelby asks. Look-lock `--page ports` crops are still open if he wants them.
2. **Not now:** Briefs 15–18 Feature folders. Live `:8091` folder rename. Do not mkdir `features/group`. Layer 3 Plumb/Bugbot only if Kelby wants it.
3. Do not deploy. Do not push. Production dest stays `Z:\Dad\Coding\TripPlanner\pb\`. Applying `017` to `:8091` is an ops step Kelby must authorize; migrations apply through `migrate-up.mjs` with a libs-only `pb_hooks` **before** hooked start.
4. Root `handoff.md` stays untracked (leftover-map `allow` already present).

## Traps

- `git restore` / `checkout` of paths / `clean` / `reset --hard` are blocked. Rewrite files deliberately.
- Do not mkdir `features/group`. Capture is `client/capture/`. Faces `client/faces/`. Speech `client/speech/`.
- Only `TripPlannerNetwork` may list `Qt6::Network`. Multimedia must not land on Client/Core — app target + `tst_qt_capture_sources` only.
- Host → Client is legal. Client → Host is not. CaptureController must not include `ArtworkSession`.
- K9 offset is typed `DayIdentityRow::shipTimeOffsetMin` only. K21 never writes `device_local.json`.
- BIND_RE stays `Today|LeaveBy|Ports`. Toasts bind `Capture.toast`. Scan `PortsScreen.qml` only — do not glob all of `client/qml` (Capture literals blow the 23-word budget).
- Halifax walk brief pin **18** vs live manifest **17**: do not “fix”.
- `probe()` stays false offscreen. No `QEventLoop` / `processEvents`.
- `CameraView` Loader follows `cameraOpen`, not `state === "preview"`.
- Video `finishStill` fills poster only. Hang toasts: photo/video `Need the camera`; voice `Need the mic`.
- Indexing faces is idle only. A take records zero detector calls.
- Scan never auto-imports. Eye never hides a frame. Grouping never full-decodes.
- Windows clock rungs R1/R2/R5 stay disabled until W4.
- Do not delete `ESCAPE_SHIP_TIME_OFFSET_MIN` row **2026-10-13**.
- Do not enumerate the library while the trip window is empty. C45 closer is binder-only; do not add `2026-10-13` as a Today swipe page.
- Folder video prefix must not write V5 mtime into `dateTakenMs`. `open()` keeps V1–V3 via stored `MediaInstant`.
- `git worktree` checkouts belong under `TripPlanner\_work\`, never as `D:\Projects\TripPlanner-<suffix>`.

## Progress files (gitignored `_work/`)

`_work/brief-15-pr5-review.md` through `_work/brief-15-pr10-review.md` — 0 open at close. Matching `*-summary.md` and `*-progress.md`. Canonical maps: `docs/keel-refile-map.md`, `docs/keel-leftover-map.json`.
