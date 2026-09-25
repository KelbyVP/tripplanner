# wave-awt-memories-post-capture-hang — 07 fix r1

> **Rebase note (07b).** PR #99 has since landed on GitHub master as `fb012d2f`. This branch was
> rebased onto `origin/master` (4627925c): the four seams below now come from master's #99
> (`z: 25` loader, master's `closeCamera` mid-clip branch, master's `requestPermission`), and the
> wave's duplicate seam re-implementation and its tests were dropped. What remains of this commit
> is the M1 fix (150-tick photo backstop, `Camera stalled` wording, N2/N4 folds) plus the wave's
> own tests. See `07b-rebase.md` for the full reconciliation.

**Status: DONE.** Both majors closed in product code and tests; N1, N2 and N4 folded, N3 not (reason below). Branch `feat/awt-memories-post-capture-hang`, one commit on top of the reviewed tip `2476e159`. PR #99 is not pullable (repo private, `gh` absent, unauthenticated API 404), so per the review's alternative, **the four #99 seams are implemented on this branch directly**. Hard locks respected: no live Dad UI drive, no USB/ADB/sideload, no Spark model switches, no `assigned_model`/`prefer` edits, Gap 1/Gap 2 untouched.

**Verify evidence (local Linux, Qt 6.11.1/gcc_arm64, offscreen):**

- Full `ctest`: **127/131 green** — the 4 failures (`tst_artwork_pipeline_log`, `tst_qml_today`, `tst_qml_app`, `tst_qml_width_matrix`) were re-verified to fail identically with the fix stashed (pre-existing fixture/plugin-path issues, same as 05 recorded). Nothing new fails.
- Capture set green: `tst_capture_photo` (11.3 s), `tst_capture_video`, `tst_capture_voice`, `tst_capture_session`, `tst_capture_controller`, `tst_capture_index*`, `tst_capture_clock`, `tst_capture_storage`, `tst_capture_transcript`, `tst_qt_capture_sources`, `tst_qml_client` (carries `tst_camera_view.qml`).
- `all_qmllint` exit 0; CameraView.qml carries no diagnostics; the AppFrame.qml `unqualified` warnings are pre-existing (Onboarding/Update lines, present on base).
- `client/tools/word_budget_check.py` PASS (24/24) — toasts are C++ Capture strings, not at-rest chrome.
- **Red-before-green proven by construction:** product behavior files reverted to the reviewed tip with the new tests kept (`git checkout HEAD --` on `client/capture/CaptureSession.*`, `QtMediaSource.*`, `app/qml/AppFrame.qml`, `client/qml/capture/CameraView.qml`, keeping the `CaptureSources.h` interface) — all 12 new/changed assertions fail mechanically: both prompt tests (photo + voice ×2), `stillAfterOldWindowStillCommits` (old 60-tick limit aborts at ~3.4 s), `photoHarvestHangAbortsAndToasts` (old wording `Need the camera`), `midClipCloseAbortsAndCloses` (old Close is a silent no-op), `appFrameLoaderKeysOnCameraOpen` (no `z: 30`), both `150 : 300` source pins, `permissionRequestRaisesTheOsPrompt`, `test_touch_guard_sits_under_every_control`. Protection pins that must pass on old code do (`closeDuringVoiceRecordingKeepsRecording`, `cameraTapDuringHarvestKeepsSaving`, `holdToVideoFromPreviewStaysOpen`). Fix re-applied, rebuilt, all green.

---

## M1 — 3 s photo harvest backstop flips slow-but-legit stills to discard — CLOSED

Root complaint: a still landing in the 3–15 s band went from commit (old 300-tick window) to discard, with the permission-refusal sentence `Need the camera` while the camera is open, working, and merely slow; and only the never-lands leg was tested.

What changed:

- **Limit raised to the review's suggested band, mid-point:** photo harvest wait 60 → **150 ticks (7.5 s)**; voice/video keep 300 (15 s) — `client/capture/CaptureSession.cpp:546`. The backstop now covers first-still-after-preview latency, thermal throttle, and a loaded UI thread; it still beats the 15 s dead frame by half.
- **Own wording:** the timed-out photo no longer borrows the permission-refusal sentence. `finishHarvest` gained a `timedOut` flag (`client/capture/CaptureSession.cpp:559`, header `CaptureSession.h:119`); the photo-timeout branch toasts **`Camera stalled`** (`CaptureSession.cpp:575`) — the take was lost to the stall, the camera was not. Voice/video empty-stop wording (`Need the mic` / `Need the camera`) and every non-timeout path are byte-identical.
- **False-abort leg now tested:** `stillAfterOldWindowStillCommits` (`client/tests/tst_capture_photo.cpp:308`) parks a still, holds it past the **old** 60-tick window (~3.4 s), proves the session is still `saving` (old code would already have discarded it), then releases the take and proves it **commits** — row in the index, bytes on disk. Red on the old limit, green on 150.
- **Never-lands coverage kept and re-aimed:** `photoHarvestHangAbortsAndToasts` (`client/tests/tst_capture_photo.cpp:332`) now pins the `Camera stalled` wording, the 150-tick recovery, and a wall-clock assert `< 15 s` under a 20 s QTRY deadline.
- Source pins updated: `client/tests/tst_capture_session.cpp:182-183`, `client/tests/tst_capture_video.cpp:607-608` → `m_saveKind == kPhoto ? 150 : 300`.

**Device-step delta (supersedes 05-implement step 5 for the device pass):** a stalled viewfinder now recovers within ~7.5 s with `Camera stalled` (not ~3 s / `Need the camera`). Steps 1–4 unchanged.

## M2 — the four PR #99 open-time dead-control fixes — CLOSED (implemented; #99 not pullable)

`gh` is not installed and the origin remote is private/unauthenticated (`api.github.com` 404, `git ls-remote` denied), so the real #99 could not be brought over. All four seams are implemented on this branch:

1. **Mid-clip Close abort** — `closeCamera` gains a `kRecording && m_cameraOpen` branch before the early return (`client/capture/CaptureSession.cpp:643-665`): stops the tick, zeroes/restores `clipRemainS` + `clipAutoStopped`, aborts the media (bytes discarded), closes the camera, `idle`, toasts `Capture discarded`. Scoped to the camera: **voice recording keeps the early return** (no Close in its UI; its stop is release/lock-slide) — pinned by `closeDuringVoiceRecordingKeepsRecording` (`client/tests/tst_capture_voice.cpp:118`). Video behavior tested by `midClipCloseAbortsAndCloses` (`client/tests/tst_capture_video.cpp:262`): recording → Close → `idle`, camera closed, no row, no late commit after 150 ms, clean retake. Voice/video **saving** finalization stays protected exactly as 05 declared (both prior pins untouched and green).
   Supporting hardening in `QtMediaSource::abort()` (`client/capture/QtMediaSource.cpp:476-486`): an actively-recording recorder is stopped **before** its output file is removed (destructor's order), so the muxer's final flush cannot resurrect a partial file as garbage.
2. **OS permission request** — `MediaSource::requestPermission(MediaKind)` virtual, default carrying the probe answer so every existing fixture is untouched (`client/capture/CaptureSources.h:37-40`). `QtMediaSource::requestPermission` (`client/capture/QtMediaSource.cpp:428-444`) requests `android.permission.CAMERA` (Photo/Video) or `RECORD_AUDIO` (Voice) via `QtAndroidPrivate::requestPermission` + `waitForFinished` — the same pattern `AndroidLibraryScanner::requestAccess` uses — and returns the grant; non-Android returns false (desktop refusal path unchanged, fail-closed). `CaptureSession::ensurePermitted` (`client/capture/CaptureSession.cpp:599-607`) is the one consent step before any refusal toast, wired into `openCamera` (:615), `takePhoto` (:687), `startVoice` (:484), `startVideo` (:724). `denied` state and wording unchanged. Tests: prompt-then-grant (`promptThenGrantOpensTheCamera`, `client/tests/tst_capture_photo.cpp:360`; `promptThenGrantRecords`, `client/tests/tst_capture_voice.cpp:107`) and prompt-then-refuse with repeated prompting per tap (`promptThenRefuseStaysDenied`, photo + voice); source pin `permissionRequestRaisesTheOsPrompt` (`client/tests/tst_qt_capture_sources.cpp`).
3. **Camera Loader z-order** — `app/qml/AppFrame.qml:156-165`: camera loader `z: 2` → **`z: 30`**, above onboarding (10) and the update dialog (20), per v2 spec §2.1c/§4 item 5 ("the viewfinder is never obscured"). Pinned in `appFrameLoaderKeysOnCameraOpen` (`client/tests/tst_capture_video.cpp:329-348`): the block around `active: Capture.cameraOpen` carries `z: 30` and onboarding/update keep `z: 10`/`z: 20`.
4. **VideoOutput touch steal** — `client/qml/capture/CameraView.qml:23-30`: an event-swallowing `MouseArea` (`objectName: "cameraTouchGuard"`, anchors.fill) sits over the viewfinder and under every control, so Android's VideoOutput cannot eat taps and nothing falls through to the shell. Quality chips gained objectNames (`cameraQualitySmooth`/`cameraQualityStandard`, `CameraView.qml:66-69,82`) as the test seam. Structural test `test_touch_guard_sits_under_every_control` (`client/tests/qml/tst_camera_view.qml`) proves the guard is enabled and that Close, the shutter, and the quality row all stack above it.

**Merge note for the future #99:** the review warned a #99 merge would conflict inside `closeCamera`. That conflict is now between two *implementations of the same fix*; on any future pull of #99, take this branch's `closeCamera` wholesale (it also carries the photo-dismiss block) and discard #99's rewrite of the same guard.

---

## Nits

- **N1 (folded):** hang-test timing re-based onto the new limit — nominal 7.5 s, wall assert `< 15 s` (2× headroom vs the old 3 s/8 s = 2.67×), QTRY deadline 20 s (`client/tests/tst_capture_photo.cpp:313,340-342`).
- **N2 (folded):** both dismiss branches now clear `m_saveKind`/`m_afterSave` so the invariant is local to `closeCamera` (`client/capture/CaptureSession.cpp:631-632,651-652`).
- **N3 (not folded — deliberate):** the two dismiss tests still share their shape (`client/tests/tst_capture_photo.cpp`). Extracting a shared harness helper buys four lines and costs the red-first readability the 05 record leans on; the review's own disposition said do not block on it. Left as-is.
- **N4 (folded):** `cameraSaving` label `y: 12` → `y: 8`, aligned with the Close/quality row (`client/qml/capture/CameraView.qml:54`).

## Scope discipline

Product files touched: `client/capture/CaptureSession.{h,cpp}`, `client/capture/CaptureSources.h`, `client/capture/QtMediaSource.{h,cpp}`, `client/qml/capture/CameraView.qml`, `app/qml/AppFrame.qml` — capture surface only. No `client/memories/`, no event/occasion surface, no Spark/`assigned_model`/`prefer`, no host changes. No push, no PR, no publish; device verification (now including the ~7.5 s / `Camera stalled` backstop check and the permission-prompt flow on K-8) remains Kelby's device pass per 05 step 1–5 as amended above.
