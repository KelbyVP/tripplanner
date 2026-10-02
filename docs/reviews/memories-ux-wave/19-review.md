# memories-r3-review — 19-review

Job: code review of `origin/fix/memories-ux-0627` against the r3 criteria. Review
only — no commits, no push, no merge.

**Tip SHA reviewed: `29e19a57d7ea5b39c2415d3939689d98b1638285`**
(`019f572f` filters → `26a36486` pins → `fb713cdd` tray → `320af820` merge of
sideways `0f1f873a` → `29e19a57` media schema).

## Predecessor results

`16-pins.md`, `17-tray.md`, and `18-integrate.md` are all present at the Door result
path (`/home/kelby/projects/TripPlanner/docs/reviews/memories-ux-wave/`) and were read.
None missing. Carried for the record: `14-review.md` is missing from the wave series
(the gap `16-pins.md` already reported; r3 continued from the branch per its prompt,
as does this review). Door result path is visible from this seat; this same file is
written there and in the review worktree.

## Worktree note

`fix/memories-ux-0627` is still checked out at `/tmp/opencode/tp-memories-ux-0627`
(the clean r2 leftover at the filing tip every r3 report has carried). It was left
untouched. This job worked in a new detached worktree
`/home/kelby/projects/TripPlanner/_work/wt-memories-r3-review` at the origin tip,
so no branch-checkout collision. The main checkout, the
`docs/awt-memories-capture-v2-amend-r1` branch, and the other r3 worktrees were not
touched.

## Criteria review — findings

**1. The three subtests require the new behavior; playback, shutter, bin not reverted.**
- `tst_memories_review::detailPaintsSelectedSourceOrPoster` (tst_memories_review.cpp:117)
  now requires the K17-superseded behavior: photo path paints with `Image`, `MediaPlayer`
  banned, the detail hosts its own `detailVideo` surface, and `selectedSource` is only the
  photo-kind fallback inside `memoryStill` with the non-photo leg returning the poster.
  Matches the shipped review; playback `cd2d989b` stands (`detailVideo` present,
  MemoryDetail.qml:168).
- `tst_capture_video::cameraViewExistsAndPinsHoldToVideo` (tst_capture_video.cpp:116) now
  requires `onPressAndHold` absent, `Smooth`/`Standard` absent, and no `"Photo"`/`"Video"`
  mode words; the take verbs, chrome, and network bans are unchanged.
- `tst_capture_video::videoModeShutterTapDoesNotTakePhoto` (tst_capture_video.cpp:150) now
  requires no long-press, an `onClicked` branching on `Capture.mode === "video"` with
  `stopVideo()`/`startVideo()` in the video leg and `Capture.takePhoto()` only after the
  `else`. Shutter `158f0c16` stands — the tap-starts/stops-clip behavior is intact; commit
  `26a36486` only removed the mode strip from CameraView.qml.
- Bin `d636a50c` stands: trash rows and restore (`trashOpen`, `restoreSelected`) remain in
  MemoriesScreen.qml/MemoryDetail.qml and the trash subtests pass.
**No finding.**

**2. Camera Photo and Video mode words are gone.**
CameraView.qml contains no `"Photo"`/`"Video"` strings and no `Capture.mode =`
assignment; only the `VideoOutput` type and the take verbs remain. The Memories
filter nouns and take verbs are untouched. **No finding.**

**3. Tray rows are the picture, a US weekday, and Back.**
ReviewTray.qml (71 lines total) is exactly: `reviewTrayPicture` bound to
`row.source`, `Memories.dayHeading(row.dayDate)` (ViewModel bind,
`QLocale(English, UnitedStates)` / `dddd, MMMM d` — MemoriesViewModel.cpp:663), and
`Memories.backLabel` calling `Memories.closeTray()`. The strings `Cannot tell`,
`Use for the next 7 items`, and `Screening is not ready.` appear nowhere in the tray;
the only repo-wide occurrence is a prose comment in AppFrame.qml:343, not painted.
`useForNext`/`chooseDay`/`approveDay`/`preselect`/`shareDay` chrome is off the tray
(pins `useForNextIsOffTheTray`, `trayHasNoDayChoiceChrome`,
`trayPaintsNoHeaderTileSplit`, `trayPaintsTheGateItIsGiven` updated accordingly).
Today has no second hold-to-talk: CaptureBar.qml has only the camera button — no
mic, no `startVoice`/`stopVoice`/`lockVoice` (pinned by
`tst_capture_session::qmlCaptureTakeImportNamesUnchanged`, which now requires
`Capture.mode = "photo"` + `Capture.openCamera()`). The Today camera button opens
the same camera photo-only. The `MemoriesScreen` `startVoice` pin is the take row,
not a second gesture. Pins no longer require the old strings or
`Capture.startVoice()` on the bar. **No finding.**
- Non-blocking observation: the row picture is empty for offers without a chip
  replica (voice, some videos). That is the documented design (17-tray.md); no
  action requested.

**4. Sideways containment.**
`git merge-base --is-ancestor 0f1f873a 29e19a57` passes — the required sideways
commit is contained. `hold_degrees` is kept for new takes: `captureStill` sets
`take->holdDegrees` (QtMediaSource.cpp:980), the session persists it
(`row.holdDegrees = take.holdDegrees`, CaptureIndex.cpp), the row round-trips
(CaptureIndex.cpp:149, 204), and the schema declares all three fields on
`CaptureSchema::mediaSchema()` — `flag("pixels_upright")`, `flag("hold_baked")`,
`whole("hold_degrees")` (CaptureSchema.cpp:85-87), matching the writer's
unconditional inserts. No historical tall file is rotated and there is no bulk
rotation anywhere in the range: the sideways/integrate diffs touch only the take
path, the ledger row, and the schema; no migration or rewriter exists, and
`tst_capture_index` (88/0, including `uprightPortraitIsNotTurned`) is green.
**No finding.**

**5. captureStill, word budget, binds, camera roll, grid bans, import sheet.**
- `captureStill` (QtMediaSource.cpp:945-984) encodes the `videoSink()` frame
  (`toImage()` → `uprightViewfinderFrame` → `encodeJpeg92`) and its body contains no
  `imageCapture->capture()` (pinned by
  `tst_qt_capture_sources::photoStillUsesViewfinderNotImageCapture`, 24/0). The only
  `imageCapture->capture()` left is in `retryStill()`, the distinct rescue path.
- Word budget: `client/tools/word_budget_check.py` — PASS, at-rest chrome words 24
  (qml 19 + nav 5 + stub 0).
- New sentences are ViewModel binds: the tray's two paints are existing registered
  binds (`Memories.dayHeading`, `Memories.backLabel`); CaptureBar and CameraView add
  no user-facing words.
- App-taken photos stay out of the camera roll: the capture path commits takes only
  into the app's own media store (`CaptureIndex::commitFile` → `mediaAbsolute()`);
  nothing in the app writes MediaStore/DCIM — MediaStore appears only in the
  read-only library scanner.
- The library grid (`memoriesGrid`) is plain tiles over `Memories.items` (poster,
  kindLabel, day); no Enroll, person search, voyage stats, or "Screening is not
  ready." rows on it.
- The import sheet stays closed until asked: it is `visible: Capture.importOpen`
  and `openImport()` is called only from the CaptureScreen button.
**No finding.**

**6. Push hygiene.**
`019f572f` is an ancestor of the reviewed tip — no force-push; every step was a
fast-forward. The branch is not merged to master (`is-ancestor` into
`origin/master` fails), which is expected — the publish job merges. **No finding.**

## Blocking findings

None.

## Non-blocking findings

1. Row pictures are empty for replica-less offers (voice, some videos) — documented
   design, no action requested.
2. `14-review.md` remains missing from the wave series (predecessor-recorded gap;
   nothing in r3 depends on it).
3. The five known pre-existing ctest failures recorded by `17-tray.md`/`18-integrate.md`
   (`tst_capture_controller`, `tst_artwork_pipeline_log`, `tst_qml_today`,
   `tst_android_manifest`, `tst_leave_by_view_model::anInactiveDemoKeepsTheStaleLadderCalm`)
   were out of scope for this review and were not re-measured here; the suites this
   review covers are all green (below).

## Tests run at the reviewed tip (Qt 6.11.1 / gcc_arm64, offscreen, Ninja, fresh build)

- The three named subtests, individually: **3 passed, 0 failed** each.
- `tst_memories_review` 10/0, `tst_capture_video` 33/0, `tst_review_tray` 18/0,
  `tst_capture_session` 11/0, `tst_qt_capture_sources` 24/0,
  `tst_capture_index_import` 21/0, `tst_memories_view_model` 32/0,
  `tst_memories_chrome` 12/0, `tst_capture_index` 88/0 — all green.
- `client/tools/word_budget_check.py` — PASS at 24.

## Verdict

**Review passed. No blocking findings. The branch at `29e19a57` satisfies every r3
criterion and is ready for the publish job to merge.**
