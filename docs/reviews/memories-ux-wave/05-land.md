# 05 — Land after a take

Step 4 on `fix/memories-ux-0627`. After a take, land on that picture in the library, at the top of its day. The thumbnail beside the shutter opens it. One ViewModel bind, registered in `word_budget_check.py`, says the pictures live only in this app. No gallery or camera roll. No QML literal. On an empty library, a real Add photos button next to the take buttons opens the system picker, not the in-app import sheet.

I use the clean worktree `/tmp/opencode/tp-memories-ux-0627` at tip `158f0c16` (the current checkout is dirty with unrelated work). Qt tests run headless here (`/opt/Qt/6.11.1/gcc_arm64`, build under `_work/build`), so this is real TDD: each behavior gets a test that fails first.

The landing after a take reuses the step-3 open hand-off in `app/qml/AppFrame.qml`: when a still is saved, record it as the landing target so closing the viewfinder selects that picture instead of clearing. A new `Memories.localOnlyLine` bind states the pictures live only in this app, and the empty library gains an Add photos button beside the take verbs that calls `Capture.importPhotos()` — the system picker, not the in-app import sheet.

Tests written first: `tst_memories_screen.qml` gains the local-only caption bind test and the empty-library system-picker test; `tst_shell.qml` gains the landing-target test. All three fail before the corresponding change.

## Failing output before the fix (TDD red)

```
FAIL! : tp_qml::MemoriesScreen::test_empty_library_add_photos_opens_system_picker() 'verify()' returned FALSE. ()
FAIL! : tp_qml::MemoriesScreen::test_library_says_pictures_live_only_here_as_a_bind() 'verify()' returned FALSE. ()
FAIL! : tp_qml::Shell::test_after_a_take_the_still_becomes_the_landing_target() 'verify()' returned FALSE. ()
```

Captured by stashing only the implementation (the three new tests left in place), rebuilding, and running the two new `MemoriesScreen` tests together and the new shell test alone. Each `verify()` was the first assertion of its test: the Add photos button in the take row, the caption bind, and the `rememberStill()` seam. After restoring the implementation all three pass.

## What changed

All six files are listed below; four are QML/C++ behavior, one is the test, one the gate.

- **`client/memories/MemoriesViewModel.h` / `.cpp`** — new `localOnlyLine` Q_PROPERTY (CONSTANT), `QStringLiteral("Pictures live only in this app")`, in `MemoriesViewModel.cpp`. This is the one bind that says the pictures live only in this app.
- **`client/qml/MemoriesScreen.qml`** — `memoriesLocalOnly` caption anchored under the take row, visible when there are captures and the trash is closed, bound to `Memories.localOnlyLine` (not a literal). A real Add photos `Rectangle` inside the take `Flow`, visible only on an empty library (`screen.showingEmpty`), text `Memories.addPhotosLabel`, tap calls `Capture.importPhotos()`.
- **`app/qml/AppFrame.qml`** — `rememberStill()` sets `pendingStillOpen = Capture.lastStillUrl`; the memories page `Connections` on `Capture.onStillSaved` calls it. Closing the viewfinder now lands on the just-saved picture (reusing step-3's `stillIdByUrl` select) instead of always clearing.
- **`client/tests/qml/tst_memories_screen.qml`** — the two new tests above.
- **`app/tests/qml/tst_shell.qml`** — the landing-target test.
- **`client/tools/word_budget_check.py`** — `Memories.localOnlyLine` registered in `CHROME`.

## Verification run here

`Qt` tests run headless on this machine (`/opt/Qt/6.11.1/gcc_arm64`, build in `_work/build`):

- `tst_qml_client` **82/82** (was 81 after step 3; the two new memories-screen tests pass).
- `tst_qml_app` **76/76** (was 75; the new landing-target test passes).
- C++ unchanged and green where they were green: `tst_memories_view_model` 29/29, `tst_memories_chrome` 12/12, `tst_memories_person_search` 6/6, `tst_review_tray` 17/17, `tst_capture_session` 11/11.
- `client/tools/word_budget_check.py` **PASS at 24** — the new sentence is a bind, so it spends no chrome budget.
- `tst_capture_voice` was not re-run to completion (its full run exceeds the tool timeout); it is untouched by this step.

Two C++ suites fail exactly as they did in step 3, on files this step does not change, so I did not loosen them:
- `tst_memories_review::detailPaintsSelectedSourceOrPoster` — asserts `MemoryDetail.qml` has no Qt Multimedia; step 1 added a video surface there.
- `tst_capture_controller::wireProductionPlantsNoFakeAndMainConstructsGraph` — asserts `QtLocationSource.cpp` contains `lastKnown`, which it does not.

## Deliberately not touched

- FileCaptureIndex sideways behaviour — `b0aa801` kept; no rotation rule edited; the prompt's rule on that file is intact.
- Findings 18 (person search / Enroll off the library) and 19 (voyage stats) — no implement job, left off. `Enroll` stays `visible: false`.
- Proposed-share gallery and "Screening is not ready." — off the grid, not built.
- `captureStill` still encodes `videoSink` and never calls `imageCapture->capture()` — untouched.
- Take verbs (`Take photo` / `Take video` / `Talk`) remain distinct words from the filter nouns (`All` / `Photo` / `Video` / `Voice`) — no label string shared.
- No gallery / camera-roll save; no save-to-gallery control. App-taken photos stay in private `captures/` storage.
- The in-app import sheet is not opened by the empty-library Add photos button — that button calls `Capture.importPhotos()` (system picker). The import sheet opens only when the traveler asks.
- Master untouched; nothing merged; no APK published; the phone app not uninstalled; no other branch pushed.
