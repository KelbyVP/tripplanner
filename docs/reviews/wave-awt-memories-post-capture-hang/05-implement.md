# wave-awt-memories-post-capture-hang — 05 implement

Branch: `feat/awt-memories-post-capture-hang` (no push to main, no merge, no publish).

## Root cause

Binding repro: take picture → UI hangs on the frozen still → Close and shutter dead → kill/reopen → picture gone.

Three layers stack into that hang after PR #99 (0.6.12):

1. **Close is a silent no-op while saving.** `CaptureSession::closeCamera` early-returns on
   `kSaving` (`client/capture/CaptureSession.cpp`). PR #99 fixed the open-time dead controls and
   left Close blocked during `kSaving` by design, so once a still is in flight the only visible
   affordance does nothing.
2. **The Android still harvest can stall forever with no error signal.**
   `QtMediaSource::captureStill` always returns false and parks the take on `pendingStop`
   (`client/capture/QtMediaSource.cpp`); on the device the `imageCaptured`/`errorOccurred`
   callbacks occasionally never fire, so the session sits in `kSaving` waiting on a harvest that
   never lands and never commits.
3. **The only backstop was silent and slow.** `onCaptureTick` waited 300 ticks (15 s) before
   aborting, with no status text in `CameraView.qml` — the frozen frame read as a dead app, so the
   user killed it inside the window. Bytes were never committed, so the picture was gone.

## Fix

Product intent change: **after a still, the user can always dismiss, and a stalled harvest
recovers in seconds.**

- `client/capture/CaptureSession.cpp`
  - `closeCamera` during `kSaving` with `m_saveKind == kPhoto`: stops the tick, aborts the
    pending harvest (bytes discarded — `MediaSource::abort()` clears pendingStop and the
    harvested result; for `QtMediaSource` the follow-up `stop(nullptr)` also stops the camera
    and drops the impl), closes the camera, sets `idle`, toasts `Capture discarded`.
    Voice/video saving keep the PR #99 behavior (recorder finalization stays protected).
  - `onCaptureTick` harvest wait is now per-kind: photo aborts after 60 ticks (3 s), voice/video
    keep 300 ticks (15 s). A stalled still self-recovers to preview with the existing
    `Need the camera` toast instead of freezing for 15 s.
- `client/qml/capture/CameraView.qml`
  - `cameraSaving` label (`Saving...`, visible while `Capture.state === "saving"`) so a pending
    never reads as a silent freeze; Close stays tappable and now actually dismisses.
- No change to `QtMediaSource` state machine itself: the abort + stop path already discards
  bytes safely (in-flight callbacks land on an impl that is then dropped; `activeChanged` capture
  retry is guarded by `pendingStop`).

## Tests (written first, red before the fix)

`client/tests/tst_capture_photo.cpp` — replaced the `pendingStill*` tests that asserted Close
stays blocked during saving:

- `pendingStillDismissAbortsHarvest` — Close during photo saving dismisses: `idle`, camera
  closed, media `pendingStop` cleared, `Capture discarded` toast, index stays empty even after
  event-loop turns (no silent late commit).
- `pendingStillFromPreviewDismissCloses` — same from `preview`.
- `dismissDuringSavingThenRetakePersists` — after dismiss, reopen + retake commits: CaptureIndex
  has the photo row and the raw bytes persist on disk under the media root.
- `photoHarvestHangAbortsAndToasts` — hung still recovers to `denied` + `Need the camera`
  toast, `pendingStop` cleared, and wall-clock recovery under 8 s (pins the 3 s backstop;
  previously the same test needed ~15 s).
- `cameraViewExistsAndPinsSource` now also requires the saving indicator
  (`Capture.state === "saving"`, `objectName: cameraSaving`).

`client/tests/tst_capture_session.cpp` + `client/tests/tst_capture_video.cpp` — updated the
source pins from `m_saveTicks < 300` to the per-kind wait `m_saveKind == kPhoto ? 60 : 300`.

Red/green proof: with only the test edits applied, 5 tests failed
(`cameraViewExistsAndPinsSource`, both dismiss tests, retake-persist, hang timing — the old build
needed 14.85 s for the hang). After the implementation, all pass.

## Verify evidence (local Linux, Qt 6.11.1/gcc_arm64, offscreen)

- `ctest` — green: `tst_capture_photo` (3.4 s, was 15.4 s), `tst_capture_video`,
  `tst_capture_voice`, `tst_capture_session`, `tst_capture_controller`, `tst_qt_capture_sources`.
- Full suite 127/131 green; the 4 failures (`tst_artwork_pipeline_log`, `tst_qml_today`,
  `tst_qml_app`, `tst_qml_width_matrix`) reproduce on the base commit with the fix stashed —
  pre-existing Windows-path fixture / untracked `client/qml/emergency/` issues, untouched here.
- `all_qmllint` target exit 0; no CameraView diagnostics.
- `verify-ui.ps1` itself is a Windows PowerShell 5.1 gate (MSVC + OpenCppCoverage) — no pwsh on
  this box, so run it on the dev machine before merge; the static rules it enforces on touched
  paths were checked by hand (`client/capture/*` + `client/qml/capture/*` are in the QtMultimedia
  allowlist, no network tokens, no toast literals in QML, `verifyUiAllowsClientCmakeMultimedia`
  green).

## Device verification (Kelby repro)

1. Channel build from this branch. Open Today → capture → camera.
2. Take a picture normally → expect `Photo saved`, back to viewfinder, picture in Memories
   CaptureIndex (reopen the app: row still there).
3. Repro path: take a picture and immediately tap **Close** while the frame is frozen → expect
   `Capture discarded` toast, camera closes to Today immediately, no row in CaptureIndex.
4. Reopen camera and retake → expect a normal save (no stuck state after the discard).
5. Stall backstop: if the freeze ever reappears and you do nothing, the viewfinder must come
   back within ~3 s with the `Need the camera` toast — never a 15 s dead frame.

## Hard locks respected

Live house wins (device flow above); no Spark model switches; no `assigned_model`/`prefer` edits;
TripPlanner only; no Gap1/2 scrapbook.
