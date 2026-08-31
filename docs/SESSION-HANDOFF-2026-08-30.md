# Session handoff 2026-08-30 — Brief 15 PR 3 (QtMediaSource voice)

Give the next session this file. Do not deploy. Do not push. Do not open a PR unless Kelby says so.

`docs/SESSION-HANDOFF-2026-08-27.md` is the PR 1 stamp (CaptureIndex). The previous body of this file (git `fc17f91`) is the PR 2 stamp (CaptureController). Dated `SESSION-HANDOFF-2026-08-23` through `08-27` stay historical. Root `handoff.md` is kelby-mode council, **not** this product path.

## Where you are

Repo `D:\projects\tripplanner`. Branch `brief-14/group-positions`, **ahead of origin by 12** before this docs commit. Do not push.

Quoted before this docs commit (`git status -sb` / `git log -8 --oneline`):

```
## brief-14/group-positions...origin/brief-14/group-positions [ahead 12]
906278f fix: keep capture saving busy against camera during harvest
ad70f4e fix: address review feedback for Brief 15 PR 3 voice capture
12c0374 Add QtMediaSource voice capture on the app target for Brief 15 PR 3.
fc17f91 Record Brief 15 PR 2 CaptureController on the 2026-08-30 handoff.
6176863 fix: clear CaptureController platform on test unwire
7735713 fix: address review feedback for Brief 15 PR 2 capture overlay
cae105d Add CaptureController, two-button bar, and capture overlay for Brief 15 PR 2.
a73072c Record Brief 15 PR 1 CaptureIndex on the 2026-08-27 handoff.
```

| What | State |
| --- | --- |
| Work | Brief 15 PR 3 product commits `12c0374`, `ad70f4e`, `906278f` (QtMediaSource + app Multimedia + controller harvest). |
| Also local | PR 2 `cae105d` / `7735713` / `6176863`. PR 1 `673b10d` / `dd66ace`. Handoff stamps `fc17f91`, `a73072c`, `20e4893`. This docs commit on top. |
| Origin tip | `ae245b3` Stamp the 2026-08-27 handoff with leftover-cleanup commit hashes. |
| This file | On the branch tip after the docs commit. Confirm with `git log -1 --oneline`. |
| Production | Still `:8091` at `Z:\Dad\Coding\TripPlanner\pb\`. Copy dest unchanged. Do not restart/deploy. |

`master` is still `38f86e6`. No PR for this branch. Ignore draft GitHub PRs 25–33.

## Commits since Brief 14 (product)

```
906278f fix: keep capture saving busy against camera during harvest           local
ad70f4e fix: address review feedback for Brief 15 PR 3 voice capture         local
12c0374 Add QtMediaSource voice capture on the app target for Brief 15 PR 3. local
fc17f91 Record Brief 15 PR 2 CaptureController on the 2026-08-30 handoff.    local
6176863 fix: clear CaptureController platform on test unwire                 local
7735713 fix: address review feedback for Brief 15 PR 2 capture overlay       local
cae105d Add CaptureController, two-button bar, and capture overlay for Brief 15 PR 2.  local
a73072c Record Brief 15 PR 1 CaptureIndex on the 2026-08-27 handoff.         local
dd66ace Harden CaptureIndex atomic writes and IPlatformServices stub home.   local
673b10d Add CaptureIndex and CaptureClock for Brief 15 PR 1.                 local
```

This session: **Brief 15 PR 3**. Capture stays under `client/capture/` and `client/qml/`. No `features/capture`. No Network. Multimedia on the **app** target and `tst_qt_capture_sources` only. **Do not touch `Destinations.qml`.** CameraView / photo / video are PR 4–5.

Shipped:

- `client/capture/QtMediaSource.h` / `.cpp` — thin `MediaSource` over `QMediaCaptureSession` / `QAudioInput` / `QMediaRecorder`. Compiles into `TripPlannerApp` and `tst_qt_capture_sources` only. Header has no Multimedia types.
- `app/CMakeLists.txt` — `find_package` Multimedia, `target_sources` `QtMediaSource.cpp` onto `TripPlannerApp`, `Qt6::Multimedia` on that target only. `TripPlannerClient` does not name `QtMediaSource.cpp`. No `voice-capture` library (K34).
- `app/main.cpp` — stack `QtMediaSource` + `CaptureController::instance()->setProductionMedia` **before** every `engine.load` (including `--smoke`).
- `CaptureController::wireProduction()` still defaults to static `FakeMediaSource`. `setProductionMedia` is the injection seam. 50 ms tick polls `level()` while `recording` and harvests `pendingStop` while `saving`. `saving` is busy for `startVoice` / `openCamera` / `closeCamera` / `takePhoto` / `startVideo`. Empty-byte stop toasts `Need the mic`. 20-tick hang cap (~1 s) if the recorder never stops.
- `MediaSource::pendingStop()` — Fake can `setPendingStop` for tests. QtMediaSource harvests on `recorderStateChanged` / `actualLocationChanged`. No `processEvents`, no `QEventLoop` token.
- Level is RMS from a `QAudioSource` tap (0 if the tap cannot open). Fake `setLevel` still drives the ctest path.
- `probe()` is false when `QGuiApplication::platformName() == "offscreen"`. Not `audioInputs()`. `permitted(Voice)` also fails on a null default `QAudioInput::device()`.
- `tools/verify-ui.ps1` — Multimedia allow-grep (K27: `client/capture/` plus later `client/qml/capture/`, `app/CMakeLists.txt`, `client/tests/CMakeLists.txt`). Exact `-ieq "QtMediaSource.cpp"` skip next to `main.cpp` / `FaceProbe.cpp`. OpenCppCoverage `--excluded_sources` for the same file.
- Tests: `client/tests/tst_capture_voice.cpp` (Fake path, 45th binary with `tst_qt_capture_sources`). Existing `tst_capture_controller` stays.

Review `_work/brief-15-pr3-review.md` — issues 1–7 Status: fixed; 0 open. Three rounds.

Review findings that must stay true:

1. `QtMediaSource.cpp` compiles into TripPlannerApp and `tst_qt_capture_sources` only. Client still uses the abstract + Fake. No `voice-capture` target.
2. `probe()` offscreen is false. Do not implement it as `QMediaDevices::audioInputs()` non-empty (this machine has a mic).
3. `stop()` must not `processEvents` and must not mention `QEventLoop` (verify-ui greps that token).
4. `saving` is busy the same as `recording` for camera/video. A camera tap during harvest must not drop the take.
5. Identical consecutive toasts still emit (`setToast` is an event). `openCamera` / `takePhoto` still return while `state == recording` (and now also while `saving`).
6. Tests that inject a stack `IPlatformServices` must `setPlatform(nullptr)` on unwire. `create()` in unit tests uses `setProductionRootForTest` so AppData is not loaded.
7. Client must not include Host. K29 is a drain-site grep plus a Today-level transport spy, not a Client `ArtworkSession`.

Halifax walk brief pin **18** vs live manifest **17**: do not “fix”. Unique homes unchanged. `product_lock` boolean is unique homes + root `add_subdirectory` only.

## Tree (Keel)

Unique homes: `client/`, `host/`, `kit/`, `app/`. Features: `features/today`, `features/leave-by`. **No `features/group`.** **No Feature folders for briefs 15–18.**

| Path | Owns |
| --- | --- |
| `features/today` | TodayViewModel, ashore, TodayScreen, diary QML, CaptureBar, JournalGrain. URI `TripPlanner.Today`. Tests: `features/today/tests/`. |
| `features/leave-by` | LeaveByViewModel, engine, walk pack, GroupLine, LeaveByScreen. URI `TripPlanner.LeaveBy`. Tests: `features/leave-by/tests/`. |
| `client/` | JsonFileStore, fixtures, caches, SkinController, **`capture/`** (CaptureIndex, CaptureClock, CaptureController, CaptureSources, **QtMediaSource**), **`platform/`** (IPlatformServices stub), `qml/CaptureScreen.qml`. URI `TripPlanner.Skin`. Tests: `client/tests/` (incl. `fake/`, capture tests). QtMediaSource.cpp is **not** on the Client library. |
| `host/` | PocketBase (`pb_hooks` / `pb_migrations` names kept), Qt channel, `DayTripRepository`, `host/tools/`. |
| `kit/` | TimeDomain, SlackLadder, GroupFeed, SyncChip, SkinCatalogue, TripData, DayIdentity*, `LeaveByTypes.h`, packs. |
| `app/` | main (injects QtMediaSource), SessionAttach, Fonts, shell QML (`AppFrame` overlay), Android, app-owned Qt tests, `app/tools/launch.ps1`. Links `Qt6::Multimedia`. |
| `tools/` | Only `keel-check.ps1`, `keel-gate.json`, `verify.ps1`, `verify-ui.ps1`, `hook-require-model-tier.mjs`, `hook-block-destructive-git.mjs`. |

Configure: `cmake -S .` (not `-S client`). Launch: `app/tools/launch.ps1`. `TripPlannerApp.exe --page capture` opens the overlay. **Ctrl+T** cycles skins. Client gate: `tools/verify-ui.ps1`. Server gate: `tools/verify.ps1`.

`product_lock` is `true`. That boolean is **only** unique homes + root `add_subdirectory`. It is not the full Product-lock milestone in `docs/keel.md`.

Rule 7 named exceptions (still in force): Group is a leave-by sub-feature; production dest stays `Z:\Dad\Coding\TripPlanner\pb\`.

## Layer 2 (on)

Import DAG, leftover mapping, Feature CMake glob, secret/storage scans. Same as 08-27.

Allowed: app → Feature/Client/Host/kit; Feature → Client/Host/kit; Client → kit; Host → Client/kit. **Illegal: Feature → Feature, Client → Feature, Client → Host.** Today may include Host (`AssetChannel`) and Client (`CaptureController`). CaptureController must not include `ArtworkSession`.

## Gates (quoted from the runs)

This session (Brief 15 PR 3; client-only; server `tools/verify.ps1` **not** re-run):

```
PASS verify-ui  tests 45/45  coverage line 99.06 floor 99  branch n/a (MSVC reports no branch number)
```

Last full server gate remains the leftover-cleanup quote:

```
PASS  migrations 16/16  collections 35/35 ruled  assertions 2410/2410  coverage line 99.63 branch 95.36  clones 0
```

PR 2 was `verify-ui tests 43/43`; PR 3 added `tst_capture_voice` + `tst_qt_capture_sources` → **45/45**. Coverage floor walk skips `[\\/]tests[\\/]`. OpenCppCoverage `--excluded_sources` lists every owner `tests/` dir **and** `client/capture/QtMediaSource.cpp` (K20).

keel-check needs **pwsh** (PowerShell 7). Wrapper: `_work/run-verify-ui.cmd`. PATH must include `C:\Program Files (x86)\Microsoft Visual Studio\Installer`. Coverage walk must skip `_work` and `CMakeFiles`.

TDD first-red for PR 3 (keep the shape for PR 4):

```
D:\Projects\TripPlanner\client\tests\tst_capture_voice.cpp(119): error C2039: 'setLevel': is not a member of 'FakeMediaSource'
```

Issue 7 first-red (camera during harvest): Actual `preview`, Expected `saving`.

## Commands

```
pwsh -File tools/keel-check.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
cmd.exe /c D:\projects\tripplanner\_work\run-verify-ui.cmd
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\dev-build-test.ps1 -Target tst_capture_voice -Run
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\dev-build-test.ps1 -Target tst_qt_capture_sources -Run
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\dev-build-test.ps1 -Target tst_capture_controller -Run
```

Qt: `C:/Qt/6.11.1/msvc2022_64`.

## Next session

1. **Brief 15 PR 4** — photo via Qt Multimedia on the **app** target. Files named in `docs/design-brief-15-capture.md` ### PR 4 (~2241): `client/capture/QtMediaSource.cpp` (shared with PR 3), `client/qml/capture/CameraView.qml`, `client/CMakeLists.txt`, `client/tests/tst_capture_photo.cpp`, `client/tests/tst_qt_capture_sources.cpp` (shared). **Depends on PR 2; can land with or after PR 3 (PR 3 is done).**
   - Tap shutter. JPEG 92. Orientation EXIF only. `offset_source` is never `exif` on this path. Location optional `{lat, lon}`. Camera deny toast `Need the camera`.
   - `DEPENDENCIES` += `QtMultimedia`. `QML_FILES` += `CameraView.qml`. Network greps still fail under `qml/capture`.
   - `QtMediaSource` already stubs `captureStill` as false. Fill photo there; do not add a second wrapper or a `photo-capture` library (K34).
   - Still no Feature folder. Still do not touch `Destinations.qml`. Video is PR 5.
2. **After PR 4:** PR 5 video, PR 6 faces, PR 7 transcription, PR 8–10 import/scan/clock anchors. Spec: same brief `## PR Plan`.
3. **Not now:** Briefs 15–18 Feature folders. Live `:8091` folder rename. Do not mkdir `features/group`. Layer 3 Plumb/Bugbot only if Kelby wants it.
4. Do not deploy. Do not push. Production dest stays `Z:\Dad\Coding\TripPlanner\pb\`.
5. **New tracked root file** still needs leftover-map `allow` or a home. Do not add root `handoff.md` (kelby-mode) to this repo without that allow.

## Traps

- `git restore` / `checkout` of paths / `clean` / `reset --hard` are blocked. Rewrite files deliberately.
- Do not mkdir `features/group`. Do not mkdir Features for briefs 15–18. Capture is `client/capture/`.
- Only `TripPlannerNetwork` may list `Qt6::Network`. Feature/Client/kit/app Core must `tp_forbid_network`. Multimedia is **not** Network; it still must not land on Client/Core — app target + `tst_qt_capture_sources` only.
- Host → Client is legal. Client → Host is not. Client → Feature is not. Feature → Feature is not.
- K9 offset is typed `DayIdentityRow::shipTimeOffsetMin` only — no `extra` bag. K21 never writes `device_local.json`.
- BIND_RE stays `Today|LeaveBy`. Toasts bind `Capture.toast`; do not put toast copy in QML literals.
- `create()` without `setProductionRootForTest` points at the developer AppData capture store.
- Halifax walk brief pin 18 vs live manifest 17: do not “fix”.
- Coverage skip **and** OpenCppCoverage exclude for `QtMediaSource.cpp` are load-bearing (K20). Forgetting the skip fails verify-ui as “never loaded.” Forgetting the exclude puts uncovered hardware lines in the 99% floor.
- `verify-ui.ps1` greps `QEventLoop` and fails the gate. Do not wait on recorder stop with `QEventLoop` or `processEvents`.
- `probe()` must stay false offscreen even though this Windows machine has a mic.
- `saving` must stay busy against camera/video or a harvest is dropped.

## Progress files (gitignored `_work/`)

`_work/brief-15-pr3-review.md` — 0 open. `_work/brief-15-pr3-implementer.md`, `_work/brief-15-pr3-summary.md`, `_work/brief-15-pr3-progress.md`. PR 2 review: `_work/brief-15-pr2-review.md`. PR 1 review: `_work/brief-15-pr1-review.md`. Canonical maps: `docs/keel-refile-map.md`, `docs/keel-leftover-map.json`.
