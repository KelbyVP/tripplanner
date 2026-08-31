# Session handoff 2026-08-30 — Brief 15 PR 4 (CameraView + stills)

Give the next session this file. Do not deploy. Do not push. Do not open a PR unless Kelby says so.

`docs/SESSION-HANDOFF-2026-08-27.md` is the PR 1 stamp (CaptureIndex). Dated `SESSION-HANDOFF-2026-08-23` through `08-27` stay historical. The previous body of this file (git `423d667`) is the PR 3 stamp (QtMediaSource voice). Root `handoff.md` is kelby-mode council, **not** this product path.

## Where you are

Repo `D:\projects\tripplanner`. Branch `brief-14/group-positions`, **ahead of origin by 15** before this docs commit. Do not push.

Quoted before this docs commit (`git status -sb` / `git log -8 --oneline`):

```
## brief-14/group-positions...origin/brief-14/group-positions [ahead 15]
?? handoff.md
94c573d fix: address review feedback for Brief 15 PR 4 photo capture
4955dbd Add CameraView and QtMediaSource still capture on the app target for Brief 15 PR 4.
423d667 Record Brief 15 PR 3 QtMediaSource on the 2026-08-30 handoff.
906278f fix: keep capture saving busy against camera during harvest
ad70f4e fix: address review feedback for Brief 15 PR 3 voice capture
12c0374 Add QtMediaSource voice capture on the app target for Brief 15 PR 3.
fc17f91 Record Brief 15 PR 2 CaptureController on the 2026-08-30 handoff.
6176863 fix: clear CaptureController platform on test unwire
```

| What | State |
| --- | --- |
| Work | Brief 15 PR 4 product commits `4955dbd`, `94c573d` (CameraView + QtMediaSource still + harvest). |
| Also local | PR 3 `12c0374` / `ad70f4e` / `906278f`. PR 2 `cae105d` / `7735713` / `6176863`. PR 1 `673b10d` / `dd66ace`. Handoff stamps `423d667`, `fc17f91`, `a73072c`, `20e4893`. This docs commit on top. |
| Origin tip | `ae245b3` Stamp the 2026-08-27 handoff with leftover-cleanup commit hashes. |
| This file | On the branch tip after the docs commit. Confirm with `git log -1 --oneline`. |
| Production | Still `:8091` at `Z:\Dad\Coding\TripPlanner\pb\`. Copy dest unchanged. Do not restart/deploy. |

`master` is still `38f86e6`. No PR for this branch. Ignore draft GitHub PRs 25–33.

## Commits since Brief 14 (product)

```
94c573d fix: address review feedback for Brief 15 PR 4 photo capture           local
4955dbd Add CameraView and QtMediaSource still capture on the app target for Brief 15 PR 4.  local
423d667 Record Brief 15 PR 3 QtMediaSource on the 2026-08-30 handoff.         local
906278f fix: keep capture saving busy against camera during harvest           local
ad70f4e fix: address review feedback for Brief 15 PR 3 voice capture         local
12c0374 Add QtMediaSource voice capture on the app target for Brief 15 PR 3. local
fc17f91 Record Brief 15 PR 2 CaptureController on the 2026-08-30 handoff.    local
6176863 fix: clear CaptureController platform on test unwire                 local
cae105d Add CaptureController, two-button bar, and capture overlay for Brief 15 PR 2.  local
a73072c Record Brief 15 PR 1 CaptureIndex on the 2026-08-27 handoff.         local
dd66ace Harden CaptureIndex atomic writes and IPlatformServices stub home.   local
673b10d Add CaptureIndex and CaptureClock for Brief 15 PR 1.                 local
```

This session: **Brief 15 PR 4**. Capture stays under `client/capture/` and `client/qml/`. No `features/capture`. No Network. Multimedia on the **app** target and `tst_qt_capture_sources` only. Client QML module may `DEPENDENCIES QtMultimedia` (K27); Client must **not** link `Qt6::Multimedia`. **Do not touch `Destinations.qml`.** Video encode is PR 5.

Shipped:

- `client/qml/capture/CameraView.qml` — `import QtMultimedia`, `VideoOutput` paint only, shutter tap `Capture.takePhoto()`, Photo/Video and Smooth/Standard strips, Close → `closeCamera()`. No toast literals. No `startVideo` on the shutter (PR 5 owns hold-to-video).
- `app/qml/AppFrame.qml` — `Loader` `active: Capture.cameraOpen` (z: 2) over the phone chrome. Not `state === "preview"`: a still harvest goes `saving` and must not unmount the viewfinder or call `setVideoOutput(null)` mid-capture.
- `client/capture/QtMediaSource.cpp` — `permitted(Photo)` false offscreen, else fail-closed on a null default camera device. `start(Photo)` starts the viewfinder camera. `captureStill` JPEG quality 92 + EXIF Orientation tag `0x0112` value 1. No `OffsetTimeOriginal`. No `QEventLoop` / `processEvents`. `start(Video)` still returns false. Header has no Multimedia types.
- `CaptureController` — `cameraOpen` read-only `Q_PROPERTY`, notified via `stateChanged`. Set in `openCamera`, cleared only in `closeCamera` (unbind then `stop`). `takePhoto` harvests like voice (`pendingStop` / `takePending` / 50 ms tick / `saving` busy) with `m_saveKind` so a photo hang toasts `Need the camera` and a voice hang still toasts `Need the mic`. `startVideo` that fails from `preview` stays `preview`. Empty-byte still toasts `Need the camera`. Deny on `openCamera` leaves `cameraOpen` false.
- `MediaSource::setVideoOutput(QObject *)` defaulted in `CaptureSources.h` so Client headers stay free of Multimedia types. Fake pending-still for tests.
- `client/CMakeLists.txt` — `find_package` Multimedia (not linked on Client), `DEPENDENCIES QtMultimedia`, `QML_FILES` += `qml/capture/CameraView.qml`.
- `tools/verify-ui.ps1` — exact `-ieq "client/CMakeLists.txt"` multimedia allow next to `app/CMakeLists.txt`.
- `app/cmake/DeployQtRuntime.cmake` — extra `--qmldir` on `client/qml` so windeployqt copies Qt6MultimediaQuick (`quickmultimediaplugin.dll`).
- Tests: `client/tests/tst_capture_photo.cpp` (46th binary). `tst_qt_capture_sources` pins offscreen still/permitted, JPEG `92`, APP1 `0xE1`, tag `0x0112`, no `OffsetTimeOriginal`.

Review `_work/brief-15-pr4-review.md` — issues 1–4 Status: fixed; 0 open. Two rounds.

Review findings that must stay true:

1. `CameraView` Loader follows `Capture.cameraOpen`, not `state === "preview"`. Unbinding the video sink during `saving` stalls the FFmpeg still until the hang cap.
2. Shutter is tap-only until PR 5 fills `start(Video)` **and** hold-to-video. A hold that calls `startVideo` today denies and would leave `QCamera` running if `cameraOpen` were cleared.
3. `startVideo` fail from `preview` stays `preview` so Close still stops the session.
4. EXIF pin is tag `0x0112` and APP1 `0xE1`, not the identifier substring `Orientation`.
5. `QtMediaSource.cpp` compiles into TripPlannerApp and `tst_qt_capture_sources` only. Client still uses the abstract + Fake. No `photo-capture` / `voice-capture` target.
6. `probe()` offscreen is false. Do not implement it as `QMediaDevices::videoInputs()` / `audioInputs()` non-empty (this machine has both).
7. `stop()` / `captureStill` must not `processEvents` and must not mention `QEventLoop`.
8. `saving` is busy the same as `recording` for camera/video. A camera tap during harvest must not drop the take.
9. Tests that inject a stack `IPlatformServices` must `setPlatform(nullptr)` on unwire. `create()` in unit tests uses `setProductionRootForTest` so AppData is not loaded.
10. Client must not include Host. K29 is a drain-site grep plus a Today-level transport spy, not a Client `ArtworkSession`.

Halifax walk brief pin **18** vs live manifest **17**: do not “fix”. Unique homes unchanged. `product_lock` boolean is unique homes + root `add_subdirectory` only.

## Tree (Keel)

Unique homes: `client/`, `host/`, `kit/`, `app/`. Features: `features/today`, `features/leave-by`. **No `features/group`.** **No Feature folders for briefs 15–18.**

| Path | Owns |
| --- | --- |
| `features/today` | TodayViewModel, ashore, TodayScreen, diary QML, CaptureBar, JournalGrain. URI `TripPlanner.Today`. Tests: `features/today/tests/`. |
| `features/leave-by` | LeaveByViewModel, engine, walk pack, GroupLine, LeaveByScreen. URI `TripPlanner.LeaveBy`. Tests: `features/leave-by/tests/`. |
| `client/` | JsonFileStore, fixtures, caches, SkinController, **`capture/`** (CaptureIndex, CaptureClock, CaptureController, CaptureSources, **QtMediaSource**), **`platform/`** (IPlatformServices stub), `qml/CaptureScreen.qml`, **`qml/capture/CameraView.qml`**. URI `TripPlanner.Skin`. Tests: `client/tests/` (incl. `fake/`, capture tests). QtMediaSource.cpp is **not** on the Client library. Client does **not** link `Qt6::Multimedia`. |
| `host/` | PocketBase (`pb_hooks` / `pb_migrations` names kept), Qt channel, `DayTripRepository`, `host/tools/`. |
| `kit/` | TimeDomain, SlackLadder, GroupFeed, SyncChip, SkinCatalogue, TripData, DayIdentity*, `LeaveByTypes.h`, packs. |
| `app/` | main (injects QtMediaSource), SessionAttach, Fonts, shell QML (`AppFrame` CameraView Loader on `cameraOpen`), Android, app-owned Qt tests, `app/tools/launch.ps1`, `app/cmake/DeployQtRuntime.cmake`. Links `Qt6::Multimedia` on TripPlannerApp. |
| `tools/` | Only `keel-check.ps1`, `keel-gate.json`, `verify.ps1`, `verify-ui.ps1`, `hook-require-model-tier.mjs`, `hook-block-destructive-git.mjs`. |

Configure: `cmake -S .` (not `-S client`). Launch: `app/tools/launch.ps1`. `TripPlannerApp.exe --page capture` opens the overlay. Camera button on Today opens CameraView (`Capture.cameraOpen`). **Ctrl+T** cycles skins. Client gate: `tools/verify-ui.ps1`. Server gate: `tools/verify.ps1`.

`product_lock` is `true`. That boolean is **only** unique homes + root `add_subdirectory`. It is not the full Product-lock milestone in `docs/keel.md`.

Rule 7 named exceptions (still in force): Group is a leave-by sub-feature; production dest stays `Z:\Dad\Coding\TripPlanner\pb\`.

## Layer 2 (on)

Import DAG, leftover mapping, Feature CMake glob, secret/storage scans. Same as 08-27.

Allowed: app → Feature/Client/Host/kit; Feature → Client/Host/kit; Client → kit; Host → Client/kit. **Illegal: Feature → Feature, Client → Feature, Client → Host.** Today may include Host (`AssetChannel`) and Client (`CaptureController`). CaptureController must not include `ArtworkSession`.

## Gates (quoted from the runs)

This session (Brief 15 PR 4; client-only; server `tools/verify.ps1` **not** re-run):

```
PASS verify-ui  tests 46/46  coverage line 99.06 floor 99  branch n/a (MSVC reports no branch number)
```

Last full server gate remains the leftover-cleanup quote:

```
PASS  migrations 16/16  collections 35/35 ruled  assertions 2410/2410  coverage line 99.63 branch 95.36  clones 0
```

PR 3 was `verify-ui tests 45/45`; PR 4 added `tst_capture_photo` → **46/46**. Coverage floor walk skips `[\\/]tests[\\/]`. OpenCppCoverage `--excluded_sources` lists every owner `tests/` dir **and** `client/capture/QtMediaSource.cpp` (K20).

keel-check needs **pwsh** (PowerShell 7). Wrapper: `_work/run-verify-ui.cmd`. PATH must include `C:\Program Files (x86)\Microsoft Visual Studio\Installer`. Coverage walk must skip `_work` and `CMakeFiles`.

TDD first-red for PR 4 (keep the shape for PR 5):

```
FAIL!  : TstCapturePhoto::cameraViewExistsAndPinsSource() 'QFileInfo::exists(path)' returned FALSE. (client/qml/capture/CameraView.qml is missing)
D:\Projects\TripPlanner\client\tests\tst_capture_photo.cpp(92) : failure location
```

Issue 2 first-red (shutter must not call startVideo):

```
FAIL!  : TstCapturePhoto::cameraViewExistsAndPinsSource() '!qml.contains("startVideo()")' returned FALSE. (PR 5 owns video; shutter must not call startVideo)
D:\Projects\TripPlanner\client\tests\tst_capture_photo.cpp(101) : failure location
```

## Commands

```
pwsh -File tools/keel-check.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
cmd.exe /c D:\projects\tripplanner\_work\run-verify-ui.cmd
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\dev-build-test.ps1 -Target tst_capture_photo -Run
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\dev-build-test.ps1 -Target tst_qt_capture_sources -Run
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\dev-build-test.ps1 -Target tst_capture_controller -Run
```

Qt: `C:/Qt/6.11.1/msvc2022_64`.

## Next session

1. **Brief 15 PR 5** — video 1080p 60, 3-minute cap, poster, storage. Files named in `docs/design-brief-15-capture.md` ### PR 5 (~2249): `QtMediaSource` plus `client/capture/CaptureStorage.cpp`, `client/tests/tst_capture_video.cpp`, `client/tests/tst_capture_storage.cpp`. **Depends on PR 4 (done).**
   - Default 1080p60 + audio. HEVC else H.264. Stop at 180 s. Hold-to-video on CameraView (add `startVideo`/`stopVideo` on the shutter **and** fill `QtMediaSource::start(Video)` together). Smooth / Standard already on CameraView. Poster JPEG + `duration_ms`. Storage refuse + 80% warn. `backup = local_only`.
   - Gate inspects a fake encode for 1920×1080, 60 (or documented 30 fallback), duration ≤ 180 s, audio track, poster path. No 4K. No Settings.
   - Keep `cameraOpen` mounted through `recording` as well as `saving`. `startVideo` fail from `preview` already stays `preview`.
   - Still no Feature folder. Still do not touch `Destinations.qml`.
2. **After PR 5:** PR 6 faces, PR 7 transcription, PR 8–10 import/scan/clock anchors. Spec: same brief `## PR Plan`.
3. **Not now:** Briefs 15–18 Feature folders. Live `:8091` folder rename. Do not mkdir `features/group`. Layer 3 Plumb/Bugbot only if Kelby wants it.
4. Do not deploy. Do not push. Production dest stays `Z:\Dad\Coding\TripPlanner\pb\`.
5. **New tracked root file** still needs leftover-map `allow` or a home. Do not add root `handoff.md` (kelby-mode) to this repo without that allow.

## Traps

- `git restore` / `checkout` of paths / `clean` / `reset --hard` are blocked. Rewrite files deliberately.
- Do not mkdir `features/group`. Do not mkdir Features for briefs 15–18. Capture is `client/capture/`. CameraView is `client/qml/capture/`.
- Only `TripPlannerNetwork` may list `Qt6::Network`. Feature/Client/kit/app Core must `tp_forbid_network`. Multimedia is **not** Network; it still must not land on Client/Core — app target + `tst_qt_capture_sources` only. Client CMake `DEPENDENCIES QtMultimedia` is allowed; linking `Qt6::Multimedia` on Client is not.
- Host → Client is legal. Client → Host is not. Client → Feature is not. Feature → Feature is not.
- K9 offset is typed `DayIdentityRow::shipTimeOffsetMin` only — no `extra` bag. K21 never writes `device_local.json`.
- BIND_RE stays `Today|LeaveBy`. Toasts bind `Capture.toast`; do not put toast copy in QML literals.
- `create()` without `setProductionRootForTest` points at the developer AppData capture store.
- Halifax walk brief pin 18 vs live manifest 17: do not “fix”.
- Coverage skip **and** OpenCppCoverage exclude for `QtMediaSource.cpp` are load-bearing (K20). Forgetting the skip fails verify-ui as “never loaded.” Forgetting the exclude puts uncovered hardware lines in the 99% floor.
- `verify-ui.ps1` greps `QEventLoop` and fails the gate. Do not wait on recorder/image capture with `QEventLoop` or `processEvents`.
- `probe()` must stay false offscreen even though this Windows machine has a mic and a camera.
- `saving` must stay busy against camera/video or a harvest is dropped. Photo hang toasts `Need the camera`; voice hang toasts `Need the mic` (`m_saveKind`).
- `CameraView` Loader must follow `cameraOpen`, not `state === "preview"`.
- verify-ui multimedia allow must keep the exact `client/CMakeLists.txt` match. `DeployQtRuntime.cmake` extra `--qmldir client/qml` is load-bearing for smoke/Explorer (`quickmultimediaplugin.dll`).

## Progress files (gitignored `_work/`)

`_work/brief-15-pr4-review.md` — 0 open. `_work/brief-15-pr4-summary.md`, `_work/brief-15-pr4-progress.md`. PR 3 review: `_work/brief-15-pr3-review.md`. PR 2 review: `_work/brief-15-pr2-review.md`. PR 1 review: `_work/brief-15-pr1-review.md`. Canonical maps: `docs/keel-refile-map.md`, `docs/keel-leftover-map.json`.
