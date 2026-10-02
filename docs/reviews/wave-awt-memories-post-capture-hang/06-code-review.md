# wave-awt-memories-post-capture-hang — 06 code review

**Branch reviewed:** `feat/awt-memories-post-capture-hang`, tip `2476e1595b0a43a8e6ac23050b5020ae48856aee`, diffed against its merge-base with `master` (`ea360cf4`). No PR exists and none was created (GitHub unreachable from this sandbox; nothing pushed).

**Missing inputs, measured:** `00-brief.md` (this folder) and `docs/awt-memories-capture-dead-controls.md` (the PR #99 brief) are absent from disk and absent from every commit in this repo (`git log --all --diff-filter=A` returns nothing for either path). The #99 scope below is reconstructed from `05-implement.md`, the v2 spec (`docs/awt-memories-capture-v2-spec.md` §2.1), and the four root causes named for this review.

**Branch composition:** two commits on top of the merge-base. `76868cc8` is docs-only (3 `.md` files — the amend-r1 spec record and the `docs/awt-memories-capture-v2-spec.md` alias). `2476e159` is the entire product diff: `client/capture/CaptureSession.cpp` (+15/−1), `client/qml/capture/CameraView.qml` (+13), `client/tests/tst_capture_photo.cpp` (+45/−23), `client/tests/tst_capture_session.cpp` (+2/−1), `client/tests/tst_capture_video.cpp` (+2/−1), plus `05-implement.md`. **Out-of-scope check:** Gap 1 (event browse) and Gap 2 (scrapbook/bytes) remain spec-only — no product code touches `client/memories/` or any event/occasion surface. No scope expansion.

---

## Part A — the hang fix (2476e159)

### A1. `closeCamera` during photo saving — verified, no late-commit / UAF / double-stop found

The dismiss branch (`client/capture/CaptureSession.cpp:604-618`, branch tip): stops the tick (`:607`), resets `m_saveTicks` (`:608`), then on the media source `abort()` → `setVideoOutput(nullptr)` → `stop(nullptr)` (`:609-613`), drops `m_cameraOpen`, sets `idle` (`:614-615`), toasts `Capture discarded` (`:616`).

Walked the QtMediaSource interaction (the device-relevant source; unchanged by this branch):

- `QtMediaSource::abort()` (`client/capture/QtMediaSource.cpp:450-476`) always takes the preview-keep branch for a photo impl (`previewing && camera`, `:465`) — it clears `pendingStop`, `recording`, `result` (`:467-471`) and keeps the impl. The follow-up `stop(nullptr)` then sees `onRecorder == false` (recorder already dropped), stops the camera (`:720-721`), and resets the impl (`:726`) — camera closed, impl dropped, one stop each. No double reset: the second `reset` on a null `unique_ptr` is a no-op.
- **Late `imageCaptured`/`errorOccurred` after dismiss:** the still callbacks are connected to the Impl object (`QtMediaSource.cpp:224-247`); destroying the Impl severs every connection, so a queued backend callback after `m_impl.reset()` is never delivered. No use-after-free, no dangling impl.
- **Silent late commit:** impossible by construction. `commitTake` is reachable only from `takePhoto` (inline) and `finishHarvest` (tick / `stopVoice` / `stopVideo`); after dismiss the tick is stopped and state leaves `kSaving`, so neither can fire. The `activeChanged` capture retry is guarded by `pendingStop` (`:243-247`), which `abort()` cleared; a retake clears any stale `result` before re-arming (`captureStill`, `QtMediaSource.cpp:761-765`). The same holds for the post-backstop race (a late still landing after the 3 s abort): the stale jpeg sits in a kept impl but is cleared on the next `captureStill` and `takePending` is only polled while a take is parked. The two dismiss tests pin the no-late-commit behavior with `QTest::qWait(150)` (`tst_capture_photo.cpp:259-260, 279-280`).
- FakeMediaSource (`client/capture/CaptureSources.h:175-179, 133-142`): `abort()` clears `pendingStop`, `stop(nullptr)` no-ops when not recording — the dismiss path is a no-op there, matching the tests.
- One deliberate edge, not a defect: a Close landing in the ~50 ms gap after `imageCaptured` but before the committing tick discards an **already-harvested** still. That is exactly the declared "Capture discarded" semantics (05 implement doc, device step 3); no path commits after it.

### A2. Voice/video recorder finalization — protected, no regression

The dismiss branch requires `m_saveKind == kPhoto` (`CaptureSession.cpp:606`). `kRecording`, `kSaving` with `kVoice`/`kVideo` still hit the early return (`:619-620`) — the PR #99 behavior 05 claims to keep is intact. Verified there is no path where a video/voice take's recorder finalization window is cut short by this branch.

### A3. The 3 s photo harvest backstop — **Major**

`onCaptureTick` now aborts a parked photo harvest after 60 ticks instead of 300 (`CaptureSession.cpp:540-547`).

Measured behavior change: under the old code a still that landed at t=4 s **committed** (the harvest cleared `pendingStop`, the next tick committed — the user sat through the freeze but kept the photo). Under the new code the 3–15 s band flips from **save** to **discard**: `abort()` throws the take away and `finishHarvest({})` lands on the `empty` branch (`CaptureSession.cpp:561-569`) — back to `preview` with the **"Need the camera"** toast while the camera is open, working, and merely slow. The message is the permission-refusal wording, so a legitimate-but-slow still reads as a broken camera. Three compounding facts:

1. The tick budget measures ~3 s of event-loop-active wait on the HAL, and a real device can exceed it (first still after preview, thermal throttle, loaded UI thread). `encodeJpeg92` runs synchronously inside the `imageCaptured` handler, which delays but does not cancel tick firings — the risk concentrates in the HAL wait, which is exactly the slow-leg.
2. `photoHarvestHangAbortsAndToasts` (`tst_capture_photo.cpp:305-319`) exercises only the **never-lands** leg. The 05 device plan (step 5) likewise verifies the stall recovery, not the false-abort leg. Nothing measures "a legit still survives the window."
3. The harm class is the one this wave exists to close: "media never captured is gone."

**Recommendation:** measure the shutter→`imageCaptured` latency on the K-8 device before merge; if any legit still approaches 3 s, raise the photo limit (120–180 ticks = 6–9 s still beats a 15 s dead frame) and/or give the timeout its own wording instead of the permission-refusal sentence. If the device pass shows large headroom, downgrading this to accepted-tradeoff is reasonable — but the review records it as a Major because the false-abort leg is currently untested and the flip from save-to-discard is real.

### A4. Kill/reopen-loses-photo leg — said plainly

**The fix adds dismiss + fast recovery; it does not add durability.** Durability of a *committed* take is pre-existing: `FileCaptureIndex::commitFile` writes the media bytes synchronously (`client/capture/CaptureIndex.cpp:564-588`) and the index atomically with rollback on failure (`:598-611`), all before `commitTake` returns — so any take that reached `Photo saved` survives kill/reopen (pre-existing, unchanged by this branch). An in-flight take killed mid-`saving` has nothing on disk to preserve; for that state the fix's whole contribution is that Close now works and a stall self-recovers in seconds instead of pushing the user to kill the app. That is the honest scope.

### A5. CameraView saving label — passes its rules

Branch `client/qml/capture/CameraView.qml:42-54`: `objectName: "cameraSaving"`, `text: "Saving..."`, `visible: Capture.state === "saving"`, `font.pixelSize: Theme.sp(14)`, `color: Skin.kraft`. Checks:

- **No toast literals in QML:** none of the banned strings (`Need the camera`, `Photo saved`, `Saved to you only.`) appear; `Saving...` is a status label, and toasts live on the session in C++ (`CaptureSession.cpp:616`). The word-budget gate excludes `client/qml/capture/` by explicit rule (`client/tools/word_budget_check.py:44-53`), so the label consumes no chrome budget and adds no unknown bind.
- **Close reachable while saving:** the Close `MouseArea` has no `enabled` binding (`CameraView.qml:35-39`), so it stays tappable during `saving`, and A1 shows the tap now dismisses. Reachability on Android (touch steal) is Part B's problem, not this label's.
- **Static gates:** `Skin.kraft` bare (not a conditional raw-role pick) — one-colour-owner 1f/1f2 clean; `Theme.sp(14)` — text-scale clean; file lives in the QtMultimedia allowlist paths (`tools/verify-ui.ps1:213-214`).

### A6. Tests — credible red-before-green; one wall-clock flake note (Nit)

- The three replacement tests + retake-persistence test drive the **real session state machine** through FakeMediaSource — behavior, not pins (`tst_capture_photo.cpp:247-303`). The hang test adds a real timing assertion (Nit below).
- Source-string pins in `tst_capture_session.cpp:186-187` and `tst_capture_video.cpp:570-571` pin the per-kind limit expression — consistent with the repo's established source-pin style (these same tests pinned `m_saveTicks < 300` before).
- Red-before-green is credible: with only the test edits applied, the old assertions (`QCOMPARE(state, "saving")` after close; no saving-indicator pin; 300-tick hang vs the 8 s assert) mechanically fail — the five failures named in 05-implement are the right five.
- `tst_camera_view.qml` is unaffected (recursive `findNamed` by objectName, `client/tests/qml/tst_camera_view.qml:22-41`); the new root-level `Text` breaks no structural pin.
- **Nit N1:** `photoHarvestHangAbortsAndToasts` asserts wall-clock recovery `< 8 s` against a 3.0 s nominal backstop (~5 s headroom) under a 12 s QTRY deadline (`tst_capture_photo.cpp:313-318`). On a heavily loaded box this can fail the wall assert while the state check passes. Acceptable risk; noting it so a CI flake here is read as timing, not regression.

### A7. verify-ui.ps1 static rules, hand-checked (script not runnable here — no pwsh)

Read the gate and applied each static rule to the touched paths (`client/capture/CaptureSession.cpp`, `client/qml/capture/CameraView.qml`, tests):

- **multimedia-scope** (`verify-ui.ps1:199-228`): both touched product files sit under the allowlisted `client/capture/` and `client/qml/capture/` prefixes (`:213-214`). Pass.
- **no-network** (`:109-194`): the client C++ sweep (`:140-146`) finds no `QNetwork|QHttp|PocketBase|:8091|http://|https://` in the branch's `CaptureSession.cpp`; CameraView.qml is not in the QML sweep roots and carries none either. Pass.
- **QEventLoop** (`:230-247`): none added. Pass.
- **one-colour-owner QML** (`:249-345`): no `Qt.rgba|darker|lighter|tint`; the new label's `color: Skin.kraft` is a bare role, not a conditional raw-role pick (the rule 1f2 pattern only matches ternary branches). The pre-existing `cameraChoiceOn/Off` ternaries are unchanged. Pass.
- **capture-monotonic** (`:422-505`): the sweep covers `client/capture` + `client/platform` only (`:468-469`); the branch adds no `QElapsedTimer`/`GetTickCount64`/etc. there — the test file's `QElapsedTimer` is under `client/tests`, outside the sweep. Pass.
- **word budget / text-scale / contrast:** see A5. Pass.

Nothing in the branch would fail the gate's static rules. The gate itself (build + coverage + matrix) still must run on the Windows dev machine before merge, as 05 says.

---

## Part B — folded PR #99 scope (dead Close/shutter at camera open)

**Measured headline: PR #99's code is not present in any local ref.** `git log --all` on the three files PR #99 would touch shows the last pre-branch commits are Brief-15-era (`127ca584` 2026-09-06, W5/Brief-18-era). This matches v2 spec §1.1: the GitHub-side 0.6.9–0.6.12 builds are absent from every local ref, and the local `9d848b38` "version bump: 0.6.12" is a version string only. Nothing in the working tree adds them either (no uncommitted changes to `AppFrame.qml`, `CameraView.qml`, `QtMediaSource.cpp`, `CaptureSession.cpp` beyond the branch).

Per-seam measurement on the branch tip, against the four #99 root causes:

1. **Android VideoOutput touch steal — not fixed on this tree.** `CameraView.qml` (branch) puts the viewfinder over the whole item (`:16-22`) with no event-swallowing layer or `enabled: false`; the only hit targets are small `MouseArea`s with −8 margins (Close `:35-39`, shutter `:116-140`). Whether Android's VideoOutput actually steals touches cannot be measured in this sandbox; what is measured is that this tree carries no countermeasure and 05 adds none.
2. **`closeCamera` while recording — not fixed on this tree.** `CaptureSession.cpp:619-620` early-returns on `kRecording`: mid-clip Close/back is a silent no-op here. The #99 done-when "Close/back dismisses … mid-clip (abort)" is absent. 05 deliberately preserves this guard (recorder finalization), which is correct for *saving* — but the *recording* abort is a separate #99 item that this tree has never had.
3. **OS permission request — not fixed on this tree.** `QtMediaSource::permitted` probes device existence only (`QtMediaSource.cpp:409-422`); the only `QtAndroidPrivate::requestPermission` calls under `client/` are `READ_MEDIA_*` in the library scanner (`client/capture/AndroidLibraryScanner.cpp:181-198`). `openCamera`/`takePhoto` still answer an ungranted device with the toast-only "Need the camera" (`CaptureSession.cpp:593-595, 643-645`) — the pre-#99 defect, intact.
4. **Camera Loader z-order — not fixed on this tree.** `app/qml/AppFrame.qml:156-161` loads the camera at **z: 2**, under onboarding (z: 10, `:163-168`) and the update dialog (z: 20, `:170-175`) — the exact pre-#99 layering v2 spec §2.1 measured.

Done-when on the tree:

| Done-when | State on branch tip |
|---|---|
| Take picture writes CaptureIndex | Present — `takePhoto` → `commitTake` → synchronous `FileCaptureIndex` (`CaptureSession.cpp:648`, `CaptureIndex.cpp:543`); tested (`tst_capture_photo.cpp:150-177`) |
| Video start/stop on shutter | Present — shutter tap/hold video logic (`CameraView.qml:116-140`), tested (`tst_camera_view.qml:67-92`, `tst_capture_video.cpp`) |
| Close/back dismisses at open | Present (preview state takes the normal close path, `CaptureSession.cpp:621-627`) |
| Close/back dismisses mid-clip (abort) | **Absent** (B2 above) |
| OS permission request path | **Absent** (B3 above) |

**Why this is a Major:** 05-implement states "PR #99 fixed the open-time dead controls" as its baseline and its device steps (1–5) are written as if the open-time dead controls are fixed in the build under test. On every reachable ref — including this branch — they are not. A channel build from this branch gives Kelby the hang fix only; the open-time dead controls will be whatever this tree has. Two consequences: (a) the device pass must not assume #99's open-time fixes when judging steps 1–4; (b) if #99 exists on GitHub, merging this branch will conflict inside `closeCamera` — this branch inserts the photo-dismiss block at the top of the function and #99's recording-abort fix rewrites the same guard below it — so the merge needs a hand-reviewed resolution, not a textual take.

**Explicit statement:** nothing in 2476e159 *regresses* #99 — there is no #99 code here to regress. The finding is that "still fixed" cannot be confirmed anywhere reachable, and the implement doc's baseline claim does not hold on this tree.

---

## Findings

| # | Severity | Finding | Cites |
|---|---|---|---|
| M1 | **Major** | The 3 s photo backstop flips stills landing in the 3–15 s band from commit to discard, with the misleading "Need the camera" toast while the camera is fine and previewing; neither the unit test nor the 05 device plan exercises the false-abort leg | `client/capture/CaptureSession.cpp:540-547, 561-569`; `client/tests/tst_capture_photo.cpp:305-319`; `05-implement.md` device step 5 |
| M2 | **Major** | The four PR #99 fixes (touch steal, mid-clip Close abort, OS permission request, camera Loader z-order) are absent from every local ref including this branch, while 05's baseline and device steps assume them; a future #99 merge will conflict inside `closeCamera` | `client/capture/CaptureSession.cpp:619-620`; `client/capture/QtMediaSource.cpp:409-422`; `app/qml/AppFrame.qml:156-175`; `client/qml/capture/CameraView.qml:16-22`; `05-implement.md:9-14` |
| N1 | Nit | Hang-test wall-clock assert has ~5 s headroom over the 3 s backstop; can flake under heavy load (read as timing, not regression) | `client/tests/tst_capture_photo.cpp:313-318` |
| N2 | Nit | Dismiss branch leaves `m_saveKind`/`m_afterSave` set; harmless today (every entry point writes them before use) but a one-line reset would make the invariant local | `client/capture/CaptureSession.cpp:606-618` |
| N3 | Nit | `pendingStillDismissAbortsHarvest` and `pendingStillFromPreviewDismissCloses` are near-duplicates differing only in the initial `openCamera()` | `client/tests/tst_capture_photo.cpp:247-281` |
| N4 | Nit | Saving label baseline (`y: 12`) sits 4 px lower than the Close/quality row (`y: 8`) — cosmetic misalignment on the frozen frame | `client/qml/capture/CameraView.qml:42-54` vs `:26-40` |

Non-findings recorded for the record: no silent late commit, dangling impl, use-after-free, or double-stop on the dismiss path (A1); voice/video finalization protection intact (A2); committed-take durability is pre-existing and synchronous (A4); the Close-in-the-committing-tick race discards an already-harvested still, which is the declared "Capture discarded" semantics (A1).

**Scope discipline:** Gap 1 (event browse) and Gap 2 (scrapbook/bytes) untouched in product code — the only other branch commit is docs-only. **Hard locks:** live-house-wins respected (05's device flow is the acceptance path); no Spark model switches; no `assigned_model`/`prefer` edits.

**PR URL:** none — no PR exists; none created.

---

**Disposition: 2 majors.**
