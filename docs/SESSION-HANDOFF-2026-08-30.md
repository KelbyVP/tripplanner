# Session handoff 2026-08-30 — Brief 15 PR 2 (CaptureController)

Give the next session this file. Do not deploy. Do not push. Do not open a PR unless Kelby says so.

`docs/SESSION-HANDOFF-2026-08-27.md` is the PR 1 stamp (CaptureIndex). Dated `SESSION-HANDOFF-2026-08-23` through `08-27` stay historical. Root `handoff.md` is kelby-mode council, **not** this product path.

## Where you are

Repo `D:\projects\tripplanner`. Branch `brief-14/group-positions`, **ahead of origin by 8** before this docs commit. Do not push.

Quoted before this docs commit (`git status -sb` / `git log -8 --oneline`):

```
## brief-14/group-positions...origin/brief-14/group-positions [ahead 8]
6176863 fix: clear CaptureController platform on test unwire
7735713 fix: address review feedback for Brief 15 PR 2 capture overlay
cae105d Add CaptureController, two-button bar, and capture overlay for Brief 15 PR 2.
a73072c Record Brief 15 PR 1 CaptureIndex on the 2026-08-27 handoff.
dd66ace Harden CaptureIndex atomic writes and IPlatformServices stub home.
673b10d Add CaptureIndex and CaptureClock for Brief 15 PR 1.
20e4893 Stamp the 2026-08-27 handoff with the living-paper commit hash.
67ab0c7 Retarget living briefs 06b-18 onto Keel homes.
```

| What | State |
| --- | --- |
| Work | Brief 15 PR 2 product commits `cae105d`, `7735713`, `6176863` (client + Today + AppFrame + `tst_shell`). |
| Also local | PR 1 `673b10d` / `dd66ace`. Handoff stamps `a73072c`, `20e4893`. This docs commit on top. |
| Origin tip | `ae245b3` Stamp the 2026-08-27 handoff with leftover-cleanup commit hashes. |
| This file | On the branch tip after the docs commit. Confirm with `git log -1 --oneline`. |
| Production | Still `:8091` at `Z:\Dad\Coding\TripPlanner\pb\`. Copy dest unchanged. Do not restart/deploy. |

`master` is still `38f86e6`. No PR for this branch. Ignore draft GitHub PRs 25–33.

## Commits since Brief 14 (product)

```
6176863 fix: clear CaptureController platform on test unwire                 local
7735713 fix: address review feedback for Brief 15 PR 2 capture overlay       local
cae105d Add CaptureController, two-button bar, and capture overlay for Brief 15 PR 2.  local
a73072c Record Brief 15 PR 1 CaptureIndex on the 2026-08-27 handoff.         local
dd66ace Harden CaptureIndex atomic writes and IPlatformServices stub home.   local
673b10d Add CaptureIndex and CaptureClock for Brief 15 PR 1.                 local
```

This session: **Brief 15 PR 2**. Capture stays under `client/capture/` and `client/qml/`. No `features/capture`. No Network. No Multimedia. **Do not touch `Destinations.qml`.**

Shipped:

- `client/capture/CaptureController.*` — QML singleton `Capture` (`QML_NAMED_ELEMENT` + `QML_SINGLETON` on URI `TripPlanner.Skin`). Fake `MediaSource` writes fixture bytes. `drain()` is a no-op. `setDayStamp` takes a `DayStamp` from `dayStampFrom()` (typed `DayIdentityRow::shipTimeOffsetMin`; no extra bag).
- `client/capture/CaptureSources.h` — `MediaSource` / `ClockSource` / `LocationSource` / `StorageSource` plus `FakeMediaSource` (level 0). Production uses the fake until PR 3.
- `features/today/qml/CaptureBar.qml` — two 48 dp buttons (mic press-and-hold, camera tap). Toasts `Capture.toast`. `Today.toast*` deleted.
- `client/qml/CaptureScreen.qml` — leave-by-style overlay list + `Capture.backLabel`. Loaded from `AppFrame.captureOpen`.
- `app/qml/AppFrame.qml` — `captureOpen: initialPage === "capture"`. Nav click clears it. `onDarkPage` is still leave-by only.
- First-use toast `Saved to you only.` + `app_state.json` `{"first_use_done": true}` only. No `device_local.json`. Device id is `IPlatformServices::deviceId()`.
- Tests: `client/tests/tst_capture_controller.cpp`; Today ViewModel pins day-stamp push and zero extra `FakeArtworkTransport` calls; `app/tests/qml/tst_shell.qml` pins `--page capture` overlay and `Destinations.has("capture") === false`.
- Review `_work/brief-15-pr2-review.md` — issues 1–10 Status: fixed; 0 open.

Review findings that must stay true:

1. Identical consecutive toasts still emit (`setToast` is an event).
2. `openCamera` / `takePhoto` return while `state == recording` (lock-slide voice is not abandoned).
3. Tests that inject a stack `IPlatformServices` must `setPlatform(nullptr)` on unwire (`unwireCapture` already does). `create()` in unit tests uses `setProductionRootForTest` so AppData is not loaded.
4. Client must not include Host. K29 is a drain-site grep plus a Today-level transport spy, not a Client `ArtworkSession`.

Halifax walk brief pin **18** vs live manifest **17**: do not “fix”. Unique homes unchanged. `product_lock` boolean is unique homes + root `add_subdirectory` only.

## Tree (Keel)

Unique homes: `client/`, `host/`, `kit/`, `app/`. Features: `features/today`, `features/leave-by`. **No `features/group`.** **No Feature folders for briefs 15–18.**

| Path | Owns |
| --- | --- |
| `features/today` | TodayViewModel, ashore, TodayScreen, diary QML, CaptureBar, JournalGrain. URI `TripPlanner.Today`. Tests: `features/today/tests/`. |
| `features/leave-by` | LeaveByViewModel, engine, walk pack, GroupLine, LeaveByScreen. URI `TripPlanner.LeaveBy`. Tests: `features/leave-by/tests/`. |
| `client/` | JsonFileStore, fixtures, caches, SkinController, **`capture/`** (CaptureIndex, CaptureClock, CaptureController, CaptureSources), **`platform/`** (IPlatformServices stub), `qml/CaptureScreen.qml`. URI `TripPlanner.Skin`. Tests: `client/tests/` (incl. `fake/`, capture tests). |
| `host/` | PocketBase (`pb_hooks` / `pb_migrations` names kept), Qt channel, `DayTripRepository`, `host/tools/`. |
| `kit/` | TimeDomain, SlackLadder, GroupFeed, SyncChip, SkinCatalogue, TripData, DayIdentity*, `LeaveByTypes.h`, packs. |
| `app/` | main, SessionAttach, Fonts, shell QML (`AppFrame` overlay), Android, app-owned Qt tests, `app/tools/launch.ps1`. |
| `tools/` | Only `keel-check.ps1`, `keel-gate.json`, `verify.ps1`, `verify-ui.ps1`, `hook-require-model-tier.mjs`, `hook-block-destructive-git.mjs`. |

Configure: `cmake -S .` (not `-S client`). Launch: `app/tools/launch.ps1`. `TripPlannerApp.exe --page capture` opens the overlay. **Ctrl+T** cycles skins. Client gate: `tools/verify-ui.ps1`. Server gate: `tools/verify.ps1`.

`product_lock` is `true`. That boolean is **only** unique homes + root `add_subdirectory`. It is not the full Product-lock milestone in `docs/keel.md`.

Rule 7 named exceptions (still in force): Group is a leave-by sub-feature; production dest stays `Z:\Dad\Coding\TripPlanner\pb\`.

## Layer 2 (on)

Import DAG, leftover mapping, Feature CMake glob, secret/storage scans. Same as 08-27.

Allowed: app → Feature/Client/Host/kit; Feature → Client/Host/kit; Client → kit; Host → Client/kit. **Illegal: Feature → Feature, Client → Feature, Client → Host.** Today may include Host (`AssetChannel`) and Client (`CaptureController`). CaptureController must not include `ArtworkSession`.

## Gates (quoted from the runs)

This session (Brief 15 PR 2; client-only; server `tools/verify.ps1` **not** re-run):

```
PASS verify-ui  tests 43/43  coverage line 99.07 floor 99  branch n/a (MSVC reports no branch number)
```

Last full server gate remains the leftover-cleanup quote:

```
PASS  migrations 16/16  collections 35/35 ruled  assertions 2410/2410  coverage line 99.63 branch 95.36  clones 0
```

PR 1 was `verify-ui tests 42/42`; PR 2 added `tst_capture_controller` → **43/43**. Coverage floor walk skips `[\\/]tests[\\/]`. OpenCppCoverage `--excluded_sources` lists every owner `tests/` dir.

keel-check needs **pwsh** (PowerShell 7). Wrapper: `_work/run-verify-ui.cmd`. PATH must include `C:\Program Files (x86)\Microsoft Visual Studio\Installer`. Coverage walk must skip `_work` and `CMakeFiles`.

TDD first-red for PR 2 (keep the shape for PR 3):

```
FAIL!  : TstCaptureController::firstVoiceTakeToastsFirstUseAndWritesBytes()
   Actual   (h.cap.toast())                       : ""
   Expected (QStringLiteral("Saved to you only.")): "Saved to you only."
```

## Commands

```
pwsh -File tools/keel-check.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
cmd.exe /c D:\projects\tripplanner\_work\run-verify-ui.cmd
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\dev-build-test.ps1 -Target tst_capture_controller -Run
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\dev-build-test.ps1 -Target tst_capture_index -Run
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\dev-build-test.ps1 -Target tst_capture_clock -Run
```

Qt: `C:/Qt/6.11.1/msvc2022_64`.

## Next session

1. **Brief 15 PR 3** — voice via Qt Multimedia on the **app** target. Files named in `docs/design-brief-15-capture.md` ### PR 3 (~2234): `client/capture/QtMediaSource.cpp`, `client/CMakeLists.txt`, `tools/verify-ui.ps1`, `client/tests/tst_capture_voice.cpp`, `client/tests/tst_qt_capture_sources.cpp`. **Depends on PR 2 (done).**
   - `find_package` Multimedia on **TripPlannerApp**, not `TripPlannerClient` / `TripPlannerCore`. Client still uses `MediaSource`. `FakeMediaSource` stays the ctest path (`tst_capture_voice.cpp`).
   - `tst_qt_capture_sources.cpp` compiles `QtMediaSource.cpp` and calls `probe()` offscreen (expected: false, no hardware). K20.
   - `verify-ui.ps1` skip list next to `main.cpp` / `FaceProbe.cpp` (today around lines 563–564, **not** the brief’s stale 425–427) gains the single name `QtMediaSource.cpp`.
   - `Capture.level` from the source. Lock-slide already on the bar. Screen-off does not finalize. Deny toast `Need the mic`.
   - **K34:** no `voice-capture` library. One `MediaSource` seam. **K27:** Multimedia only under `client/capture/` and later `client/qml/capture/`. Network still forbidden there.
   - Still no Feature folder. Still do not touch `Destinations.qml`. CameraView / photo / video are PR 4–5.
2. **After PR 3:** PR 4 photo (can land with or after PR 3), then PR 5 video, PR 6 faces, PR 7 transcription, PR 8–10 import/scan/clock anchors. Spec: same brief `## PR Plan`.
3. **Not now:** Briefs 15–18 Feature folders. Live `:8091` folder rename. Do not mkdir `features/group`. Layer 3 Plumb/Bugbot only if Kelby wants it.
4. Do not deploy. Do not push. Production dest stays `Z:\Dad\Coding\TripPlanner\pb\`.
5. **New tracked root file** still needs leftover-map `allow` or a home. Do not add root `handoff.md` (kelby-mode) to this repo without that allow.

## Traps

- `git restore` / `checkout` of paths / `clean` / `reset --hard` are blocked. Rewrite files deliberately.
- Do not mkdir `features/group`. Do not mkdir Features for briefs 15–18. Capture is `client/capture/`.
- Only `TripPlannerNetwork` may list `Qt6::Network`. Feature/Client/kit/app Core must `tp_forbid_network`. Multimedia is **not** Network; it still must not land on Client/Core — app target only (PR 3).
- Host → Client is legal. Client → Host is not. Client → Feature is not. Feature → Feature is not.
- K9 offset is typed `DayIdentityRow::shipTimeOffsetMin` only — no `extra` bag. K21 never writes `device_local.json`.
- BIND_RE stays `Today|LeaveBy`. Toasts bind `Capture.toast`; do not put toast copy in QML literals.
- `create()` without `setProductionRootForTest` points at the developer AppData capture store.
- Halifax walk brief pin 18 vs live manifest 17: do not “fix”.
- Coverage skip for `QtMediaSource.cpp` is load-bearing (K20). Forgetting it fails verify-ui as “never loaded.”

## Progress files (gitignored `_work/`)

`_work/brief-15-pr2-review.md` — 0 open. `_work/brief-15-pr2-implementer.md`, `_work/brief-15-pr2-summary.md`. PR 1 review: `_work/brief-15-pr1-review.md`. Canonical maps: `docs/keel-refile-map.md`, `docs/keel-leftover-map.json`.
