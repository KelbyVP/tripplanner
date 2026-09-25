# wave-awt-memories-post-capture-hang — 08 code review r2

**Branch reviewed:** `feat/awt-memories-post-capture-hang`, tip `ca95bec0` (docs-only report commit on top of code tip `135116f9`), diffed against the new merge-base with `master` — `4627925c` (origin/master, which carries **PR #99 as `fb012d2f`** and #100). No PR exists and none was created.

**What changed since 06:** the branch was rebased onto origin/master (07b-rebase). Master now carries #99 itself, so the wave's duplicate #99 seam re-implementation and its tests were dropped; what remains of the product diff is 9 files: `CaptureSession.{cpp,h}`, `CameraView.qml`, `tst_capture_photo.cpp`, `tst_capture_session.cpp`, `tst_capture_video.cpp`, `tst_capture_voice.cpp`, plus the wave docs. `QtMediaSource.{cpp,h}`, `CaptureSources.h`, `AppFrame.qml`, and `tst_camera_view.qml` have **zero diff** vs master — measured, matching 07b's claim.

**Verification basis:** every file cite below was re-read at the branch tip, and the capture test set was **run locally by this review** (offscreen, Release, worktree `_work/wt-post-capture-hang`, clean at tip): `tst_capture_session` 0.04 s, `tst_capture_voice` 15.5 s, `tst_capture_photo` 11.3 s, `tst_qt_capture_sources` 0.31 s, `tst_capture_video` 31.0 s, `tst_qml_client` (carries `tst_camera_view.qml`) 0.61 s — **all green**.

---

## M1 — 3 s photo backstop flips slow-but-legit stills to discard — CLOSED

All three legs 06 named are addressed in product code and tests on this tree:

1. **Limit raised into the review's suggested band, mid-point.** `onCaptureTick` now uses `const int limit = m_saveKind == kPhoto ? 150 : 300;` (`client/capture/CaptureSession.cpp:547-549`) with the tick at 50 ms (`:103`) → 7.5 s photo window, 15 s voice/video unchanged. Covers first-still-after-preview latency, thermal throttle, loaded UI thread; still beats the 15 s dead frame by half.
2. **Own wording.** `finishHarvest` gained `bool timedOut` (`CaptureSession.cpp:561`, header `CaptureSession.h:118`); the backstop fires `finishHarvest({}, true)` (`:552`); a timed-out **photo** toasts **`Camera stalled`** (`:573-576`) — the take was lost to the stall, the camera was not. The permission-refusal sentences (`Need the camera` / `Need the mic`) survive byte-identical for voice/video empty-stop and every non-timeout path (video empty-stop falls to the `else` branch since `kind != kPhoto`).
3. **False-abort leg now tested.** `stillAfterOldWindowStillCommits` (`client/tests/tst_capture_photo.cpp:330-349`) parks a still, holds it past the **old 60-tick window** (3.4 s wall), proves the session is still `saving`, then releases and proves the take **commits** — row in the index, `PHOTO` bytes on disk, `Saved to you only.` toast. Red against the wave's own 60-tick commit-1 limit; the 06 concern "nothing measures a legit still surviving the window" is met. The never-lands leg (`photoHarvestHangAbortsAndToasts`, `:351-366`) is re-aimed: `Camera stalled` wording pin, 150-tick recovery, wall assert `< 15 s` under a 20 s QTRY deadline (2× headroom, 06 N1 addressed). Source pins updated to the ternary in `tst_capture_session.cpp:182-183` and `tst_capture_video.cpp:576-577`.

The N2 fold is visible in the same hunk: the dismiss branch clears `m_saveKind`/`m_afterSave` (`CaptureSession.cpp:626-627`), making the invariant local. `dismissDuringSavingThenRetakePersists` (`tst_capture_photo.cpp`) proves a retake after dismiss still commits from preview. The 150 ms post-dismiss `qWait`s pin no-late-commit in both dismiss tests.

## M2 — the four PR #99 open-time dead-control fixes — CLOSED (seams present on this tree; record corrected honestly)

The 06 concern was that no reachable ref carried #99 while 05's baseline assumed it. That is resolved structurally: the branch now sits **on top of master's #99** (`fb012d2f`), and all four seams were re-measured on this tree:

| #99 seam | State on branch tip | Evidence |
|---|---|---|
| VideoOutput touch steal | Present | `client/qml/capture/CameraView.qml:20-33` — viewfinder VideoOutput inset above/below the chrome bands with `enabled: false` ("Native surface must not steal chrome taps (Android)") |
| Mid-clip Close abort | Present | `closeCamera` `kRecording` branch (`CaptureSession.cpp:649-658`): abort, `m_voiceLocked`/`m_clipRemainS` reset, camera closed, `idle` — byte-identical to master's (diffed function-by-function: master's `closeCamera` plus exactly the wave's photo-dismiss block, nothing else changed) |
| OS permission request | Present | `QtMediaSource::requestPermission` (`client/capture/QtMediaSource.cpp:454`, `QtAndroidPrivate::requestPermission` + `waitForFinished`, `:42-50`); wired at `openCamera` (`CaptureSession.cpp:606`), `takePhoto` (`:670`), `startVoice` (`:485`), `startVideo` (`:709`); `MediaSource::requestPermission` virtual default returns the probe answer (`CaptureSources.h:39`) |
| Camera Loader z-order | Present | `app/qml/AppFrame.qml:204` — camera loader `z: 25`, above onboarding (z: 10) and the update dialog (z: 20) |

**Honest-scope check (06's alternative acceptance path):** the wave could have kept its own duplicate seams; instead 07b drops them in favor of master's and says so. Measured and confirmed: no `ensurePermitted` anywhere on the tip, `requestPermission` call sites are master's direct pattern, `AppFrame.qml`/`CaptureSources.h`/`QtMediaSource.*`/`tst_camera_view.qml` carry zero diff, and the duplicate seam tests (`promptThenGrant*`, `midClipCloseAbortsAndCloses`, `appFrameLoaderKeysOnCameraOpen`, `permissionRequestRaisesTheOsPrompt`, `test_touch_guard_sits_under_every_control`) are gone, covered by master's #99 tests. The tip's `07-fix-r1.md` carries a prominent rebase note pointing to `07b-rebase.md` for the reconciliation — the pre-rebase "we implemented the four seams" claim in 07 is corrected in place, not silently overwritten.

**The 06 merge-conflict warning is moot:** the rebase resolved `closeCamera` by keeping master's recording branch wholesale and inserting the photo-dismiss block above the `kSaving` early return; voice/video **saving** finalization stays protected (the `if (m_state == kSaving) return;` at `:643` follows the photo-only dismiss block), and the wave added the missing guard pin master never had: `closeDuringVoiceRecordingKeepsRecording` (`tst_capture_voice.cpp:110-121`) — Close during voice recording leaves the take recording and `stopVoice` commits.

## CameraView saving label (unchanged verdict from 06 A5/N4)

Master's CameraView rewrite has no pre-existing saving indicator (grep: none at `4627925c`), so the wave's `cameraSaving` label (`CameraView.qml:36-47`) is a clean addition: `y: 8` aligned with the Close/quality row (N4 folded), `Skin.kraft` bare role, `Theme.sp(14)`, `visible: Capture.state === "saving"`, `objectName` pinned by `cameraViewExistsAndPinsSource` (`tst_capture_photo.cpp:114-118`). The word-budget exclusion of `client/qml/capture/` is intact in master's `word_budget_check.py` and untouched by the branch; toasts remain C++ Capture strings.

## Findings

| # | Severity | Finding | Cites |
|---|---|---|---|
| N3 (carried) | Nit | `pendingStillDismissAbortsHarvest` and `pendingStillFromPreviewDismissCloses` remain near-duplicates; deliberate non-fold, documented in 07 §N3 — do not block | `client/tests/tst_capture_photo.cpp:287-309` |
| N5 | Nit | `stillAfterOldWindowStillCommits` burns a real 3.4 s sleep per run, and its QTRY 4000 ms deadline sits ~0.1 s inside the 7.5 s backstop's residual headroom; the backstop is tick-based (not wall-based), so a loaded box delays the flip rather than causing it — read any flake here as timing, not regression | `client/tests/tst_capture_photo.cpp:338-341`; `CaptureSession.cpp:547-549, 103` |

Non-findings recorded for the record: master's #99 seams were not regressed by the rebase (`closeCamera` diffed function-by-function against `4627925c` — only the dismiss block was added; `QtMediaSource`/`AppFrame`/`CaptureSources` zero-diff); voice/video saving and voice recording protections intact and pinned; no silent late commit path reintroduced (dismiss stops the tick and leaves `kSaving`; 06 A1's QtMediaSource abort/stop analysis still applies unchanged since that file carries no diff).

**Scope discipline:** the product diff is the capture surface only — no `client/memories/`, no event/occasion surface, no Spark/`assigned_model`/`prefer` edits, no host changes. Gap 1 (event browse) and Gap 2 (scrapbook/bytes) remain untouched. The branch was pushed by 07b (`force-with-lease`, per its record); master untouched; no PR opened.

**Device pass reminder (07's delta stands):** a stalled viewfinder recovers within ~7.5 s with `Camera stalled`; the open-time dead controls to verify on K-8 are master's #99 (`z: 25` loader, inset non-stealing viewfinder, OS permission prompt, mid-clip Close abort).

**PR URL:** none — no PR exists; none created.

---

**Disposition: no majors.**
