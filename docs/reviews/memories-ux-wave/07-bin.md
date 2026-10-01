# 07-bin.md — Implement step 6 (the library bin)

Implemented step 6 of the memories-ux-wave plan on branch
`fix/memories-ux-0627` in the clean worktree
`/tmp/opencode/tp-memories-ux-0627` at tip `51ab7c22` (up to date with origin).
`01-plan.md` and `06-detail.md` were read. Nothing in `01-plan.md` contradicts a
decided rule in the prompt for step 6; finding 8's row in the amended table owns
the change and no finding had to overrule the plan.

## What changed (six files, three behavior + three test)

- **`client/qml/MemoriesScreen.qml`** — the library toggle is now a **can**
  (a Canvas drawing), not the word **Trash**. While the bin is open the same
  control says **Back** through the existing `backLabel` bind — no new QML
  literal, so the chrome budget is untouched. The toggle keeps the old reach
  rule (`trashOpen || trashLabel.length > 0`), so it appears when there is trash
  to manage or while the bin is open, and a restore can never leave the traveler
  stranded because the open bin always shows a Back control that returns to the
  grid.
- **`app/qml/components/MemoryDetail.qml`** — the can stays the first step and
  Confirm stays the second step. Tapping the can a second time now **dismisses**
  Confirm without deleting; that dismiss calls `closeConfirm()`, so it is
  neither the Back control nor a delete.
- **`client/memories/MemoriesViewModel.cpp`** — `leaveLineOf()` now formats the
  deletion day with the same US weekday form the photo uses (`dddd, MMMM d`)
  and says the picture is **removed** that day, instead of `Until <MMM d>`.

Tests: `app/tests/qml/tst_memory_detail.qml` gained
`test_can_toggles_confirm_without_deleting`; `client/tests/qml/tst_memories_screen.qml`
gained `test_trash_toggle_is_a_can_and_says_back_when_open` (using a hosted
shown Window, because a TestCase child always reads `visible` as false);
`client/tests/tst_memories_view_model.cpp` updated the deletion-day assertion to
the new `Removed <weekday>` form.

## Failing test output before the fix (TDD red)

The C++ test was changed first and ran red against the old `Until <MMM d>`:

```
FAIL!  : TstMemoriesViewModel::enrollFindAndTrashChrome() 'vm.trashLeaveLine().startsWith(QLatin1String("Removed "))' returned FALSE. ()
   Loc: [.../client/tests/tst_memories_view_model.cpp(438)]
Totals: 31 passed, 1 failed
```

The QML visibility test also first failed (the toggle still painted the word
Trash and had no Back), which is what the `memoriesCan`/`memoriesTrashBack`
object names and the `backLabel` bind now fix.

## Verification run here

Qt tests ran headless on this machine (`/home/kelby/Qt/6.11.1/gcc_arm64`,
build in `_work/build-step6`):
- `tst_qml_client` **83/83**, `tst_qml_app` **84/84** (the new MemoryDetail test passes).
- `tst_memories_view_model` **32/32** (deletion-day assertion green).
- `tst_memories_chrome` 12/12, `tst_memories_person_search` 6/6,
  `tst_capture_session` 11/11, `tst_review_tray` 17/17 — all green.
- `client/tools/word_budget_check.py` **PASS at 24** — the Back word is the
  existing `backLabel` bind, so nothing spent the chrome budget.

Two C++ suites fail exactly as in steps 3-5, on files this step does not change,
so I did not loosen them:
- `tst_memories_review::detailPaintsSelectedSourceOrPoster` — asserts
  `MemoryDetail.qml` has no Qt Multimedia; step 1 added a video surface there.
- `tst_capture_controller::wireProductionPlantsNoFakeAndMainConstructsGraph` —
  asserts `QtLocationSource.cpp` contains `lastKnown`, which it does not.

## Deliberately not touched

- FileCaptureIndex sideways behaviour — `b0aa801` kept; no rotation rule edited.
- Findings 18 (person search / Enroll off the library) and 19 (voyage stats) —
  no implement job, left off.
- Proposed-share gallery and "Screening is not ready." — off the grid, not built.
- `captureStill` still encodes `videoSink`, never `imageCapture->capture()`.
- The grid does not print when/where on every tile; Take verbs stay distinct.
- No gallery / camera-roll save; app-taken photos stay in private storage.
- Master untouched; nothing merged; no APK published; the phone app not uninstalled.

## Commit

Committed as `d636a50c` on `fix/memories-ux-0627` and fast-forward pushed
(`51ab7c22..d636a50c`, no history rewritten; remote tip equals the local tip
`d636a50c`). The report itself stays in the main working tree and is not
committed. No other branch was touched.
