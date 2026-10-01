# Memories camera review fix — 2026-09-25

Pre-filed fix for the Memories camera, acting on `docs/reviews/memories-camera-review.md`.

Review verdict, quoted: **"Verdict: do not ship"** — "One blocking defect was found — a silent, test-invisible dead pan in the photo detail" (B1: `memoryStill` was positioned with `anchors.centerIn: parent`, so the `DragHandler`'s x/y writes were reasserted by the anchor and the pan was a no-op). This job fixed that defect on the same branch. With B1 fixed, nothing blocking remains, so the branch is shippable.

Ship: yes

## Where the work lives

Branch: **`fix/memories-camera-2026-09-25`** — the same branch named in `docs/reviews/memories-camera-finish.md`, in the dedicated worktree `_work/wt-memories-camera`, exactly where the review ran. No second branch, no merge, no publish.

New commit: **`3b4e3ca6`** — "Fix the dead pan in the Memories photo detail (review B1)." Pushed to `origin/fix/memories-camera-2026-09-25` only.

**master was not pushed. Nothing was merged. Nothing was published.** (The house checkout on `docs/awt-memories-capture-v2-amend-r1` with its foreign WIP was not touched.)

## What was fixed (B1)

The review's suggested shape, followed:

1. **`app/qml/components/MemoryDetail.qml`** — dropped `anchors.centerIn: parent` from `memoryStill` (it is frame-sized, so x=0/y=0 at rest is the identical centered pose; the existing `onSourceChanged` reset to `x=0, y=0` now works as written, exactly as the review predicted). Position is managed purely by `x`/`y`, so the `DragHandler` pan and the `PinchHandler` zoom are both live at any scale > 1×.
2. **`app/tests/qml/tst_memory_detail.qml`** — added `test_pan_zoomed_still_actually_moves_the_image`: hosts the detail in a shown `Window`, zooms the still to 2×, drives a **real press/move/release drag** through the `DragHandler`, and asserts the still's position actually changed (and that the in-frame release does not reset or dismiss). This is the behavioral test the review said was missing — the old structural test only proved the handlers exist.

TDD: the test was written first and observed **failing on `0c8630be`** (fix stashed, plugin rebuilt, pan dead — `verify(still.x > 10)` returned FALSE), then made green by the fix. The bite was demonstrated by rebuild, not by assertion-only means.

## Honest notes from the loop

- **The QML-module rebuild trap:** `MemoryDetail.qml` lives in the compiled `TripPlanner.Memories` QML module, so editing it does nothing until the plugin relinks — while `tst_*.qml` files load from disk. The first post-fix runs therefore silently tested stale QML and kept failing. Recorded here so the next job doesn't burn the same half hour: after touching any `app/qml` component, rebuild before believing a red or green.
- An interim theory (the backdrop MouseArea's press grab starving the `DragHandler`, needing an `onPressed` decline) was tested empirically and **refuted** — the pan works with the backdrop untouched. That change was discarded; the committed diff is the minimal anchor fix plus the test, nothing else.
- The pan is deliberately unbounded while enabled (`xAxis/yAxis.enabled: scale > 1.01`), matching the review's suggested shape; elastic/bounded panning was not asked for and was not added.

## Guards re-checked (all untouched by this fix)

- `captureStill` still encodes the live viewfinder `videoSink` frame and does not call `imageCapture->capture()` — no C++ changed at all (diff is the two QML files only); `tst_qt_capture_sources` green.
- No `Rear`/`Front` words and no `Back` camera-chrome word were added anywhere.
- No new copy: no QML text literals added, so no ViewModel binds needed. `python3 client/tools/word_budget_check.py` → **`at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)` / PASS** — exactly 24, as required.

## Tests run (Qt 6.11.1, offscreen, this worktree)

The same 8 suites the review ran, after the fix:

`capture_photo`, `memories_view_model`, `review_tray`, `qml_client`, `qml_app`, `qt_capture_sources`, `capture_session`, `capture_controller` — **8/8 passed** (68.2 s). The new pan test rides in `tst_qml_app`.

Unchanged environment-only stragglers (`tst_artwork_pipeline_log`, `tst_qml_today` Windows-path issues) were not re-chased; they fail identically on pristine `origin/master` per the finish doc and touch nothing this branch changed.

## Still outstanding (carried, not introduced)

- On-device visual confirmation (flash look, thumbnail, flip glyph, pinch **and now pan** feel) — no device attached here, same as the review and finish doc note. Belongs on the pre-publish device checklist; N3 stands.
