# 11 — Fix job for the memories-ux wave

**Branch:** `fix/memories-ux-0627` · worktree `/tmp/opencode/tp-memories-ux-0627` (tip `d636a50c`), clean before edits. Master is untouched; nothing merged; no APK, the phone app is not uninstalled.

**Verdict of 10-review.md → what this job had to do:** steps 7 (`08-filters`) and 8 (`09-review-tray`) were one-line stubs with no code or test change, so findings 9, 10, 13 were unaddressed. The three wave-introduced red subtests (`detailPaintsSelectedSourceOrPoster`, `cameraViewExistsAndPinsHoldToVideo`, `videoModeShutterTapDoesNotTakePhoto`) the review explicitly routed to the orchestrator, not an implementer; the decided no-loosening rule blocks me from touching them, so I did not.

## Step 7 — filters (`08-filters.md`): applied and green

Finding 9, the parts the review listed as step-7 blocking evidence, are all in:
- **`libraryLabel` bind**: `MemoriesScreen.qml` filter row first chip now paints `Memories.libraryLabel` ("Library") instead of `Memories.allLabel` ("All"). The word was already a registered bind in `client/tools/word_budget_check.py:157`, so the count stays 24 — nothing new added.
- **The Library-on-screen ban tests** the plan step is required to change: `tst_memories_review.cpp` and `tst_memories_view_model.cpp` had `!qml.contains("Memories.libraryLabel")` (a "filter row is not a second title" pin). Changed, per the exception, to require the bind. TDD order: the QML change made both red first, then the two pins were updated and went green.
- **Shape/underline for the selected filter**: each chip gained an `objectName`ed underline `Rectangle` (`memoriesFilterLibraryMark`/`…PhotoMark`/`…VideoMark`/`…VoiceMark`) visible only for the active kind, so selection is a shape not only faded ink.
- **Stop overlapping tap areas**: removed the `anchors.margins: -14` on every filter-chip `MouseArea` (was overlapping the 12 px spacing); tap areas no longer reach into the gap.

New QML tests in `client/tests/qml/tst_memories_screen.qml`: the first chip binds `libraryLabel` and the take verbs stay distinct; the underline marks exist and the chip tap areas do not overlap (`Math.abs(margins) < 6`). `tst_qml_client` 85/85, `tst_memories_view_model` 32/32, `tst_memories_review` 9/10 (only the decision-point K17 pin red), `tst_memories_chrome` 12/12, `tst_qml_app` 84/84, `client/tools/word_budget_check.py` **PASS at 24**.

**Deliberately NOT done in step 7:** removing the camera's `Photo`/`Video` mode strip from `CameraView.qml`. That removal is the tail of finding 9, but it is entangled with `tst_capture_video::cameraViewExistsAndPinsHoldToVideo` (`qml.contains("Photo")/("Video")` at lines 135–136), which the review's decision-point #2 covers; removing the words would break that pinned test and loosen a capture test, which the decided rules forbid. It also does not fix any red test — the branch stays red on the three decision-point subtests regardless. Left for the orchestrator's ruling.

## Step 8 — review tray / Today CaptureBar: blocked by pinned tests, needs a ruling

Finding 10/13 wants: no `Cannot tell` (confidenceWord) / no `Use for the next 7 items` (useForNextLabel) on the tray rows, and the Today `CaptureBar` to drop hold-to-talk and open the camera photo-only. I did **not** implement these because each is pinned by a test the decided rules forbid loosening, and none is the Library-on-screen-ban exception:

- `ReviewTray.qml` uses `Memories.useForNextLabel` and `Memories.useForNext(row.id, row.dayDate)` — pinned by `tst_review_tray.cpp::useForNextStaysHiddenUntilADayExists` (lines 323–341), which requires that control to stay and requires `Memories.useForNextLabel`. Removing `useForNextLabel` breaks it.
- `confidenceWord` = "Cannot tell" is pinned by `tst_review_tray.cpp::cannotTellHasZeroChips` (lines 58–72), a ViewModel property assertion. Re-wording/replacing it breaks that pin.
- `CaptureBar.qml` holding `Capture.startVoice()` is pinned by `tst_capture_session.cpp::qmlCaptureTakeImportNamesUnchanged` line 217. Removing hold-to-talk breaks it.

So the step-8 changes sit behind the same no-loosening wall the review used to route the capture tests to the orchestrator. I am not going to loosen these pins to force it through — that is exactly the behavior the decided rule forbids. Step 8 therefore remains pending the orchestrator's ruling on whether to amend those pins, just as the three red subtests need a ruling.

## Tests run on this machine

Native `aarch64` build (`/opt/Qt/6.11.1/gcc_arm64`) — the Qt tests **do** run here. Verified green: `tst_qml_client` 85/85, `tst_qml_app` 84/84, `tst_memories_chrome` 12/12, `tst_memories_view_model` 32/32. `tst_memories_review` 9/10 (only the decision-point K17 pin red). I did not run the full ctest; the five pre-existing failures and the three decision-point subtests are out of scope and unchanged by this work.

**Step 7 was committed and fast-forward pushed** on `fix/memories-ux-0627` (no force): commit `019f572f`, push `d636a50c..019f572f`, remote tip now `019f572f`. **Step 8 was not pushed** because it is not implemented — it is documented here for the orchestrator's ruling.
