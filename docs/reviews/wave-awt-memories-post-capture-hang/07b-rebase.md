# wave-awt-memories-post-capture-hang — 07b rebase

**Status: DONE.** `feat/awt-memories-post-capture-hang` rebased onto `origin/master` (4627925c,
which carries PR #99 as fb012d2f and #100). The local-only spark master commits (skin category
map, TP-1 phrases, capture-v2 amend-r1) are **not** on this branch. Pushed to GitHub
(force-with-lease over the pre-rebase tip 4ab2f664). Master untouched.

## Tip

| | |
|---|---|
| Code tip | `135116f9` — fix r1 (7.5 s photo backstop, own timeout wording) |
| Commit 1 | `7a4720c9` — dismiss during still saving + 3 s photo harvest backstop |
| Report commit | this file, one docs-only commit on top of the code tip |
| Base | `4627925c` origin/master (fb012d2f #99 + 4627925c #100) |

## What landed (diff vs origin/master, 9 files)

- `client/capture/CaptureSession.cpp/.h` — the hang fix: `closeCamera` dismisses during
  `kSaving` when `m_saveKind == kPhoto` (tick stopped, harvest aborted, camera closed, `idle`,
  `Capture discarded` toast, N2: `m_saveKind`/`m_afterSave` cleared); voice/video saving keep
  #99's early return. M1: photo harvest wait 60 → **150 ticks (7.5 s)**, voice/video keep 300;
  `finishHarvest(take, bool timedOut = false)`; a timed-out photo toasts **`Camera stalled`**
  instead of the permission-refusal sentence.
- `client/qml/capture/CameraView.qml` — `cameraSaving` (`Saving...`) indicator, `y: 8` (N4), so a
  pending never reads as a silent freeze.
- Tests — wave-owned: `pendingStillDismissAbortsHarvest`, `pendingStillFromPreviewDismissCloses`,
  `dismissDuringSavingThenRetakePersists`, `photoHarvestHangAbortsAndToasts` (150 ticks /
  `Camera stalled` / wall `< 15 s`), `stillAfterOldWindowStillCommits` (3.4 s-old-window still
  still commits), source pins `m_saveKind == kPhoto ? 150 : 300` in tst_capture_session /
  tst_capture_video, saving-state pins in `cameraViewExistsAndPinsSource`, and the voice
  protection pin `closeDuringVoiceRecordingKeepsRecording` (guards #99's new mid-clip Close
  branch — voice keeps recording; master's #99 has no equivalent pin).
- Wave docs `05-implement.md`, `07-fix-r1.md` (07 carries a rebase note pointing here).

## Dropped as duplicate #99 re-implementation (master's #99 stands)

- Seam 1: wave's `closeCamera` mid-clip recording branch (master's landed in fb012d2f), plus the
  `QtMediaSource::abort()` recorder-stop-before-remove hardening that supported it (not hang/M1
  scope; follow-up candidate for a #99 fix-up).
- Seam 2: wave's `ensurePermitted` + `requestPermission` plumbing in `CaptureSession` — master's
  fb012d2f direct `requestPermission` call sites and `QtMediaSource` impl remain.
- Seam 3: wave's camera-loader `z: 30` + comment in `app/qml/AppFrame.qml` — master uses `z: 25`
  with its own pins; `AppFrame.qml` has **zero** diff on this branch.
- Seam 4: wave's `cameraTouchGuard` + quality objectNames in `CameraView.qml` — master's rewrite
  solves touch-stealing with an inset `enabled: false` VideoOutput; `tst_camera_view.qml`,
  `tst_qt_capture_sources.cpp` have zero diff.
- Wave's duplicate seam tests: `promptThenGrantOpensTheCamera`, `promptThenRefuseStaysDenied`
  (photo+voice), `midClipCloseAbortsAndCloses`, `appFrameLoaderKeysOnCameraOpen` (z: 30 variant),
  `permissionRequestRaisesTheOsPrompt`, `test_touch_guard_sits_under_every_control` — master's
  #99 tests cover the same seams.

## Conflicts resolved (rebase `--onto origin/master 76868cc8`)

- `CaptureSession.cpp` (both commits): commit 1 — dismiss block inserted **before** master's
  `kSaving` early return; commit 2 — kept master's recording branch wholesale, removed the wave's
  duplicate branch and `ensurePermitted` function/call sites that auto-merged in, kept 150/`Camera
  stalled`/N2 hunks.
- `CameraView.qml` (both): tangle from master's 227-line rewrite resolved by taking master's file
  and re-adding only the `cameraSaving` label (y: 12 in commit 1, N4 `y: 8` in commit 2).
- `CaptureSources.h`, `QtMediaSource.cpp/.h`, `AppFrame.qml`: resolved to master's versions
  (`git checkout --ours`) — zero diff on the branch.
- `tst_capture_photo.cpp` auto-merged both rounds; de-duplicated by hand (kept master's #99 slots
  + wave's dismiss/hang slots, dropped the wave's prompt-then-* pair).
- `tst_capture_session/video.cpp` pins: 300 → 60:300 (commit 1) → 150:300 (commit 2).
- `tst_capture_voice.cpp`: kept `closeDuringVoiceRecordingKeepsRecording`, dropped the two
  prompt tests.
- Commit 2's message amended: "the four #99 seams" claim removed (they now come from master).

## Test results (local Linux, Qt 6.11.1/gcc_arm64, offscreen, Release)

- Capture set: **12/12 green** — `tst_capture_index(.5s)`, `tst_capture_index_import`,
  `tst_capture_clock`, `tst_capture_controller`, `tst_capture_session`, `tst_capture_voice`
  (15.5 s), `tst_capture_photo` (11.3 s, carries the 3.4 s old-window wait + 7.5 s backstop),
  `tst_capture_video` (31 s), `tst_capture_storage`, `tst_capture_transcript`,
  `tst_qt_capture_sources`, `tst_qml_client` (carries `tst_camera_view.qml`).
- New/M1 assertions pass by name: `stillAfterOldWindowStillCommits`,
  `photoHarvestHangAbortsAndToasts`, `pendingStillDismissAbortsHarvest`,
  `dismissDuringSavingThenRetakePersists`, `closeDuringVoiceRecordingKeepsRecording`.
- Full `ctest`: **133/135 green**. The 2 failures (`tst_artwork_pipeline_log`, `tst_qml_today`)
  were re-run on a pristine `origin/master` build (/tmp/opencode/tp4-master, same Qt) and **fail
  identically there** — pre-existing base failures, not introduced by the rebase. (The 05/07
  records' other two known-fail names, `tst_qml_app`/`tst_qml_width_matrix`, pass here after a
  full build.)
- `TripPlannerClient_qmllint` target exit 0; zero diagnostics on touched files (the 78 warnings
  are pre-existing in onboarding/trip screens).
- `client/tools/word_budget_check.py` PASS (24 at-rest chrome words, unchanged — toasts are C++
  Capture strings).

## Push

- `git push --force-with-lease origin feat/awt-memories-post-capture-hang` — done from the
  `_work/wt-post-capture-hang` worktree; remote tip moved 4ab2f664 → the report commit on top of
  `135116f9` (spark key read-write). `refs/heads/master` not pushed, not touched.
