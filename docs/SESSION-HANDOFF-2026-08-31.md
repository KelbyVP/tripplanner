# Session handoff 2026-08-31 — Brief 15 PRs 5–10 complete

Give the next session this file. Do not deploy. Do not push. Do not open a PR unless Kelby says so.

`docs/SESSION-HANDOFF-2026-08-30.md` is the PR 4 stamp (CameraView + stills). Dated `SESSION-HANDOFF-2026-08-23` through `08-30` stay historical. Root `handoff.md` is kelby-mode council, **not** this product path. `docs/keel-leftover-map.json` already `allow`s that untracked root file so keel-check does not fail; do not stage `handoff.md`.

## Where you are

Repo `D:\projects\tripplanner`. Branch `brief-14/group-positions`, **ahead of origin by 15** before this docs commit (PRs 5–10 only; origin already holds PR 4 `07bfdf9`). Do not push.

Quoted before this docs commit (`git status -sb` / `git log origin/brief-14/group-positions..HEAD --oneline`):

```
## brief-14/group-positions...origin/brief-14/group-positions [ahead 15]
?? handoff.md
4d520e7 fix: cache fallback boot id for the process in Brief 15 PR 10
87d53c5 fix: keep R0 first and distinct GPS wall vs UTC for Brief 15 PR 10
fccdde9 fix: address review feedback for Brief 15 PR 10 clock anchors
e6b75bf Add clock anchors and the Needs-a-day shortlist for Brief 15 PR 10.
3f10071 fix: address review feedback for Brief 15 PR 9 library scan
b6b0ad5 Add library scan, grouping, and day correlation for Brief 15 PR 9.
806a7a6 fix: read Android import filename from DISPLAY_NAME
ae500d0 fix: address review feedback for Brief 15 PR 8 photo import
602d469 Add full-resolution photo import through the system picker for Brief 15 PR 8.
09b9208 fix: address review feedback for Brief 15 PR 7 voice transcription
1256024 Add on-device voice transcription via adopted SpeechController for Brief 15 PR 7.
070b4c3 fix: address review feedback for Brief 15 PR 6 face index
5efe04e Add idle per-scope face index and users enrollment fields for Brief 15 PR 6.
fcc51f6 fix: address review feedback for Brief 15 PR 5 video capture
392fd58 Add 1080p60 video capture, poster, and storage guard for Brief 15 PR 5.
```

| What | State |
| --- | --- |
| Work | Brief 15 PRs 5–10 product + review-fix commits, tip `4d520e7`. |
| Also local | PR 1–4 already on origin at `07bfdf9`. |
| Origin tip | `07bfdf9` Record Brief 15 PR 4 CameraView on the 2026-08-30 handoff. |
| This file | On the branch tip after the docs commit. Confirm with `git log -1 --oneline`. |
| Production | Still `:8091` at `Z:\Dad\Coding\TripPlanner\pb\`. Copy dest unchanged. Do not restart/deploy. Migration `017_face_enrollment.js` is **in the tree only**. |

`master` is still `38f86e6`. No GitHub PR for this branch. Ignore draft GitHub PRs 25–33.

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

Capture still under `client/capture/`, `client/faces/`, `client/speech/`, `client/qml/capture/`. **No Feature folder.** Multimedia on the **app** target and `tst_qt_capture_sources` only. Client QML may `DEPENDENCIES QtMultimedia`. Client must **not** link `Qt6::Multimedia`. **Do not touch `Destinations.qml`.**

## Tree (Keel)

Unique homes: `client/`, `host/`, `kit/`, `app/`. Features: `features/today`, `features/leave-by`. **No `features/group`.** **No Feature folders for briefs 15–18.**

`product_lock` is `true`. That boolean is **only** unique homes + root `add_subdirectory`.

## Gates (quoted)

Latest client (PR 10 close):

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

1. **Brief 15 is built.** Next product briefs are **16 Ports, 17 Pack, 18 Memories**. Specs: `docs/design-brief-16` / `17` / `18`. Brief 18 consumes this CaptureIndex (review, purge, albums, share). Screening still has no owner (K10): no promotion path and no share path until it does.
2. **Not now:** Briefs 15–18 Feature folders. Live `:8091` folder rename. Do not mkdir `features/group`. Layer 3 Plumb/Bugbot only if Kelby wants it.
3. Do not deploy. Do not push. Production dest stays `Z:\Dad\Coding\TripPlanner\pb\`. Applying `017` to `:8091` is an ops step Kelby must authorize; migrations apply through `migrate-up.mjs` with a libs-only `pb_hooks` **before** hooked start.
4. Root `handoff.md` stays untracked (leftover-map `allow` already present).

## Traps

- `git restore` / `checkout` of paths / `clean` / `reset --hard` are blocked. Rewrite files deliberately.
- Do not mkdir `features/group`. Capture is `client/capture/`. Faces `client/faces/`. Speech `client/speech/`.
- Only `TripPlannerNetwork` may list `Qt6::Network`. Multimedia must not land on Client/Core — app target + `tst_qt_capture_sources` only.
- Host → Client is legal. Client → Host is not. CaptureController must not include `ArtworkSession`.
- K9 offset is typed `DayIdentityRow::shipTimeOffsetMin` only. K21 never writes `device_local.json`.
- BIND_RE stays `Today|LeaveBy`. Toasts bind `Capture.toast`.
- Halifax walk brief pin **18** vs live manifest **17**: do not “fix”.
- `probe()` stays false offscreen. No `QEventLoop` / `processEvents`.
- `CameraView` Loader follows `cameraOpen`, not `state === "preview"`.
- Video `finishStill` fills poster only. Hang toasts: photo/video `Need the camera`; voice `Need the mic`.
- Indexing faces is idle only. A take records zero detector calls.
- Scan never auto-imports. Eye never hides a frame. Grouping never full-decodes.
- Windows clock rungs R1/R2/R5 stay disabled until W4.
- Do not delete `ESCAPE_SHIP_TIME_OFFSET_MIN` row **2026-10-13**.

## Progress files (gitignored `_work/`)

`_work/brief-15-pr5-review.md` through `_work/brief-15-pr10-review.md` — 0 open at close. Matching `*-summary.md` and `*-progress.md`. Canonical maps: `docs/keel-refile-map.md`, `docs/keel-leftover-map.json`.
