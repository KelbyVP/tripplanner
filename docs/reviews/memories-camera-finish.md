# Memories camera finish — 2026-09-25

Branch: **`fix/memories-camera-2026-09-25`**, cut from `origin/master` at `01a022b7` (origin/master had moved past the `c02252c` the patch was filed against; the laptop patch still applied cleanly onto it — nothing under the patch's files had changed).

Commit: **`0c8630be`** — "Finish the Memories camera: flip glyph, shutter feedback, tray, thumbnails, pinch detail". Pushed to `origin/fix/memories-camera-2026-09-25`.

**master was not pushed. Nothing was published.** (The update channel was fetched and read only.)

## Where the work lives

The house checkout at `/home/kelby/projects/TripPlanner` sits on `docs/awt-memories-capture-v2-amend-r1` with uncommitted work from another job (15 files differ between that branch and origin/master, so a literal `git switch` there would have been refused, and stashing foreign WIP was not an option). House practice for job branches is dedicated worktrees (`_work/wt-*`), so this job ran in `_work/wt-memories-camera`. All commits are in the house repo and on origin; the main checkout's dirty state was not touched, and no `git restore` / path checkout / `git clean` / `git reset --hard` was used anywhere.

The pasted laptop patch was saved to `/tmp/opencode/memories-camera.patch` (outside the repo) and applied with `git apply` onto the new branch. The patch's uncommitted laptop state was never on this machine, so nothing needed preserving beyond the patch itself.

## Version

The patch set `VERSION 0.6.20` / versionCode 620. The prompt said keep that **unless the live channel is already at or above 0.6.20**. The live channel (`https://pb.rock-my-retirement.com/updates-tripplanner/latest.json`) published **0.6.20 / versionCode 620 today** (2026-09-25T20:51:33Z, "Android APK shrink"), so 0.6.20 was already taken: **bumped to 0.6.21 / versionCode 621** on the branch, same formula. Nothing was published from this job; the next publish from this branch should be 0.6.21, signed with Dad2023's debug keystore as usual (not done here).

## The five points

1. **Lens switch is the standard Android camera-flip glyph, no words.** The patch's hand-drawn `Canvas` was removed and replaced with the Material `cameraswitch` look — two arrows chasing each other around a circle — drawn as `QtQuick.Shapes` vectors (`Shape`/`ShapePath`/`PathArc` + filled arrowheads, `Skin.kraft`), so it renders identically on Android with no new asset pipeline. No label was invented; `Rear`, `Front`, and `Back` appear nowhere in `CameraView.qml` (Back stays the navigation word). `Capture.facing` still flips `rear`/`front`, `objectName: "cameraFlip"` kept for tests. `Capture.frontLabel`/`rearLabel` (removed by the patch) stayed removed.
2. **After the shutter, something visible happens.** Kept and made provable: `CaptureSession::commitTake` emits `stillSaved(url)` with the **committed file's** `file://` URL; `CaptureController` relays it as `lastStillUrl` + `stillSaved()`; `CameraView` flashes the viewfinder (`shutterFlash`, 0.92 → 0 over 320 ms) and parks that shot in `cameraLastStill`. `tst_capture_photo.cpp` proves the URL equals the file that just committed (and exists on disk), that the spy fires per shot, that a second shutter replaces the thumbnail with the newer shot, and that a refused/stalled shutter flashes nothing. `tst_camera_view.qml` proves the flash rectangle sits at opacity 0 and the thumbnail stays hidden through a denial. **Caveat, stated plainly: no Android device was attached to this machine, so the on-device look of the flash and thumbnail is proven at the unit/QML level only; the laptop's device run should confirm the visual.**
3. **Memories shows the photos; the tray stays off the list.** `AppFrame` no longer calls `Memories.openTray()` when `pendingCount > 0` on entering Memories; leaving Memories calls `Memories.closeTray()`. The Today banner still opens the tray on purpose (`ReviewBanner` untouched). The patched `tst_review_tray.cpp` pins this; I demonstrated the test bites by reverse-applying only the AppFrame hunk — it fails on "the Memories tab must not open the review tray over the photos" — then re-applied.
4. **Rows paint pictures, not "Photo, Photo, Photo".** `MemoryListModel` grew `whenLine`/`placeLine` roles (the patch's `whenStamp`/`whereLine`); the screen hides the caption when it equals the kind label, so a plain photo row shows its 64 px thumbnail (`memoriesRowThumb`), the time, and the place. Tapping the thumbnail (`memoriesThumbTap`, sitting above the row-wide area) opens that photo. `tst_memories_view_model.cpp` now covers the roles with real records (place name, coords fallback `44.65, -63.57`, `wallAt`→`shipAt` fallback) and pins the screen structure.
5. **The opened photo behaves like a gallery.** `MemoryDetail` keeps the patch's `PinchHandler` (1–5×) + `DragHandler` (pan when zoomed) on `memoryStill` (now named for tests), shows `selectedWhen`/`selectedWhere` (C++-tested values), and wraps the label. The dismiss bug is fixed: the backdrop MouseArea clears the selection **only** for taps that land outside the still's frame (`memoryStillFrame`); a tap — or the release at the end of a pinch or drag — on the picture does nothing. Proven behaviorally with real `mouseClick` delivery in `tst_memory_detail.qml` (tap on the photo → selection survives; tap beside → closes). Bite demonstrated by temporarily restoring the old unguarded `onClicked` — the test fails (selection cleared) — then restored.

`captureStill` still encodes the live viewfinder `videoSink` frame; `imageCapture->capture()` remains out of that path (`tst_qt_capture_sources::photoStillUsesViewfinderNotImageCapture` ran green), and the rescue/re-request paths were left as they were.

## TDD

New behavior went test-first: `!qml.contains("Canvas")`/Shapes asserts, `stillSavedCarriesTheShotToTheChrome`, the QML flash/thumbnail test, `memoriesScreenPaintsThumbnailsNotKindWords`, and both MemoryDetail tests were all written first and observed failing (Canvas assertion, missing `memoriesRowThumb`, missing `shutterFlash`, missing `memoryStillFrame`), then made green. The `whenLine`/`placeLine`/selection tests passed immediately on arrival — they pin the laptop patch's already-written VM work rather than new behavior. Points 3 and 5's tests were additionally shown to bite by short, fully-reverted demonstrations described above (nothing was left half-applied; `AppFrame.qml` verified back at `5 insertions(+), 4 deletions(-)` vs master).

One test-harness find worth recording: `app/tests/qml` tests must host components in a shown `Window` for real mouse events to deliver (the note that already exists in `tst_prepare_screen.qml`); the new MemoryDetail tap test follows that pattern.

## Word budget

`python3 client/tools/word_budget_check.py` → **`at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)` / `PASS word-budget`**. `Capture.frontLabel`/`rearLabel` dropped from CHROME and `Memories.selectedWhen`/`selectedWhere` added to CONTENT, exactly as the patch did. No Rear/Front/Back camera-chrome words were added.

## Tests run (Qt 6.11.1, offscreen, Ninja Debug, this worktree)

| Suite | Result |
|---|---|
| `tst_capture_photo` | **Passed** (28 checks incl. 2 new) |
| `tst_memories_view_model` | **Passed** (24 checks incl. 3 new) |
| `tst_review_tray` | **Passed** (patched tray rule) |
| `tst_qml_client` | **Passed** (72 checks incl. flip-glyph + flash tests) |
| `tst_qml_app` | **Passed** (70 checks incl. 2 new MemoryDetail tests) |
| `tst_qt_capture_sources` | **Passed** (viewfinder-not-imageCapture guard) |
| `tst_capture_session`, `tst_capture_controller` | **Passed** |
| Full `ctest` run (136 tests) | 134 passed, 2 failed — see below |

The two full-run failures (`tst_artwork_pipeline_log`: asserts a Windows `AppData/Roaming/...` log path; `tst_qml_today`: "need on-disk halifax webp under a known checkout root") were verified to fail identically on a pristine `origin/master` worktree with none of this job's changes — pre-existing environment issues, not regressions from this branch.

## Not done here, on purpose

- No publish, no release build, no keystore use, no channel write.
- No push of master, no merge to master; only the feature branch was pushed.
- On-device confirmation of the flash, thumbnail, pinch, and flip visuals (no device attached to the house checkout; the unit/QML proofs above are the strongest available here).
