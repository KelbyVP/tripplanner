Verdict: do not ship

Review of **`fix/memories-camera-2026-09-25`** (commit `0c8630be`, one commit on `origin/master` at `01a022b7`) against Kelby's five points, reviewed in `_work/wt-memories-camera`. All eight relevant suites were rebuilt and re-run by this review and pass (see "Tests run"). One blocking defect was found — a silent, test-invisible dead pan in the photo detail.

## Blocking defects

### B1 — Pinch zooms, but the photo can never be panned: "like a normal Android gallery" is only half delivered

`app/qml/components/MemoryDetail.qml:52-83` — `memoryStill` is positioned with `anchors.centerIn: parent`, and `DragHandler { target: memoryStill }` moves its target by writing `x`/`y`. A horizontally/vertically anchored item reasserts its anchor on every position write, so the drag is a no-op.

Verified empirically (not by reading docs): a minimal replica of the exact anchor/handler configuration, run with the project Qt (6.11.1, offscreen):

```
Image { anchors.centerIn: parent; DragHandler { target: still } }
still.x = 40; still.y = 40   →  reads back x = 0, y = 0
```

Consequence on device: pinch scales 1–5× around the center, but at any zoom > 1× the parts of the photo outside `memoryStillFrame` (clipped, ≤ 420 px tall) are unreachable. On a portrait photo at 5×, most of the image can never be seen. Point 5 asks for pinch-zoom "like a normal Android gallery"; a zoom you cannot move around is not that. `DragHandler`'s `xAxis/yAxis.enabled: memoryStill.scale > 1.01` bindings (MemoryDetail.qml:80-81) show pan was intended to work — it is structurally dead.

Why the tests missed it: `tst_memory_detail.qml::test_still_carries_pinch_and_drag_handlers` asserts the handlers *exist* with the right targets and enabled-bindings — structure, not behavior. Nothing in the suite moves the image and checks that it moved. (The tap tests use real mouse delivery, but a mouse cannot drive the two-finger pan/pinch path.)

Suggested shape (for the fixer, not this job): drop `anchors.centerIn` from `memoryStill` and manage position purely via `x`/`y` (the existing `onSourceChanged` reset to `x=0, y=0` then works as written), or wrap the still in a `Flickable` sized to the scaled image — the idiomatic gallery pattern. Add a behavioral test that pans at scale > 1 and asserts the position actually changed.

Not blocking, same test: pinch *scaling* itself works (scale is a transform, not a position — no anchor conflict), and the no-dismiss guard (backdrop `onClicked` mapping into `memoryStillFrame` coordinates, MemoryDetail.qml:20-26) is behaviorally tested with real mouse delivery and correct.

## Soft nits

- N1 — `tst_camera_view.qml`'s flip test scans `cameraFlip` for zero `text` children (good), but nothing pins the glyph against regression to the laptop patch's hand-drawn `Canvas` beyond the string assertion `!qml.contains("Canvas")` in `tst_capture_photo.cpp:144`. Acceptable; noting that the real look (two arrows circling, Material `cameraswitch`) is still only proven by eye — see N3.
- N2 — `captureStill`'s guard is enforced by source-scanning tests (`tst_qt_capture_sources.cpp:287-315` assert `captureStill` contains `videoSink()` and not `imageCapture->capture()`). Fine, but they scan by substring; a refactor renaming the sink local would not false-fail, while an added rescue call inside the function body would. No action needed this branch.
- N3 — On-device visual confirmation (flash look, thumbnail, flip glyph rendering, pinch feel) remains outstanding — no Android device was attached to this machine; the finish result says the same. The QML/unit proofs are the strongest available here. This is an environment limitation, not a code defect, but it belongs on the pre-publish device checklist together with the B1 fix.

## What checks out (evidence)

1. **Lens switch** — `CameraView.qml:160-219`: `cameraFlip` is a vector `Shape`/`ShapePath`/`PathArc` cameraswitch glyph (two arcs + filled arrowheads, `Skin.kraft`), 48 px tap target, toggles `Capture.facing`. No `Rear`/`Front`/`Back` text anywhere in camera chrome (`grep` over client+app QML/C++: only negative test assertions remain). `Capture.frontLabel`/`rearLabel` removed from controller, QML, and the word-budget CHROME list; `Back` survives only as `Capture.backLabel` (CaptureScreen/Screening nav) — unrelated to lenses. `Capture.facing` is `"rear"` (default, CaptureSession.cpp:153 / QtMediaSource.h:47) or `"front"`, validated in both `setFacing` implementations.
2. **Shutter feedback** — `CaptureSession::commitTake` emits `stillSaved(file://url-of-committed-file)` (CaptureSession.cpp:446-453, photos only); `CaptureController` relays it as `lastStillUrl` + `stillSaved()` (CaptureController.cpp:29-33); `CameraView` flashes the viewfinder (white rect 0.92→0 over 320 ms, CameraView.qml:38-58) and parks the shot in `cameraLastStill` (48 px, bordered, CameraView.qml:221-238). `tst_capture_photo::stillSavedCarriesTheShotToTheChrome` proves the URL is the file that just committed (and exists), a second shutter replaces it, and `stillSavedStaysSilentWhenNothingIsSaved` proves a refused shutter flashes nothing.
3. **Tray** — AppFrame.qml:313-317: entering Memories no longer calls `openTray()`; leaving (`tab !== "memories"`) calls `closeTray()`. The tray (`ReviewTray`, `visible: Memories.trayOpen`) lives inside the memories page only. The Today banner still opens it on purpose (`ReviewBanner.qml:32-35` navigates to Memories and opens the tray). `tst_review_tray` pins the inversion and was shown to bite (finish doc: reverse-applying only the AppFrame hunk fails the test).
4. **Rows** — `MemoryListModel` gained `whenLine`/`placeLine` roles; `MemoriesScreen.qml` paints a 64 px `memoriesRowThumb` per row, hides the caption when it equals the kind label (so no "Photo, Photo, Photo"), and shows when + place; `memoriesThumbTap` opens that photo. C++ tests cover the roles with real records (place name, coords fallback `44.65, -63.57`, `wallAt`→`shipAt` fallback) and pin the screen structure.
5. **Detail (partial)** — `selectedWhen`/`selectedWhere` (C++-computed, `d MMM yyyy, h:mm AP` / place-or-coords) are shown; the caption `TextInput` takes a label with wrap. Tap-on-photo vs tap-beside dismissal is behaviorally proven in `tst_memory_detail.qml` with real mouse delivery in a shown `Window`. Pinch 1–5× scales. The pan half fails — see B1.

**Extras**

- `captureStill` (QtMediaSource.cpp:873-905) encodes the live viewfinder `videoSink` frame and never calls `imageCapture->capture()`; the remaining `imageCapture->capture()` call sites are the parked-take rescue/retry paths, untouched by this branch (`QtMediaSource.cpp` has zero diff vs master). `tst_qt_capture_sources` green.
- New camera copy is ViewModel binds, not QML literals: `Memories.selectedWhen`/`selectedWhere` in word_budget_check.py CONTENT, `frontLabel`/`rearLabel` dropped from CHROME; `python3 client/tools/word_budget_check.py` → **`at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)` / PASS**.
- Version: branch is `0.6.21` / versionCode 621 (channel already published 0.6.20 today) — matches the finish doc.
- Scope/publishing: single commit on the feature branch, pushed there only; no master push, no merge, no publish.

## Tests run (this review, Qt 6.11.1, offscreen, rebuilt in `_work/wt-memories-camera/build`)

`tst_capture_photo`, `tst_memories_view_model`, `tst_review_tray`, `tst_qml_client`, `tst_qml_app`, `tst_qt_capture_sources`, `tst_capture_session`, `tst_capture_controller` — **8/8 passed** (68.8 s).

Full-`ctest` stragglers re-confirmed here and are environment-only, matching the finish doc: `tst_artwork_pipeline_log` asserts a Windows `AppData/Roaming/...` log path; `tst_qml_today` probes hardcoded Windows checkout roots (`D:/...`) for the halifax webp. Neither touches a file this branch changed.

## TDD note

The branch is a single commit, so test-before-code ordering cannot be re-proven from history; the finish doc attests named first-failures (Canvas assertion, missing `memoriesRowThumb`, missing `shutterFlash`, missing `memoryStillFrame`), and every new behavior has a dedicated test that fails without the implementation (objectName and negative-literal assertions). One honest exception: the pan claim in point 5 never had a behavioral test at all — which is exactly how B1 survived. B1 is the only thing between this branch and a ship verdict; with pan fixed and a behavioral pan test added, this is otherwise ready.
