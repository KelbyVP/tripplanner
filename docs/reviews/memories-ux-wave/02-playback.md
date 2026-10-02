# Memories UX wave — Implement step 1 (02-playback.md)

Working on `fix/memories-ux-0627` (tip `5d84886a` after the plan job). Step 1 makes a
memory play back from the tile and from the detail: video plays its stored video (not in a
photo widget; the tile shows the poster with a play mark), and voice plays the transcript
`CaptureSession` already stored. The day title and Add photos become real tap targets. No
QML literal is added and no captioning model is used. Work is done in a fresh worktree
because the main tree carries unrelated changes on another branch. A clean worktree at
`/tmp/opencode/tp-memories-ux-0627` already sat on `fix/memories-ux-0627` at `5d84886a`,
so that is where the work happens. Build configured (Ninja, Qt 6.11.1) and the baseline
tests run green: `tst_memories_view_model` (25 passed) plus the two QML suites
`tst_qml_client` and `tst_qml_app` (72 each), which include `tst_memories_screen.qml` and
`tst_memory_detail.qml`. Step 1 owns findings 1 and 16 in the wave plan: playback of
video and voice on tile and detail, stored voice transcript, a play mark on a video tile,
real tap targets on the day title and Add photos, and no share sentence in the header.

TDD is green at the model layer first: I added `MemoryRowView.fileUrl` / `transcript`, the
`fileUrl` / `transcript` roles, `Memories.selectedSource` now carries the playable media URL
for video and voice (not just photo), and a new `selectedTranscript` bind. Two new tests in
`tst_memories_view_model.cpp` (`rowsCarryFileUrlAndTranscript`,
`selectionCarriesPlayableFileAndStoredTranscript`) failed first — the first as a missing
member, the second as a missing role — and now pass with the ViewModel change. `tst_memories_view_model`
is 27/27. Next: the tile and the detail QML surfaces.

The QML surfaces now implement playback. In `MemoriesScreen.qml` the tile delegate binds
the `fileUrl` / `transcript` roles, a video tile shows its poster with a play-mark triangle
and plays inline in a `Video` surface (never in the photo `Image`), and a voice tile shows
the stored transcript and plays its audio. The day-title `Text` is now a real tap target via
a new `Memories.openDay(dayDate)` that opens the day's first displayed picture; Add photos
already had its target. In `MemoryDetail.qml` the photo widget never loads a video file:
video plays in its own host (the poster is what the still shows), voice shows the stored
transcript (`Memories.selectedTranscript`) in the meta column, and the video tap toggles
play. A new QML-visible `Memories.selectedTranscript` bind was registered as content in
`client/tools/word_budget_check.py`; the budget holds at 24. The tile and detail use
`QtMultimedia`, so `client/CMakeLists.txt` added `QtMultimedia` to the `TripPlannerMemories`
QML module dependencies (the app module already links it). No QML literal was added and no
captioning model is used. `tst_memories_view_model` is 28/28; `tst_qml_client` is 72/72;
`tst_qml_app` is 74/74. The only machine notes are pre-existing camera/audio-capability
warnings (pipewire/va-drm unavailable in this sandbox); the Qt test suites all pass here.

## Failing test output before the fix

TDD: the new tests failed first. `tst_memories_view_model` initially failed to compile
because the model had no `selectedTranscript` member, then failed the runtime role checks;
the tile tap now branches by kind, so the older `memoriesScreenPaintsThumbnailsNotKindWords`
assertion was re-scoped to the wider tap handler (the photo tap still calls
`Memories.select(row.id)`). Representative failing output:

```
tst_memories_view_model.cpp: In member function
  'TstMemoriesViewModel::selectionCarriesPlayableFileAndStoredTranscript()':
  error: 'class MemoriesViewModel' has no member named 'selectedTranscript'
FAIL!  TstMemoriesViewModel::selectionCarriesPlayableFileAndStoredTranscript()
       Compared values are not the same (durationLine)
FAIL!  TstMemoriesViewModel::memoriesScreenPaintsThumbnailsNotKindWords()
       tapping the thumbnail must open that photo
FAIL!  tp_qml::MemoryDetail::test_video_detail_has_its_own_play_surface_and_mark()
       Compared values are not the same  (Loc tst_memory_detail.qml:195)
```
The `detailPlaying` scoping error seen mid-implementation was fixed by referencing the
property through the host id; it is resolved, not worked around.

## Deliberately not touched

- FileCaptureIndex sideways work (b0aa801 behavior kept: only a wide unmarked JPEG is
  rewritten, portraits are not turned).
- Findings 18 (person search / Enroll off the library) and 19 (voyage stats) — no implement
  job, left off.
- Proposed-share gallery and the "Screening is not ready." sentence (finding 17) — off the
  grid, not built, no sentence added.
- Share remains fail-closed via `shareDayEnabled`; no share sentence in the day header.
- `captureStill` keeps encoding `videoSink`; it never calls `imageCapture->capture()`.
- No captioning model and no QML literal; every new string is a `MemoriesViewModel` bind.
- The `findPerson` row builder (person search) was left as-is.
- Master is untouched; nothing was merged, and no APK is published.

## Commit

`cd2d989b` on `fix/memories-ux-0627` (8 files, +369/−15), fast-forward pushed to
`origin/fix/memories-ux-0627` (`5d84886a..cd2d989b`, no force). This report
(`02-playback.md`) lives in the main tree and is not committed, matching `01-plan.md`.
