# video-detail-open / 02-review

Reviewed: 0452febc "Open the video detail from the tile, not the grid" on origin/fix/video-imagereader-0629 (parent 7e2f9d8d, per 01-fix.md).

## Verdict: none (nothing blocking)

Checked against every blocking condition:

1. **Video tile tap no longer calls `tileVideo.play`.** The inline `Video` (`tileVideo` / `memoriesRowVideo`) is deleted from client/qml/MemoriesScreen.qml; no reference remains anywhere on the branch outside the new test that asserts its absence. The tap's video branch is now `Memories.select(row.id)` (MemoriesScreen.qml:597-598).
2. **Video tap calls `Memories.select(row.id)`.** Confirmed in the delegate tap handler at client/qml/MemoriesScreen.qml:597-598; the still branch uses the same call, so video opens exactly like a photo.
3. **MemoryDetail is still full screen.** Untouched by the commit (diff touches only MemoriesScreen.qml and client/tests/tst_memories_view_model.cpp). app/qml/AppFrame.qml:417-418 hosts it as `MemoryDetail { anchors.fill: parent }` inside the frame.
4. **Trash still requires Confirm before `confirmTrashSelected`.** Untouched: app/qml/components/MemoryDetail.qml:457-472 — `memoryTrashTap` arms the Confirm (visible when `Memories.trashLeaveLine.length > 0`), and only the Confirm click calls `Memories.confirmTrashSelected()`.
5. **No new user-facing sentence.** The only new text is C++ test assertion messages and QML/C++ comments; no strings reach the UI. Word budget unchanged.
6. **QtMediaSource, CaptureSession, main.cpp unchanged.** `git diff 7e2f9d8d..0452febc --stat` lists exactly two files: client/qml/MemoriesScreen.qml (+7/-15 after context) and client/tests/tst_memories_view_model.cpp (+10).
7. **Master not merged or pushed.** No merge commits on the branch beyond the fork point; origin/master tip 3a1f6e30 is an ancestor of the fork base 7e2f9d8d, so the branch is simply ahead of master (normal fork topology, no merge commit). Only the fix branch was pushed (7e2f9d8d..0452febc, fast-forward); master tip is unchanged. No adb use, nothing published.

The test-first evidence in 01-fix.md is consistent with the diff: the added assertions in `memoriesScreenPaintsThumbnailsNotKindWords` (tst_memories_view_model.cpp:1041-1049) fail against the pre-fix QML (video branch played into `tileVideo`) and pass post-fix.

## Nits (non-blocking)

- The new test reads a 120-char window from the start of the video branch: `tapBody.mid(videoBranchAt, 120)` must still contain `Memories.select(row.id)`. It holds at line 597-598 today, but a whitespace or reformat change that inserts >120 chars between `if (row.kind === "video")` and the call would break the test for a cosmetic reason. A wider window, or slicing to the following `else if`, would be more robust.
- The test asserts `!qml.contains("tileVideo.play")` only; since the whole element and its `objectName: "memoriesRowVideo"` are gone, asserting the objectName's absence as well would catch a renamed re-introduction, not just a `play()` call.
- The delegate-local `property bool playing` (MemoriesScreen.qml:469) is now used only by the voice branch. A one-word comment there ("voice-only") would save the next reader the search this review had to do.

FLEET_DONE
