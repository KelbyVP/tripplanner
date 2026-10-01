# wave-awt-memories-post-save-empty — 03 PR review r1

Date: Thu Sep 24 2026 (PT). Box: spark (`/home/kelby/projects/TripPlanner`, Linux aarch64).

## Outcome (one line)

The branch behind the draft PR matches 01-implement.md point for point — rescue seam, one-shot
flag, rendered toasts, logcat markers, direct memories refresh are all present and correct;
**no code changes requested**, but the PR **must stay draft**: verify-ui has still not run
anywhere (the PR's own CI run is now the automated executor of that gate) and the device pass
is not done.

## What was actually reviewed

- `gh` does not exist on spark and the unauthenticated GitHub API 404s the private repo (same
  blockers 02-open-pr.md measured), so the opened PR's metadata (draft state, title, body,
  CI status) **could not be read from this box**. The reviewable artifact is the branch tip,
  which is exactly what the PR contains.
- Reviewed: `origin/feat/awt-memories-post-save-empty` @ `5ab15c3f` — exactly 2 commits on
  `origin/master` `1ef2edef` (0.6.13): `ae313142` (implement) + `5ab15c3f` (02-open-pr docs).
  Full diff: 16 files, +687/−3 (02-open-pr.md's "15 files, +514/−3" was the pre-docs-commit
  shape; consistent). `git ls-remote`: master untouched at `1ef2edef`, no version bump, no
  force-push. Hard locks respected.

## Attack results

### 1. Does the PR match the implement report? — YES, point for point

Every claim in 01-implement.md §Fix is present in the diff and verified in context:

- `MediaSource::retryStill()` virtual, default `false`; `FakeMediaSource` implements it with
  `setRescueDelivers` / `setRescueStalls` / `rescues()` (inert default: needs
  `pendingStop && active==Photo`, and answers `false` unless a knob is set).
- `QtMediaSource::retryStill()`: guards `impl && kind==Photo && pendingStop && !harvested &&
  imageCapture && camera && isActive()`; clears `failed`, re-requests `imageCapture->capture()`
  on the same impl; never aborts, resets, or harvests; offscreen (no impl) → `false`.
- `onCaptureTick` backstop: rescue branch sits inside the `pendingStop` saving branch, photo-only,
  gated on `!m_stillRetried`, resets `m_saveTicks = 0`, logs
  `photo harvest stalled; re-requested the still`, returns without abort. The pinned
  `m_saveKind == kPhoto ? 150 : 300` expression is byte-identical; voice/video keep 300.
- `m_stillRetried` reset in `takePhoto()` (before `captureStill`) and in `closeCamera()`'s
  photo-saving branch. One-shot verified: second stall falls through to `abort()` +
  `finishHarvest({}, true)` exactly as before.
- Logcat markers all present: `capture committed kind=… id=… path=… bytes=…` (absolute path),
  `capture commit failed kind=… bytes=…` (both `finishHarvest` and `takePhoto` legs),
  `capture take lost kind=… timedOut=…`, and all five `commitFile refused/failed: …` legs.
- `CameraView.qml` `cameraToast`: `text: Capture.toast`, `visible: Capture.toast.length > 0`,
  bare `Skin.kraft` (no conditional raw-role pick), `Skin.fontSans`, `Theme.sp(14)` — the same
  text scale as `cameraSaving`; `y: saving.visible ? 32 : 8` avoids stacking on "Saving...".
  No capture-sentence literals in QML.
- `SessionAttach::pointMemoriesAt`: direct `CaptureController::recentChanged` →
  `g_memories->refresh()` connection; disconnected on the null-session path, old connection
  disconnected before re-attach, receiver context = the VM with a `QPointer` guard in the
  lambda. AppFrame's QML `Connections` block untouched as the second path.
- All claimed tests exist: 4 new/extended in `tst_capture_photo` (+2 pins in
  `cameraViewExistsAndPinsSource`), `tst_capture_session` source pins, the QtMediaSource
  source-pin test, `commitThenRefreshShowsRowWithoutTabSwitch`,
  `memoriesRefreshesOnRecentChangedWithoutQml`, and the QML `test_toast_label_renders_capture_sentences`.

### 2. Missing toast wiring? — NO, wired and pinned

`cameraToast` is the first and only QML consumer of `Capture.toast` (the survey's
"write-only" finding is fixed). The suppression logic is sound: `storageRefused()` sets
`kFull` + "Storage is low" itself, so the commit-failure legs' `if (m_state != kFull)` guard
correctly avoids overwriting it, and the follow-up `if (m_state == kSaving)` cannot clobber
the `kFull` state. The QML test renders a real controller sentence ("Need the camera") in the
label and pins the property-tracking visibility.

### 3. Retry still one-shot? — YES

`m_stillRetried` gates the backstop branch; set only after a successful `retryStill()`;
reset in `takePhoto()` and in `closeCamera()`'s photo-saving path (discard during the rescue
window clears it). Every other path (video/voice saves, commit failures) is harmless because
`takePhoto()` unconditionally resets before each photo save. `stalledStillRescueStallsAgainAborts`
pins `rescues() == 1` + abort inside the second window (< 24 s wall clock).

### 4. Silent commit paths left? — NONE found

`FileCaptureIndex::commitFile` on the branch now logs on every failure leg: blocked/empty root,
empty payload, poster write, media dir, media write, plus the pre-existing rollback log. In
`CaptureSession::commitTake` the only legs before `commitFile` are the video temp-file
sanity check (removes the temp, returns false — surfaced by the caller's
`capture commit failed` log) and `storageRefused()` (sets state + toast; see Nit N1 for its
log wording). Both `takePhoto` and `finishHarvest` commit-failure legs now log + toast.

### 5. Test coverage holes

The rescue-delivers path is genuinely behavioral end-to-end (fake parks → tick backstop →
`retryStill()` clears the park → `takePending` delivers → commit → index row + bytes + toast).
Holes found are small (see nits N2–N4). Nothing that hides a defect the wave claims to fix.

### 6. Merge readiness (verify-ui) — NOT ready, stay draft

- `tools/verify-ui.ps1` has not run anywhere for this wave (Windows gate; spark is Linux
  aarch64, no pwsh). Important addition to the gate list: `.github/workflows/ci.yml` runs
  **Layer 2 + Server (verify.ps1) + Client (verify-ui.ps1) on windows-2022 for every
  `pull_request`** — so opening the draft PR automatically executes verify-ui; its green run
  satisfies merge gate 2 without needing Dad2023 by hand. The draft must not be un-drafted
  until that CI run is green.
- Device verification (01-implement.md §Device verification) is still outstanding — the
  logcat verdict markers are the wave's classification step.
- Static rules hand-checked in this review and confirmed on the touched paths: no-network
  tokens clean; no capture-sentence literals in QML; multimedia references confined to
  `client/capture` / `client/qml/capture`; one-colour-owner clean (`Skin.kraft` bare);
  capture-monotonic clean; pinned wait expression intact.

## Findings

### Major (block merge, not code defects)

- **M1 — verify-ui / CI green is an unmet gate.** No verify-ui run exists for this wave. The
  PR's CI run (windows-2022: keel-check + verify.ps1 + verify-ui.ps1) is the executor; it must
  be green before un-draft/merge, and the device pass must be done. Report only — nothing to
  change in the diff.
- **M2 — the PR artifact itself could not be inspected from spark.** No `gh`, API 404s
  unauthenticated. This review covered the exact branch content the PR carries, but draft
  status, title, body, and CI status must be eyeballed by Kelby on the PR page once (title and
  body were fully specified in 02-open-pr.md).

### Nits

- **N1 — storage-full refusal logs as a generic commit failure.** `storageRefused()` inside
  `commitTake` returns `false` without its own log, so a storage-full photo produces
  `capture commit failed kind=… bytes=…` with **no** `commitFile refused/failed: …` line — in
  the 01-implement.md §4 verdict matrix that shape currently reads as an unnamed write failure
  when it really means storage full. One `qWarning("capture storage full kind=…")` (or a
  distinct marker inside `storageRefused`) would make the logcat verdict unambiguous. Toast
  behavior is already correct.
- **N2 — the `m_state != kFull` suppression is untested.** "Storage is low" is pinned only in
  `tst_capture_video`; no test drives a photo commit through a storage-full refusal and pins
  that the toast stays "Storage is low" instead of becoming "Could not save". A two-line
  addition to `tst_capture_photo` would lock the wording distinction the report calls out.
- **N3 — the QtMediaSource rescue is source-pin-tested only.** Offscreen CI has no real
  QtMultimedia, so the behavioral claim (a re-requested `capture()` fires `imageCaptured`, the
  impl clears `pendingStop`, the parked take is replaced) is exercised only on device. The
  static pins (no `abort()`, no `harvestStill`, `isActive()` guard) are the right offscreen
  approximation, but device-verification step 3 is the real cover — do not skip it.
- **N4 — the QML toast test renders one sentence.** Only "Need the camera" is driven through
  `cameraToast` in QML; "Camera stalled" / "Could not save" / "Photo saved" render via the same
  generic binding and are pinned at controller level (`Capture.toast` strings) plus source
  pins. Acceptable; noting for completeness.
- **N5 — `m_stillRetried` is not reset in `finishHarvest`.** Harmless today (`takePhoto`
  resets before every save; the flag only gates the photo backstop), but a future second photo
  entry point that skips `takePhoto` would inherit a spent rescue. Optional tidy-up.

## Merge gates (restated, unchanged order)

1. Draft PR open (Kelby confirms it exists with the 02-open-pr.md title/body).
2. verify-ui green — satisfied by the PR's own CI run on windows-2022 (watch it on the PR).
3. Device verification per 01-implement.md §Device verification (logcat verdict markers).
4. Kelby review, un-draft, merge — only after 1–3. No merge, publish, or version bump before.

## Hard locks respected

Review only — no code changes, no pushes, no merges, no channel publish, no version bump;
master re-verified untouched at `1ef2edef`; feat branch reviewed read-only.

FL_AWT_POST_SAVE_PR_REVIEW_DONE
