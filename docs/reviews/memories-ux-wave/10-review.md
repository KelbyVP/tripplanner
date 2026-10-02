# 10 — Wave review of fix/memories-ux-0627

This review covers the full diff of `fix/memories-ux-0627` since `origin/fix/memories-grid-0622` at b0aa801, checked against the eight step docs (01-plan through 09-review-tray) and the decided rules in the wave prompt. Priority checks: captureStill must still encode videoSink and must not call `imageCapture->capture()`; app-taken photos stay in private storage with no gallery/camera-roll save; the grid carries no "Screening is not ready." sentence, no enroll control, no person search, no voyage card, and no Proposed-share picture gallery; capture verbs stay distinct from the All/Photo/Video/Voice names; tiles print no per-tile date-and-place; portrait files are not turned upright (b0aa801 behavior kept: only a wide unmarked JPEG is rewritten); system back equals on-screen Close/Back; and the resting word budget of 24 holds, with any new sentence present as a ViewModel bind in `client/tools/word_budget_check.py` rather than a new QML literal.

## Verdict

The wave is **incomplete and not red-free**. Six of the eight steps (playback, talk,
shutter, land, detail, bin) are implemented, committed, and conform to the decided
rules, but **steps 7 (`08-filters`) and 8 (`09-review-tray`) are not implemented at
all** — their docs are one-line stubs, no code or test changed, no commits. The
branch tip is also red on **three C++ subtests in two suites that pass at base**
(`tst_memories_review::detailPaintsSelectedSourceOrPoster`,
`tst_capture_video::cameraViewExistsAndPinsHoldToVideo`,
`tst_capture_video::videoModeShutterTapDoesNotTakePhoto`); each pins behavior the
wave's own supersede notes (K17 brief-18, K18 brief-15, both committed in
`5d84886a`) explicitly override, and the "no test deletion/loosening except the
Library-on-screen ban" rule blocked the implementer from reconciling them. That is
a decision point for the orchestrator, not an implementer bug — but until it is
resolved the branch cannot close. Five further ctest failures are pre-existing at
base and out of scope.

## Step status (02–09 against the branch)

| Step | Doc | State | Evidence |
|---|---|---|---|
| 1 playback | `02-playback.md` | **Done**, `cd2d989b` | tile + detail playback, `fileUrl`/`transcript` roles, day-title tap targets |
| 2 talk | `03-talk.md` | **Done**, `3c9fd458` | Stop verb, `voiceElapsedS` timer, stop-on-leave wired in `AppFrame`/`main.cpp` |
| 3 shutter | `04-shutter.md` | **Done**, `158f0c16` | mode-forced takes, recording readout, real Close, last-shot opens picture |
| 4 land | `05-land.md` | **Done**, `2830a646` | `pendingStillOpen`/`rememberStill`, close lands on the just-saved still |
| 5 detail | `06-detail.md` | **Done**, `51ab7c22` | full-screen still, scrim floaters, pan/zoom, `Qt.Key_Back` → `clearSelection` |
| 6 bin | `07-bin.md` | **Done**, `d636a50c` | trash → can → Confirm, restore, can-tap dismisses Confirm |
| 7 filters | `08-filters.md` | **NOT done** — doc is a 1-line stub; no diff, no commit | filter row still bound to `allLabel`/`photoLabel`/`videoLabel`/`voiceLabel` (`MemoriesScreen.qml:205–244`), camera still paints "Photo"/"Video" (`CameraView.qml:304,316`), no `libraryLabel` bind, no underline/shape, chip tap areas still overlap (`anchors.margins: -14` with `spacing: 12`) |
| 8 review-tray | `09-review-tray.md` | **NOT done** — doc is a 3-line stub; no diff, no commit | `ReviewTray.qml` untouched: `confidenceWord` ("Cannot tell") at `:37,88`, `useForNextLabel` ("Use for the next 7 items") at `:123,129`; Today `CaptureBar` still hold-to-talk (`features/today/qml/CaptureBar.qml:76,80`) and its camera button is not photo-only (`:99–100`) |

Findings #9, #10, #13 from `01-plan.md` (all mapped to steps 7/8) are therefore
unaddressed.

## Decided-rule checks for the implemented steps (1–6)

Verified against the tip worktree (`/tmp/opencode/tp-memories-ux-0627`):

- **captureStill encodes videoSink, never `imageCapture->capture()`.** Confirmed:
  `QtMediaSource::captureStill` (`client/capture/QtMediaSource.cpp:945–982`) grabs
  `session.videoSink()->videoFrame()` and encodes it; the two `imageCapture->capture()`
  calls (lines 378, 995) are only in the separate `setupPhoto`/`retryStill` rescue
  paths, not in `captureStill`. This rule was unchanged by the wave.
- **App-taken photos stay private, no gallery/camera-roll save.** Confirmed: writes go
  to `AppDataLocation/captures` (`m_mediaRoot`); no `QMediaCapture` gallery intent.
- **"Screening is not ready." stays off the grid.** Confirmed: the string exists only in
  `MemoriesViewModel.cpp:580` (the `shareDayBlockedLine` bind) and its two pin tests;
  `MemoriesScreen.qml` paints it zero times. It is not a grid header line.
- **No enroll, no person search, no voyage card on the library.** Confirmed: enroll is
  `visible: false` (`MemoriesScreen.qml:265`); person search stays gated on
  `Memories.searchOpen` (no library entry re-added); no voyage-stats card embedded.
- **Capture verbs stay distinct from the filter nouns.** Confirmed: take verbs are
  `Take photo` / `Take video` / `Talk` / `Stop` (`MemoriesViewModel.cpp` `takePhotoLabel`/
  `takeVideoLabel`/`takeVoiceLabel`/`stopLabel`); filter nouns are `All` / `Photo` /
  `Video` / `Voice`. No shared label string between the two rows.
- **Grid tiles print no per-tile date-and-place.** Confirmed: the tile delegate binds
  only `fileUrl`/`posterUrl`/`transcript`/`kindLabel`; no `whenLine`/`whereLine` per
  tile. When/where surface only in the detail.
- **System back equals on-screen Close/Back for the detail.** Confirmed: step 5 added a
  `Qt.Key_Back` handler on `MemoryDetail` that calls `Memories.clearSelection()`, matching
  the on-screen Back; pinned by `tst_memory_detail.qml:344,357`. (The camera viewfinder
  has no system-back handler, but that is pre-existing at base — see below.)
- **No captioning model added; no new QML literal; word budget stays 24.** Confirmed:
  `client/tools/word_budget_check.py` passes at 24 on both base and tip; every new
  sentence (`stopLabel`, `localOnlyLine`, `selectedTranscript`, `nextLabel`/
  `previousLabel`/`doneLabel`, etc.) is a `MemoriesViewModel` bind registered in the
  script, not a QML literal.
- **Delete flow is a trash can that becomes Confirm.** Confirmed: `trashOpen` toggles the
  trash label to `Confirm`, tapping the can/Confirm runs `Memories.trashSelected()`;
  can-tap dismisses Confirm (step 6).
- **FileCaptureIndex sideways behavior untouched.** Confirmed: `FileCaptureIndex.cpp` is
  not in the wave diff; b0aa801's rule (only a wide unmarked JPEG is rewritten) is kept.

## Test evidence — base vs. tip (authoritative)

Built and ran the full ctest suite in two clean worktrees: base `b0aa8015`
(`/tmp/tp-base-review`) and the wave tip `d636a50c`
(`/tmp/opencode/tp-memories-ux-0627`). Both configure against Qt 6.11.1/gcc_arm64.

The **7 failing ctest entries at the wave tip** decompose cleanly:

| ctest entry | Base `b0aa8015` | Wave tip | Attribution |
|---|---|---|---|
| `tst_capture_index_import` | **Fail** | Fail | pre-existing |
| `tst_capture_controller` | **Fail** | Fail | pre-existing (`lastKnown` assert, `QtLocationSource.cpp` untouched by wave) |
| `tst_capture_video` | **Pass** | **Fail** | **wave-introduced** |
| `tst_memories_review` | **Pass** | **Fail** | **wave-introduced** |
| `tst_artwork_pipeline_log` | **Fail** | Fail | pre-existing |
| `tst_qml_today` | **Fail** | Fail | pre-existing |
| `tst_android_manifest` | **Fail** | Fail | pre-existing |

So the wave adds **exactly two new red test binaries (three subtests)** on top of five
pre-existing failures. The QML suites `tst_qml_client` and `tst_qml_app` pass at the tip
(all new QML tests green). Word budget passes at 24 on both.

## Wave-introduced red tests — decision required (not implementer fault)

These three subtests pass at base and fail at the tip. Each encodes pre-amendment
behavior that the wave's own committed supersede notes override, and the implementer was
bound by the rule *"do not delete or loosen tests except the Library-on-screen ban that
the plan step is required to change"* — so they correctly left the tests untouched and
reported them rather than quietly loosening them.

1. **`tst_memories_review::detailPaintsSelectedSourceOrPoster`**
   (`client/tests/tst_memories_review.cpp:129`). Asserts `MemoryDetail.qml` contains no
   `QtMultimedia`/`MediaPlayer`/`VideoOutput` ("detail must not pull Qt Multimedia") —
   the old Brief-18 K17 pin. Step 1/5 added a real video/voice playback surface to the
   detail, which the wave's K17 supersede note explicitly authorizes ("the wave adds
   play from the tile and the detail … no embedded player UI beyond playback of the
   selected memory"). The pin is now stale. **Requires a ruling:** amend this specific
   pin to match superseded K17 (allow the `Video` surface while still asserting the
   photo path uses `Image` and a video file is never loaded into the photo `Image`) — or
   revert the detail playback. This is not "loosening to hide a bug"; it is aligning a
   pin the spec amendment already superseded.

2. **`tst_capture_video::cameraViewExistsAndPinsHoldToVideo`** and
   **`videoModeShutterTapDoesNotTakePhoto`** (`client/tests/tst_capture_video.cpp:116,149`).
   The first asserts `CameraView.qml` contains `onPressAndHold` ("hold-to-video is
   press-and-hold"); the second asserts `onPressAndHold` follows `onClicked` in the shutter
   block. Step 3 deliberately removed `onPressAndHold` so that, in video mode, a tap
   starts/stops the clip and a long-press does nothing — which the wave's K18 supersede
   note and amended spec §6.1 require ("a long press does not start video … shutter
   starts/stops the clip"). The two pins encode the pre-supersede K18 ("press-and-hold
   shutter = video"). **Requires a ruling:** update these two pins to the post-supersede
   gesture (tap in video mode = start/stop; long-press = no video) — or restore
   hold-to-video. Note the step-3 report's "C++ suites green" line did not run
   `tst_capture_video`, so this regression was not caught in-step.

The step reports labelled `detailPaintsSelectedSourceOrPoster` as "pre-existing on this
branch"; strictly it is wave-introduced (green at base, red at tip). The
`wireProductionPlantsNoFakeAndMainConstructsGraph` failure in `tst_capture_controller`,
by contrast, is genuinely pre-existing (its target `QtLocationSource.cpp` and the test
are both untouched by the wave and fail at base too).

## Soft findings for the pre-filed fix job (non-blocking nits)

- **`localOnlyLine` overlaps the filter row.** In `MemoriesScreen.qml`,
  `memoriesLocalOnly` anchors to `takeRow.bottom + 12` and `filterRow` anchors to
  `takeRow.bottom + 10`; both are visible whenever `capturedCount > 0`, so the
  "Pictures live only in this app" sentence and the kind-filter chips collide at the same
  y. Step 4 should stack the filter row *below* the local-only line (or vice-versa).
- **`MemoryDetail` top bar is a full-screen scrim, not a strip.** The comment says "a
  translucent strip keeps them readable without a band that shrinks the photo," but
  `topBar` is `anchors.fill: parent` with a full-screen `Rectangle` at `opacity: 0.42`,
  so the entire still is dimmed, not just the top band. Confirm intended extent.
- **Camera viewfinder has no system-back handler** (no `Qt.Key_Back`/`onBackRequested`
  on `CameraView`/`cameraViewPage`); the on-screen Close calls `Capture.closeCamera()` but
  system back does not. This is **pre-existing at base** (base `CameraView.qml` has no
  back handling either), so it is out of scope for this wave but worth noting: the
  "system back equals on-screen Close" rule was satisfied only for the detail, not the
  viewfinder.

## Pre-existing failures (out of scope, not caused by the wave)

`tst_capture_index_import`, `tst_capture_controller`
(`wireProductionPlantsNoFakeAndMainConstructsGraph` — asserts `QtLocationSource.cpp`
contains `lastKnown`/`getLastKnownLocation`, which it does not; last touched at
`3871346f`, before this wave), `tst_artwork_pipeline_log`, `tst_qml_today`,
`tst_android_manifest`. All fail identically at base `b0aa8015`.

## Recommended next actions

1. Implement **step 7** (`08-filters`) and **step 8** (`09-review-tray`), or split them
   into their own follow-up wave and re-scope this one to steps 1–6.
2. Get a ruling on the three wave-introduced red subtests (items above): amend the stale
   K17/K18 pins to the superseded behavior, or revert the feature. Do not ship the branch
   red on tests that encode behavior the wave itself superseded.
3. Fix the `localOnlyLine`/`filterRow` overlap (step 4) and confirm the detail scrim
   extent.
4. Leave the five pre-existing failures alone (tracked separately).
