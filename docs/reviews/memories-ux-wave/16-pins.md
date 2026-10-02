# memories-r3-pins — 16-pins

Job: reconcile the three red subtests so the suite matches the shipped adversarial-review
behavior, and remove the camera Photo/Video mode words. Branch `fix/memories-ux-0627`,
started from filing tip `019f572ff1ef3f645d8e5bdbbef8e4d68d3c79b1` (origin tip at start;
no predecessor had pushed past it). No master merge, no force push.

**New tip: `26a364866adbfac5cfe2a67540886f5eb9d14b62`** — commit
"memories-ux: camera Photo/Video mode words off the chrome, three red pins reconciled to
the shipped review" (3 files, +44/−48), fast-forward pushed to
`origin/fix/memories-ux-0627` (`019f572f..26a36486`). This report is not committed,
per the wave convention set in `01-plan.md`.

## Predecessor results

`12-pins.md`, `13-tray.md`, and `15-fix.md` are present and record stopped r2 jobs.
**`14-review.md` is missing** — `15-fix.md` stopped because of it. Per the prompt this job
continued from `origin/fix/memories-ux-0627` anyway. Door result path
(`/home/kelby/projects/TripPlanner/docs/reviews/memories-ux-wave/16-pins.md`) is visible
from this seat; this same file is written there and in the worktree.

## Worktree note

`git worktree add` for the branch would have failed: `fix/memories-ux-0627` was already
checked out at `/tmp/opencode/tp-memories-ux-0627` — a clean leftover from the r2 jobs
(they created it, then worked in the main checkout). It is at the filing tip with zero
modifications; it was left untouched. This job worked in a new detached worktree
`/tmp/opencode/tp-memories-r3-pins` from `origin/fix/memories-ux-0627` and pushed
`HEAD:fix/memories-ux-0627`, which cannot collide with that checkout. The branch
`docs/awt-memories-capture-v2-amend-r1` and the main checkout were not touched.

## Red first

Reproduced at filing tip `019f572f` (matching the red run recorded in `10-review.md`):
each subtest run individually fails —
- `tst_capture_video cameraViewExistsAndPinsHoldToVideo` → `'qml.contains("onPressAndHold")'
  returned FALSE` (hold-to-video is press-and-hold)
- `tst_capture_video videoModeShutterTapDoesNotTakePhoto` → `'hold > clicked' returned FALSE`
  (hold follows tap)
- `tst_memories_review detailPaintsSelectedSourceOrPoster` → `'!qml.contains("MediaPlayer")
  && !qml.contains("VideoOutput") && !qml.contains("QtMultimedia")' returned FALSE`
  (Memories detail must not pull Qt Multimedia)

## Subtest by subtest — before / after

### tst_memories_review::detailPaintsSelectedSourceOrPoster
- **Before (stale pre-supersede Brief 18 K17 pin):** `MemoryDetail.qml` must paint media
  with `Image`, bind `selectedSource`/`selectedPoster`, and contain **no**
  `MediaPlayer`/`VideoOutput`/`QtMultimedia` ("detail must not pull Qt Multimedia").
- **After (K17 supersede note, per the ruling recorded in `10-review.md`):** the photo path
  still must use `Image` and bind `selectedSource`/`selectedPoster`; `MediaPlayer` still
  banned (playback stays the declarative surface); the detail must host its own `Video`
  playback surface (`detailVideo`); and inside the photo `Image` (`memoryStill`),
  `selectedSource` may appear only as the photo-kind fallback (guarded by
  `Memories.photoLabel`), with the non-photo leg returning `selectedPoster` only — a video
  file is never loaded into the photo `Image`.
- **Test-only change.** No production change; playback `cd2d989b` stands.

### tst_capture_video::cameraViewExistsAndPinsHoldToVideo
- **Before (stale pre-supersede Brief 15 K18 pins):** `CameraView.qml` must contain
  `onPressAndHold` ("hold-to-video is press-and-hold"), the words `Photo` and `Video`
  ("Photo strip stays" / "Video strip stays"), and `Smooth`/`Standard` (quality strip).
  First red assertion was `onPressAndHold` — the shipped shutter (`158f0c16`) removed it.
- **After:** `onPressAndHold` must be **absent** (a long press does not start video — the
  tap starts and stops the clip); `Smooth`/`Standard` must be absent (quality strip gone,
  also shipped by the shutter job, sat below the first failing assertion);
  the quoted `Photo`/`Video` mode words must be absent from the camera chrome; the rest of
  the pin (QtMultimedia import, `takePhoto()`/`startVideo()`/`stopVideo()`/`closeCamera()`,
  top/bottom chrome, toast-literal and network bans) is unchanged.
- **Production change:** the Photo/Video mode strip (the two mode `Text`s and their
  `Capture.mode =` tap handlers) removed from `client/qml/capture/CameraView.qml`. The
  shutter still branches on `Capture.mode`, which now only the Memories take verbs set
  (`Capture.mode = "video"` before `openCamera()`), per the amended spec §6.1.

### tst_capture_video::videoModeShutterTapDoesNotTakePhoto
- **Before (stale):** the `cameraShutter` block had to contain `onClicked` followed by
  `onPressAndHold` ("hold follows tap") and the tap segment had to contain `Capture.mode`,
  `startVideo()`, `stopVideo()` ("K18: Video strip must change the shutter tap").
  Red at `hold > clicked` — no `onPressAndHold` exists in the shipped viewfinder.
- **After:** `onPressAndHold` must be **absent** from the shutter block; `onClicked` must
  branch on `Capture.mode === "video"` with `stopVideo()`/`startVideo()` in the video leg,
  and `Capture.takePhoto()` must appear only after the `else` (the photo take lives only in
  the non-video leg).
- **Test-only change** beyond the same CameraView strip removal.

## Camera Photo/Video mode words: gone

`client/qml/capture/CameraView.qml` no longer contains the words `Photo` or `Video` in the
chrome — no `text: "Photo"`, no `text: "Video"`, no `Capture.mode =` assignment. What
remains are the Qt `VideoOutput` viewfinder type and the take verbs `takePhoto()`,
`startVideo()`, `stopVideo()`. The Memories filter nouns (`Photo`/`Video` as
`photoLabel`/`videoLabel` binds) and take verbs (`Take photo`/`Take video`) on
`MemoriesScreen.qml` are untouched, as are the `cameraChoiceOn`/`cameraChoiceOff` skin
tokens (still defined; their palette pins stay green). Word budget still 24
(`word_budget_check.py`: "at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)" — PASS).

## Tests run (Qt 6.11.1 / gcc_arm64, offscreen, Ninja)

- Red, before the update (filing tip `019f572f`): the three subtests above, one at a time —
  each 1 failed.
- Green, after (`26a36486`):
  - `tst_capture_video` — **33 passed, 0 failed**
  - `tst_memories_review` — **10 passed, 0 failed**
  - `tst_qml_client` (includes `tst_camera_view.qml`, which instantiates the changed
    `CameraView`) — **85 passed, 0 failed**
  - `client/tools/word_budget_check.py` — PASS at 24
  - `all_qmllint` — exit 0 (pre-existing warnings only)

The five ctest entries `10-review.md` attributes to pre-existing failures
(`tst_capture_index_import`, `tst_capture_controller`, `tst_artwork_pipeline_log`,
`tst_qml_today`, `tst_android_manifest`) were left alone, out of scope.

Not done here, per the job: the review tray (`09-review-tray.md`) and a second Today
hold-to-talk remain unimplemented. No Door jobs filed.
