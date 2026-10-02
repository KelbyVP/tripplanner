# 09 - Review tray (step 8)

Step 8 on `fix/memories-ux-0627` applies finding 10/13: no `Cannot tell`, no
`Use for the next 7 items` on the tray rows, and the Today `CaptureBar` drops
hold-to-talk and opens the camera photo-only.

## Status: NOT implemented — blocked by pinned tests needing an orchestrator ruling

Each required change is pinned by a test the decided no-loosening rule forbids
editing, and none of those pins is the Library-on-screen-ban exception:

- `ReviewTray.qml` uses `Memories.useForNextLabel` /
  `Memories.useForNext(row.id, row.dayDate)` — pinned by
  `tst_review_tray.cpp::useForNextStaysHiddenUntilADayExists` (the control must
  stay). Re-wording the label or removing the control breaks it.
- `confidenceWord` = "Cannot tell" is asserted by
  `tst_review_tray.cpp::cannotTellHasZeroChips`. Replacing that word breaks it.
- `CaptureBar.qml` holding `Capture.startVoice()` is asserted by
  `tst_capture_session.cpp::qmlCaptureTakeImportNamesUnchanged` line 217.
  Removing hold-to-talk breaks it.

This is the same no-loosening wall the review used to route the three capture
subtests to the orchestrator. I am not going to loosen these pins to force the
step through. Step 8 therefore stays pending the orchestrator's ruling on
whether to amend those pins.

## Deliberately not done

Everything in step 8 is withheld pending the ruling; nothing here is loosened,
deleted, or rewritten around a pinned test. No screening sentence was added.

## Tests run here

The branch was not changed by this step, so the suites are as at tip `d636a50c`
(the decision-point red plus five pre-existing failures). No new commits for
step 8.
