# wave-awt-memories-post-save-empty — 01 implement

Branch: `feat/awt-memories-post-save-empty` (cut from `origin/master` `1ef2edef` = channel
build 0.6.13). No push, no merge, no publish.

## Root cause (per 00-survey classification B, confirmed in code)

The binding repro is shutter alone: tap → "Saving…" → ~5-8 s frozen on the still → back to
Memories empty ("Nothing captured."), nothing in Android Photos. The survey's primary
classification holds: **a write failure — the take's bytes and index row were never
committed.** Two concrete silent writers' failures exist at 0.6.13, and this wave fixes both
plus the blindness that made them indistinguishable on the device:

1. **Harvest stall → backstop discard (primary).** `QtMediaSource::captureStill` parks the
   take on `pendingStop`; on the device the `imageCaptured`/`errorOccurred` callbacks
   occasionally never fire. `onCaptureTick` waited 150 ticks (7.5 s) and then aborted and
   discarded the take *by design* — `CaptureSession.cpp:551-553` — leaving preview plus a
   "Camera stalled" toast **nothing rendered** (survey §B.3: zero QML consumers of
   `Capture.toast` anywhere). The observed ~5-8 s window is the backstop window; the photo
   the repro loses is exactly this discarded take. The activeChanged re-capture seam
   (`QtMediaSource.cpp:262-266`) only covers an inactive-becoming-active camera, never a
   dropped callback on an active one.
2. **Silent commit failure (secondary, same symptom).** `finishHarvest`'s
   `if (!commitTake(kind, take))` returned to preview with **no toast and no log**
   (`CaptureSession.cpp:583-586`), and `FileCaptureIndex::commitFile`'s early failure legs
   (blocked index, empty payload, poster/media write) returned `false` before any `qWarning`
   (`CaptureIndex.cpp:550-588`; only the post-append rollback logged). A blocked or failing
   index reproduces the empty-Memories repro with zero on-screen or logcat evidence.
3. **The reload path was never the bug** (survey §B.1, now pinned): commit success already
   ran `refreshRecent()` → `CaptureController::recentChanged`, and Memories reads the same
   `FileCaptureIndex` instance. But the refresh reached the memories page only through the
   QML `Connections` block in `AppFrame.qml:387-396`, which exists only while that page
   delegate is instantiated — true only because the camera opens from Memories. The
   dependency was implicit; it is now structural.

Gallery/MediaStore absence stays **out of scope by design** (survey §A.8/§B.6): no MediaStore
writer exists anywhere in the codebase, the row is stamped `backup=local_only`, and adding a
gallery export is a separate product decision (Brief 15), not part of this fix.

The ~5 s freeze itself is the prior wave's confirmed-good behavior (Close stays tappable;
phase-2 encode is sub-second main-thread jank, survey §C) — this wave does not regress it and
shortens the worst case below.

## Fix

Product intent change: **a stalled still is re-requested before it is discarded, and every
terminal capture outcome is visible on the device and in logcat.**

- `client/capture/CaptureSession.cpp` / `.h`
  - `onCaptureTick` backstop branch: before the 150-tick photo abort, attempt **one bounded
    re-request** via the new `MediaSource::retryStill()` seam. One-shot (`m_stillRetried`);
    the second stall aborts as before. Voice/video keep the 300-tick window unchanged, and
    the `m_saveKind == kPhoto ? 150 : 300` expression the source pins name is unchanged.
  - `finishHarvest` empty-take leg: `qWarning("capture take lost kind=… timedOut=…")` — the
    logcat marker for the backstop discard.
  - `finishHarvest` and `takePhoto` commit-failure legs: `qWarning("capture commit failed
    kind=… bytes=…")` + toast **"Could not save"** (new distinguishable wording, C++ side so
    it stays inside the QML toast-literal ban; suppressed when storage-full already spoke and
    set its own state).
  - `commitTake` success: `qWarning("capture committed kind=… id=… path=… bytes=…")` with the
    absolute media path — the marker the device verdict needs in logcat.
  - `takePhoto` resets `m_stillRetried`; `closeCamera` photo-saving branch clears it.
- `client/capture/CaptureSources.h`
  - `MediaSource::retryStill()` virtual, default `false` (no rescue capability → session
    aborts exactly as before). `FakeMediaSource` implements it with `setRescueDelivers` /
    `setRescueStalls` / `rescues()` knobs (test seam only; default behavior unchanged).
- `client/capture/QtMediaSource.cpp` / `.h`
  - `retryStill()`: only while a take is parked (`pendingStop && !harvested`) and the camera
    is still active, clear `failed` and `imageCapture->capture()` again on the same impl. It
    never aborts, resets, or harvests the parked take; a dead camera answers `false` so the
    session aborts as today. Offscreen behavior unchanged (no impl → `false`).
- `client/capture/CaptureIndex.cpp`
  - `commitFile` early failure legs now log: `commitFile refused: index blocked or root
    empty`, `commitFile refused: empty payload`, `commitFile failed: poster write …`,
    `commitFile failed: media dir …`, `commitFile failed: media write …` — the survey's
    silent-forever blocked-index case is now visible in logcat.
- `client/qml/capture/CameraView.qml`
  - New `cameraToast` label (`Text { text: Capture.toast; visible: Capture.toast.length > 0 }`)
    beside `cameraSaving`. Every capture sentence ("Photo saved", "Camera stalled",
    "Could not save", "Capture discarded", "Storage is low", first-use "Saved to you only.")
    is now rendered instead of write-only. No literals in QML; bare `Skin.kraft` (no
    conditional raw-role pick); same text-scale as the saving label.
- `app/SessionAttach.cpp`
  - `pointMemoriesAt` adds a direct C++ connection `CaptureController::recentChanged` →
    `g_memories->refresh()` (disconnected on the null-session path, re-pointed on re-attach,
    receiver context = the VM). A commit now reaches the memories list with no tab switch and
    no QML delegate alive; the AppFrame `Connections` block stays as the second path.

## Tests (written first, red before the fix — 6 failures reproduced)

- `client/tests/tst_capture_photo.cpp`
  - `stalledStillRescueReRequestsAndCommits` — stall → one re-request → commits; pins
    `rescues() == 1`, photo row + bytes on disk, "Saved to you only."
  - `stalledStillRescueStallsAgainAborts` — rescue accepted but take never lands → aborts in
    the second 7.5 s window: "Camera stalled", empty index, wall clock < 24 s.
  - `photoCommitFailureToastsCouldNotSave` / `photoCommitFailureFromPreviewToastsCouldNotSave`
    — failed commit is distinguishable from success and from a stall (state + wording), index
    stays empty.
  - `cameraViewExistsAndPinsSource` extended: `Capture.toast` must be rendered and the label
    must carry `objectName: cameraToast`.
- `client/tests/tst_capture_session.cpp` — `controllerLosesTickCommitAndRankBodies` extended:
  `retryStill()` in the backstop branch and `m_stillRetried` one-shot flag.
- `client/tests/tst_qt_capture_sources.cpp` — `stillRescueReRequestsOnTheLiveCamera`: the
  QtMediaSource rescue re-requests `imageCapture->capture()` only while parked/unharvested,
  never aborts or harvests empty, and answers `false` on a dead camera.
- `client/tests/tst_memories_view_model.cpp` — `commitThenRefreshShowsRowWithoutTabSwitch`:
  commit through a real `FileCaptureIndex`, run the AppFrame-equivalent `refresh()`, pin
  "row + thumbnail without a tab switch; empty plate clears" (write-vs-reload classification
  never re-litigated).
- `app/tests/tst_session_attach.cpp` — `memoriesRefreshesOnRecentChangedWithoutQml`: shutter
  auto-save through the wired controller → memories list gains the item with no tab switch,
  no QML `Connections`, no restart; pins the `CaptureController::recentChanged` connection in
  `SessionAttach.cpp`.
- `client/tests/qml/tst_camera_view.qml` — `test_toast_label_renders_capture_sentences`: a
  real controller sentence renders in `cameraToast` and the label tracks the property.

Red/green proof: with only the test edits applied (plus the inert fake seam), 6 tests failed
(`stalledStillRescue*` ×2, `photoCommitFailure*` ×2, `cameraViewExistsAndPinsSource`,
`stillRescueReRequestsOnTheLiveCamera`, `memoriesRefreshesOnRecentChangedWithoutQml` — the
rescue tests timed out at the old discard behavior). After the implementation, all green.

## Verify evidence (local Linux, Qt 6.11.1/gcc_arm64, offscreen, Release)

- Full `ctest`: **133/135 green**. The 2 failures (`tst_artwork_pipeline_log`, `tst_qml_today`
  — `JournalPhoto::test_injected_cache_file_is_the_image_source`) reproduce **identically on
  the untouched base commit `1ef2edef`** (built and run in a separate worktree: same 9+1 and
  26+1 shapes) — pre-existing, unrelated to capture, untouched here. (The prior wave's
  07b-rebase recorded the same class of base failures; two of those four are fixed since.)
- Touched binaries green: `tst_capture_photo` 25/25 (33.9 s — includes the two ~7.5 s/15 s
  backstop windows), `tst_capture_session` 9/9, `tst_qt_capture_sources` 21/21,
  `tst_memories_view_model` 21/21, `tst_session_attach` 26/26, `tst_qml_client` 56/56,
  `tst_capture_video` 30.9 s green, `tst_qml_app` + `tst_qml_width_matrix` green.
- `all_qmllint` target exit 0 (one pre-existing unqualified-access warning in
  `app/qml/components/TravelItemSection.qml`, untouched by this wave).
- `verify-ui.ps1` itself is a Windows PowerShell 5.1 gate (MSVC + OpenCppCoverage) — no pwsh
  on this box, so run it on the dev machine before merge; the static rules it enforces on
  touched paths were checked by hand: no-network tokens clean in all touched files; no toast
  literals in QML; multimedia-scope untouched (no new `Qt*Multimedia*` references outside the
  `client/capture` + `client/qml/capture` + named-CMake allowlist); one-colour-owner clean
  (bare `Skin.kraft`, no conditional raw-role pick, no colour-as-function); capture-monotonic
  clean (no clock tokens added); `CaptureSession.cpp` keeps the pinned
  `m_saveKind == kPhoto ? 150 : 300` wait expression.

## Device verification (Kelby, channel build from this branch)

1. Open Memories → take row → shutter (auto-save path, no separate Save control).
2. **Normal path:** expect "Photo saved" (first-ever capture: "Saved to you only.") rendered
   in the viewfinder chrome, viewfinder returns, and the new thumbnail visible in Memories
   immediately — no restart, no tab switch.
3. **Stall path (the repro):** if the still stalls, expect within ~7.5 s ONE re-request
   (`adb logcat` marker `photo harvest stalled; re-requested the still`), then the photo
   commits — Memories shows it. If the second window also stalls, expect the viewfinder back
   by ~15 s with "Camera stalled" rendered on screen — never a silent empty return.
4. **Verdict from logcat** (the wave's classification step): one of
   `capture committed kind=photo id=… path=… bytes=…` (write landed; a subsequent empty
   Memories would now be a reload bug — pinned impossible by tst_memories_view_model),
   `capture commit failed kind=… bytes=…` plus `commitFile failed/refused: …` (write leg
   named), or `capture take lost kind=photo timedOut=1` after two stalls (hardware/camera
   service). `index_corrupt` appearing means the blocked-index silent killer — now logged
   every commit attempt.
5. Freeze check: Close stays tappable the whole saving window (prior-wave fix), and the
   0.6.13 multi-second dead-frame must not return.
6. Android Photos absence is expected and out of scope (`backup=local_only`, survey §A.8);
   do not count it against this fix.
7. Discard still works: tap Close during "Saving…" → "Capture discarded" rendered, no row in
   Memories, retake commits.

## Hard locks respected

Live house wins (device flow above); no Spark model switches; no `assigned_model`/`prefer`
edits; TripPlanner only; feat branch only — no push to main/master, no merge, no publish.
