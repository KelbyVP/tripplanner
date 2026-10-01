# Memories UX wave — Implement step 2 (03-talk.md)

Working on `fix/memories-ux-0627` (tip `cd2d989b` after step 1). Step 2 makes
**Talk** a visible **Stop** control with a timer; leaving Memories, closing the
camera, or leaving the app stops the take. The three take buttons wrap so Talk
stays on screen at full size, each verb at least as tall as it was (48 px).
"Nothing captured." is parked under the take buttons, full width. Recording is
not a toast that sits forever; toasts expire. Take photo, Take video, and Talk
stay different words from the filter nouns. No QML literal was added: every new
word is a `MemoriesViewModel` bind (`stopLabel`) or live tick content
(`voiceElapsedS`), and `client/tools/word_budget_check.py` still passes at 24.
Work is done in the existing clean worktree at `/tmp/opencode/tp-memories-ux-0627`.

## What changed

- **Stop control with a timer.** `MemoriesViewModel` gained `stopLabel` =
  `"Stop"` (a take verb, distinct from `Talk` and the filter nouns `Voice` /
  `Photo` / `Video` / `All`). `CaptureSession` gained `voiceElapsedS`, a seconds
  counter incremented on the 50 ms recording tick and reset on `startVoice`,
  exposed through `CaptureController` (`voiceElapsedSChanged`). `MemoriesScreen`
  now paints the Talk button as `Stop 0:NN` while `Capture.state === "recording"`
  and keeps `Talk` at rest; the M:SS count is composed in QML from the live
  bind, so it is content, not chrome.
- **Stop on leave.** `AppFrame` gained `stopLiveTake()` (guarded: only finalizes
  when `Capture.state === "recording"`), wired to `onDestinationChanged` for any
  destination away from `memories` — the tab and nav-action exits. Leaving the
  app is wired in `app/main.cpp` on `QGuiApplication::aboutToQuit`. The on-screen
  Stop button is the third exit and already called `Capture.stopVoice()`.
- **Wrapped take buttons.** The take row changed from `Row` to `Flow` with
  explicit width, so on a narrow phone the three full-size verbs wrap instead of
  being squeezed; each keeps `implicitHeight: 48`.
- **"Nothing captured." parked under the buttons.** The empty line moved from a
  centered float at a fixed offset to an anchor under `takeRow.bottom`, spanning
  the page inset width, left-aligned.
- **Toasts expire.** `CaptureSession::setToast` arms a 4 s single-shot timer that
  clears the toast; clearing the toast stops the timer. The `Recording` notice no
  longer pins the sentence forever.

## TDD failing output before the fix

New tests failed first:

```
tst_memories_view_model.cpp:369: error: 'class MemoriesViewModel' has no member named 'stopLabel'
FAIL!  TstMemoriesViewModel::stopControlHasItsOwnWordAwayFromTheFilterNouns()
```

```
FAIL!  TstCaptureVoice::voiceElapsedSAdvancesWhileRecording()
       (voiceElapsedS() was 0 and stayed 0 — no member / no tick)
FAIL!  TstCaptureVoice::stoppingOnLeaveFinalizesAndNoopWhenIdle()
FAIL!  TstCaptureVoice::toastExpiresAfterAShortInterval()
       (toast never cleared on its own)
```

`tst_qml_client`:
```
FAIL!  tp_qml::MemoriesScreen::test_take_verbs_stay_full_size_on_a_narrow_screen()
       'verify()' returned FALSE.  (Flow / full-size / anchors)
FAIL!  tp_qml::MemoriesScreen::test_empty_line_parks_under_the_take_buttons_full_width()
```

## Verification run here

- `tst_memories_view_model` **29/29** (was 28).
- `tst_capture_voice` **24/24** (was 21).
- `tst_qml_client` **74/74** (was 72), includes `tst_memories_screen.qml`.
- `tst_qml_app` **75/75** (was 74), includes the new shell stop-on-leave test.
- `tst_memories_chrome` 12/12, `tst_memories_person_search` 6/6, `tst_banner_policy`
  9/9, `tst_review_tray` 17/17, `tst_voyage_stats` 6/6, `tst_capture_session` 11/11.
- `client/tools/word_budget_check.py` **PASS at 24**.
- App executable `TripPlannerApp` links clean with the `main.cpp` change.

Two C++ suites show one failure each, and both are **pre-existing on this
branch**, on files this step did not touch:

- `tst_memories_review::detailPaintsSelectedSourceOrPoster` — asserts
  `MemoryDetail.qml` contains no `QtMultimedia`, but step 1 added a real video
  surface to that file. This step neither changed `MemoryDetail.qml` nor that
  test, and per the decided rule I did not loosen it.
- `tst_capture_controller::wireProductionPlantsNoFakeAndMainConstructsGraph` —
  asserts `QtLocationSource.cpp` contains `lastKnown`, but that file (last
  touched at `3871346f`, before this wave) has neither `getLastKnownLocation`
  nor `lastKnown`. This step did not touch it.

Neither regression is introduced by step 2; I report both rather than hide them.

## Deliberately not touched

- FileCaptureIndex sideways behavior (`b0aa801` kept: only a wide unmarked JPEG
  is rewritten; portraits are not turned). No rotation rule edited.
- Findings 18 (person search / Enroll off the library) and 19 (voyage stats) —
  no implement job, left off.
- Proposed-share gallery and the "Screening is not ready." sentence (finding 17)
  — off the grid, not built, no sentence added.
- `captureStill` still encodes `videoSink` and never calls
  `imageCapture->capture()`.
- The pinned session tests `closeDuringVoiceRecordingKeepsRecording` and
  `screenOffDoesNotFinalize` (camera-Close and app-inactive/hidden do not stop a
  voice take) were left exactly as-is; the new stop-on-leave routes through
  `Capture.stopVoice()` from the shell, so it does not rewrite the session
  guard.
- No captioning model and no new QML literal; every new word is a bind
  (`Memories.stopLabel` in `word_budget_check.py`) or live tick content.
- `tst_memories_review` / `tst_capture_controller` failures above were not
  "fixed" by loosening tests.
- Master is untouched; nothing was merged, no APK is published, the phone app is
  not uninstalled.

## Commit

`3c9fd458` on `fix/memories-ux-0627` (14 files, +220/−19), fast-forward pushed to
`origin/fix/memories-ux-0627` (`cd2d989b..3c9fd458`, no force). This report
(`03-talk.md`) lives in the main tree and is not committed, matching
`01-plan.md` and `02-playback.md`.
