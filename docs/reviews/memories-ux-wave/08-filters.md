# 08 - Filters (step 7)

Step 7 on `fix/memories-ux-0627` applies finding 9 to the Memories filter row:
bind the filter row to `libraryLabel`, give the selected filter a shape instead
of faded ink only, stop the chip tap areas overlapping, and change the two tests
that banned the `libraryLabel` bind (the plan-step exception to the no-loosening
rule). The camera `Photo`/`Video` mode strip is deliberately left in place
(see below).

## What changed

- `client/qml/MemoriesScreen.qml` — the first filter chip now paints
  `Memories.libraryLabel` ("Library") instead of `Memories.allLabel` ("All");
  each chip gained an `objectName`ed underline `Rectangle` shown only for the
  active kind; every chip `MouseArea` dropped its `anchors.margins: -14`, so the
  tap areas no longer overlap the 12 px spacing. No QML literal was added; the
  word was already a bind in `client/tools/word_budget_check.py` (count stays
  24).
- `client/tests/tst_memories_review.cpp` and
  `client/tests/tst_memories_view_model.cpp` — the "filter row is not a second
  title" ban now requires `Memories.libraryLabel` (the plan-step exception).
- `client/tests/qml/tst_memories_screen.qml` — new tests pin the first chip
  binds `libraryLabel`, the take verbs stay distinct, the underline marks exist,
  and the tap areas don't overlap.

## TDD

The QML change made both banned-pin tests red first (confirmed:
`!qml.contains("Memories.libraryLabel")` returned FALSE on
`tst_memories_view_model` and `tst_memories_review`). Then the two pins were
updated to require the bind and went green; the new QML tests pass.

Verified here: `tst_qml_client` 85/85, `tst_memories_view_model` 32/32,
`tst_memories_review` 9/10 (only the decision-point K17 pin red),
`tst_memories_chrome` 12/12, `tst_qml_app` 84/84, word budget 24.

## Deliberately not done

- The camera `Photo`/`Video` mode strip in `CameraView.qml` is not removed. That
  tail of finding 9 is pinned by `tst_capture_video::cameraViewExistsAndPinsHoldToVideo`
  (`qml.contains("Photo")/("Video")`), a capture test the review's decision-point
  #2 covers and the decided no-loosening rule forbids editing. Left for the
  orchestrator's ruling.
- No rotation, no FileCaptureIndex sideways change, no screening sentence, no
  enroll/person-search/voyage card.

## Commit

One commit on `fix/memories-ux-0627`, fast-forward pushed (no force).
