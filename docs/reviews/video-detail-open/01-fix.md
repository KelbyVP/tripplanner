# video-detail-open / 01-fix

Branch: fix/video-imagereader-0629 (from origin tip 7e2f9d8d, not master).
Commit: 0452febc "Open the video detail from the tile, not the detail", pushed to origin/fix/video-imagereader-0629 (7e2f9d8d..0452febc, fast-forward).

## Change

- client/qml/MemoriesScreen.qml `memoriesThumbTap`: the video branch now calls `Memories.select(row.id)` so the tap opens MemoryDetail full screen, where the clip plays on `detailVideo` and discards via the can (`memoryTrashTap`) then Confirm (`Memories.confirmTrashSelected`). No new sentence, no new button label, no second discard control. Word budget unchanged.
- Removed the inline tile `Video` (`tileVideo` / `memoriesRowVideo`); nothing else referenced it. `memoriesRowPlayMark` stays. Voice tiles keep their inline `MediaPlayer` play.
- MemoryDetail untouched: Back is `Memories.clearSelection`; the meta bar and top bar (z: 3) sit above the video host, so Back, the can, and Confirm stay tappable.
- app/tests/qml/tst_memory_detail.qml not extended: its harness has no capture index, so it cannot select a video (the file's own comments say so). The source pin below is the test.

## Test first (before the QML edit)

Added to `memoriesScreenPaintsThumbnailsNotKindWords` in client/tests/tst_memories_view_model.cpp: the memoriesThumbTap video branch must call `Memories.select(row.id)`, and the QML must not contain `tileVideo.play`.

Recorded failure run (Qt 6.11.1, ubuntu 24.04, offscreen):

```
FAIL!  : TstMemoriesViewModel::memoriesScreenPaintsThumbnailsNotKindWords() 'tapBody.mid(videoBranchAt, 120).contains("Memories.select(row.id)")' returned FALSE. (tapping a video thumbnail must open that video in the detail)
   Loc: [/tmp/opencode/wt-video-detail-open/client/tests/tst_memories_view_model.cpp(1047)]
Totals: 2 passed, 1 failed, 0 skipped, 0 blacklisted, 1ms
```

## After the fix

```
PASS   : TstMemoriesViewModel::memoriesScreenPaintsThumbnailsNotKindWords()
Totals: 3 passed, 0 failed, 0 skipped, 0 blacklisted, 0ms
```

Full suite and the QML app tests (includes tst_memory_detail.qml cases):

```
tst_memories_view_model: Totals: 32 passed, 0 failed, 0 skipped, 0 blacklisted, 10ms
tst_qml_app:             Totals: 84 passed, 0 failed, 0 skipped, 0 blacklisted, 2966ms
```

Not run: tools/verify.ps1, tools/verify-ui.ps1 (no MSVC on this Linux machine). No adb, no merge, master untouched.

FLEET_DONE
