# 06-detail.md — Implement step 5 (full-screen open picture)

Implemented step 5 of the memories-ux-wave plan on branch
`fix/memories-ux-0627`, in the clean worktree
`/tmp/opencode/tp-memories-ux-0627` at tip `2830a646` (up to date with origin).
The main working tree is dirty with unrelated work, so the branch worktree is
the right place. Steps 1-4 are done; this job is step 5 (the full-screen open
picture). `01-plan.md` and `05-land.md` were read. Nothing in `01-plan.md`
contradicts a decided rule in the prompt for step 5, so no finding had to
overrule the plan.

Committed as `51ab7c22` on `fix/memories-ux-0627` and fast-forward pushed
(`2830a646..51ab7c22`, no history rewritten; remote tip equals the local tip).
The report itself stays in the main working tree and is not committed.

## What changed

Six files, four behavior + one test + one gate:

- **`client/memories/MemoriesViewModel.h` / `.cpp`** — new CONSTANT binds
  `nextLabel` ("Next"), `previousLabel` ("Previous"), `doneLabel` ("Done"),
  and `placeUnknownLine` ("Place unknown"). `whereLine()` became a member and
  now returns the place name, else the port day the picture is filed under
  (`dayDate` as `dddd, MMMM d`), else `placeUnknownLine()` — it never prints
  coordinates. `neighborSource()` returns the poster for a video neighbor so a
  swipe never decodes a video file through the photo widget. `setSelectedCaption()`
  no longer calls `rebuild()`, so typing a label does not rebuild the library
  model under the open picture; it only re-paints the selection.
- **`app/qml/components/MemoryDetail.qml`** — the open picture is full screen:
  the still frame `anchors.fill` parent. When/where/label sit on a scrim (a
  translucent `Skin.ink` scrim floats behind the floating top bar and the
  bottom meta), not bands that shrink the photo. A `memoryTapCatcher` MouseArea
  covers the screen to catch every tap and nothing under the page runs; a tap
  never dismisses. Back and Reset stay; Reset only while zoomed. The still
  recenters (x/y = 0) when the pinch returns to normal size, hiding Reset. Next
  and Previous are binds in the meta. The caption field auto-grows with a Done
  control that dismisses the keyboard and leaves the picture up. A `Keys` back
  handler makes the system back key do the same as Back (`clearSelection`).
  Video and voice still play from the detail; a video is shown by its poster.
- **`client/tests/tst_memories_view_model.cpp`** — updated the two tests that
  pinned coordinates to the new expectation (the port day heading), added
  `placeWithNoNameAndNoDayIsUnknown`, `neighborOfVideoIsItsPosterNotTheFile`,
  and `editingCaptionDoesNotRebuildTheList`.
- **`app/tests/qml/tst_memory_detail.qml`** — added tests for full-screen/scrim,
  the tap catcher, pinch-return centering + Reset hiding, next/previous binds,
  caption growth, Done dismissing the keyboard, and system-back clearing.
- **`client/tools/word_budget_check.py`** — registered `nextLabel`,
  `previousLabel`, `doneLabel` in CHROME and `placeUnknownLine` in CONTENT.

## Failing test output before the fix (TDD red)

The new QML tests were written first and run against the pre-step-5 detail;
before the restructure the failures were:

```
FAIL!  tp_qml::MemoryDetail::test_done_dismisses_the_keyboard_and_keeps_the_picture()  'verify()' returned FALSE
FAIL!  tp_qml::MemoryDetail::test_next_and_previous_are_binds()  'verify()' returned FALSE
FAIL!  tp_qml::MemoryDetail::test_open_picture_is_full_screen_with_a_scrim()  Compared values are not the same
FAIL!  tp_qml::MemoryDetail::test_pinch_return_centers_and_hides_reset()  Compared values are not the same
FAIL!  tp_qml::MemoryDetail::test_system_back_clears_selection()  Compared values are not the same
FAIL!  tp_qml::MemoryDetail::test_tap_catcher_swallows_and_does_not_dismiss()  'verify()' returned FALSE
```

(That was `Totals: 77 passed, 6 failed`.) The two coordinate assertions that
changed (`selectionCarriesWhenAndWhere` and `rowsCarryPosterWhenAndPlace`) were
updated to the new behavior before `whereLine()` was implemented, so they read
the port day, and the two new neighbor/caption C++ tests were added; those went
red until the corresponding change landed.

## Verification run here

Qt tests run headless on this machine (`/opt/Qt/6.11.1/gcc_arm64`, build in
`_work/build`):

- `tst_qml_app` **83/83** (was 76 after step 4; the 7 new MemoryDetail tests pass).
- `tst_qml_client` **82/82** unchanged and green.
- `tst_memories_view_model` **32/32** (was 29; the 3 new C++ tests pass).
- `tst_memories_chrome` 12/12, `tst_memories_person_search` 6/6,
  `tst_review_tray` 17/17, `tst_capture_session` 11/11 — all green.
- `client/tools/word_budget_check.py` **PASS at 24** — every new sentence is a
  bind, so none spends the chrome budget.

Two C++ suites fail exactly as in steps 3-5, on files this step does not change,
so I did not loosen them:
- `tst_memories_review::detailPaintsSelectedSourceOrPoster` — asserts
  `MemoryDetail.qml` has no Qt Multimedia; step 1 added a video surface there.
- `tst_capture_controller::wireProductionPlantsNoFakeAndMainConstructsGraph` —
  asserts `QtLocationSource.cpp` contains `lastKnown`, which it does not.

## Deliberately not touched

- FileCaptureIndex sideways behaviour — `b0aa801` kept; no rotation rule edited;
  a portrait-shaped file is not turned.
- Findings 18 (person search / Enroll off the library) and 19 (voyage stats) —
  no implement job, left off. `Enroll` stays `visible: false`.
- Proposed-share gallery and "Screening is not ready." — off the grid, not built.
- `captureStill` still encodes `videoSink` and never calls
  `imageCapture->capture()` — untouched.
- The grid still does not print when/where on every tile (unchanged; the
  existing `memoriesScreenPaintsThumbnailsNotKindWords` test still enforces it).
- Take verbs remain distinct words from the filter nouns — no shared label.
- No gallery / camera-roll save; app-taken photos stay in private storage.
- Master untouched; nothing merged; no APK published; the phone app not
  uninstalled; no other branch pushed.
