# Shutter step (04-shutter.md) on fix/memories-ux-0627

Working on the shutter/camera task described in the prompt step 3. I'm on
`fix/memories-ux-0627` in the clean worktree `/tmp/opencode/tp-memories-ux-0627`,
tip `3c9fd458` (after step 2). The current checkout `docs/awt-memories-capture-v2-amend-r1`
is dirty with unrelated work, so I use the existing worktree — the prompt's rule for
when the checkout is dirty.

I ran the Qt tests on this machine (`/opt/Qt/6.11.1/gcc_arm64`, build in
`_work/build`): `tst_qml_client` and `tst_qml_app` both run headless here and pass.
So I could do real TDD. Every new behavior is pinned by a test that failed first.

## What changed

All four files are QML — no C++ behaviour was touched.

**`client/qml/MemoriesScreen.qml`** — Take photo now forces `Capture.mode = "photo"`
before `Capture.openCamera()`. Take video already forced video mode (step 1/2); that is
unchanged. The two verbs stay different words from the filter nouns.

**`client/qml/capture/CameraView.qml`** — the shutter work:
- A tap takes or stops the mode that is showing; the `onPressAndHold`/`onReleased`
  long-press-to-video behaviour is removed, so a long press can no longer start video.
- While `Capture.state === "recording"`, the shutter flips to a recording look, a `Rec`
  label (`cameraRecording`) and the remaining seconds (`cameraRemain`, `M:SS` live from
  `Capture.clipRemainS`) paint on the shutter group. Both are `visible`-bound to the
  recording state.
- The always-on `Smooth`/`Standard` quality strip is removed (finding 3: it read as a
  dead control). It no longer paints at rest.
- The last-shot thumbnail is now a tap target (`cameraLastStillTap`) that emits
  `lastStillActivated()` so the shell can open that picture.
- Close is a real target: a 72×40 pill button, not 14px type.
- The shutter, the last-shot thumbnail, and the recording blink/labels sit together in
  one lower-left group; the flip drawing stays the only lens control and there is no
  Rear/Front wording.

**`app/qml/AppFrame.qml`** — the last-shot open hand-off. `CameraView` cannot reach the
`Memories` singleton (it lives in its own module), so the shell does the open:
`openStillFromCamera()` records the tapped still URL, closes the camera, and the memories
page's `onStateChanged` reaction looks the id up by URL (`stillIdByUrl` map from a hidden
`Repeater` over `Memories.items`) and calls `Memories.select(id)` instead of the plain
`clearSelection()` on that one tap. App-taken photos stay in private `captures/` storage
and the import sheet is never opened — this only selects the picture the camera already
saved.

**Tests** — `tst_memories_screen.qml` gained a take-photo-forces-photo-mode test;
`tst_camera_view.qml` gained long-press, recording surface, last-shot tap, Close target,
and hidden-quality-strip tests. All went red first, then green after the fix.

## Verification run here

- `tst_qml_client` **80/80** (was 74). Includes `tst_camera_view.qml` and
  `tst_memories_screen.qml`; the five new tests pass.
- `tst_qml_app` **75/75** (includes `tst_shell.qml`, `tst_memory_detail.qml`) — the
  AppFrame last-shot wiring and shell camera/back flows are green.
- C++ suites green and unchanged: `tst_memories_view_model` 29/29, `tst_memories_chrome`
  12/12, `tst_capture_session` 11/11, `tst_capture_voice` 24/24.
- `client/tools/word_budget_check.py` **PASS at 24**.
- No C++ was touched, so nothing needed relinking beyond the QML modules.

## Failing output before the fix (TDD red)

```
FAIL!  MemoriesScreen::test_take_photo_forces_photo_mode_before_the_camera_opens()
       Compared values are not the same
FAIL!  CameraView::test_long_press_does_not_start_video()
       Compared values are not the same
FAIL!  CameraView::test_recording_shows_shutter_state_and_remaining_time()
       'verify()' returned FALSE.
FAIL!  CameraView::test_last_shot_thumbnail_asks_the_shell_to_open_that_picture()
       Uncaught exception: Cannot call method 'connect' of undefined
FAIL!  CameraView::test_quality_strip_is_hidden_at_rest()
       Uncaught exception: Cannot read property 'length' of undefined
```

All failed before the corresponding fix and pass now. Three test-authoring bugs were
fixed in the tests themselves (the shared `Capture` singleton means a long-press test
must compare toast before/after, not assume it is empty; the signal is on the CameraView
root, not the hosting Window; the node walk must guard `node.children`).

## Pre-existing failures I did not touch

As in step 2, two C++ suites fail on files this step did not change, and per the decided
rule I did not loosen them:

- `tst_memories_review::detailPaintsSelectedSourceOrPoster` — asserts `MemoryDetail.qml`
  contains no Qt Multimedia, but step 1 added a real video surface to that file. Step 3
  neither changed `MemoryDetail.qml` nor that test.
- `tst_capture_controller::wireProductionPlantsNoFakeAndMainConstructsGraph` — asserts
  `QtLocationSource.cpp` contains `lastKnown`, which that file (last touched at
  `3871346f`, before this wave) does not.

## Deliberately not touched

- FileCaptureIndex sideways behaviour (`b0aa801` kept) — no rotation rule edited.
- Findings 18 (person search / Enroll off the library) and 19 (voyage stats) — no
  implement job, left off.
- Proposed-share gallery and the "Screening is not ready." sentence (finding 17) — off
  the grid, not built.
- `captureStill` still encodes `videoSink` and never calls `imageCapture->capture()` —
  not touched.
- No C++ change: `CaptureSession::closeCamera` and the pinned session tests
  (`closeDuringVoiceRecordingKeepsRecording`, `screenOffDoesNotFinalize`) were left
  exactly as-is. Close keeps a finished still (it stays in the index once saved); an
  in-progress video/voice take is only dropped when the traveler explicitly taps Close or
  back (the "you say so" is the explicit close action). System back does the same as the
  on-screen Close for the viewfinder on top, per the decided rule — there is no separate
  back handler to change in this tree.
- The always-on `Smooth`/`Standard` strip was hidden (finding 3); it does not reappear,
  and the camera's own literals (`Close`, `Rec`, `Photo`, `Video`) follow the existing
  CameraView chrome pattern, not the resting-library word budget (which stays at 24).
- Master is untouched; nothing merged, no APK published, the phone app not uninstalled.

## Commit

`158f0c16` on `fix/memories-ux-0627` (5 files, +318/−114), after `3c9fd458`,
fast-forward pushed to `origin/fix/memories-ux-0627` (`3c9fd458..158f0c16`, no force).
No other branch was pushed. This report (`04-shutter.md`) lives in the main tree and is
not committed, matching the earlier wave reports.


