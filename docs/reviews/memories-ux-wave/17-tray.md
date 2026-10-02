# memories-r3-tray — 17-tray

Job: implement Memories step 8 — the review tray rows are the picture, a US weekday,
and Back; no `Cannot tell`, no `Use for the next 7 items`, no `Screening is not
ready.`; Today keeps a camera button only because it opens the same camera in photo
mode; no second hold-to-talk. Branch `fix/memories-ux-0627`, started from the pushed
pins tip `26a364866adbfac5cfe2a67540886f5eb9d14b62` (origin tip at start; fetched
before editing). No master merge, no force push, no APK.

**New tip: `fb713cdd9aceb0b5bdae60bf91c6d267269c5780`** — commit
"memories-ux: tray rows are the picture, a US weekday, and Back; Today camera opens
photo-only, no second hold-to-talk" (5 files, +149/−220), fast-forward pushed to
`origin/fix/memories-ux-0627` (`26a36486..fb713cdd`). This report is not committed,
per the wave convention set in `01-plan.md`.

## Predecessor result

`16-pins.md` is present at the Door result path and on this seat. It recorded the new
tip `26a36486` and the three reconciled red pins, exactly what this job continued
from. Door result path
(`/home/kelby/projects/TripPlanner/docs/reviews/memories-ux-wave/17-tray.md`) is
visible from this seat; this same file is written there and in the worktree.

## Worktree note

`git worktree add` for the branch would have failed: `fix/memories-ux-0627` is still
checked out at `/tmp/opencode/tp-memories-ux-0627` — the clean r2 leftover the pins
job already reported. It was left untouched. This job worked in a new detached
worktree
`/home/kelby/projects/TripPlanner/_work/wt-memories-ux-r3-tray` from
`origin/fix/memories-ux-0627` and pushed `HEAD:fix/memories-ux-0627`, which cannot
collide with that checkout. The branch `docs/awt-memories-capture-v2-amend-r1` and
the main checkout were not touched.

## Tray row contents (the whole change)

`ReviewTray.qml` rows are now, in order, exactly:

1. **The picture** — `Image { objectName: "reviewTrayPicture" }` bound to the row's
   `source` role. The ViewModel fills it from the scan's chip replica
   (`offer.item.thumbnail`, the 64 px JPEG-70 D-19 replica, which the scan already
   loads for non-videos), carried as a `data:image/jpeg;base64` URL so the row needs
   no file on this app's disk. Empty for offers without a replica (voice, some
   videos).
2. **A US weekday** — `text: Memories.dayHeading(row.dayDate)`, the existing
   ViewModel bind (`dddd, MMMM d`, English/United States, same form as the day
   headers and the step-6 removal line). Needs-a-day offers have an empty day and
   paint an empty weekday. No QML-computed date.
3. **Back** — `text: Memories.backLabel` with `Memories.closeTray()`. The kraft
   background tap still closes too.

The tray is **flat**: `MemoriesViewModel::rebuildTray` no longer emits day headers —
one row per offer (group visibility logic unchanged), dated rows sorted newest first,
needs-a-day rows after. Removed from the tray entirely: the confidence word
(`Cannot tell`), the reason line, the day chips/plain-days Repeater, the
`Use for the next 7 items` control, the preselect checkbox, the group extra line, and
the day headers' Approve day / Share this day / `Screening is not ready.` line. Share
still lives on the Memories list day headers (pinned by
`tst_memories_review::memoriesPageRoutesCaptureThroughSingleton`), which is untouched.
The ViewModel keeps `chooseDay`/`useForNext`/`approveDay`/`shareDay` and all model
roles, so every ViewModel-level pin still holds.

**Today `CaptureBar.qml`:** the mic button, its hold-to-talk `MouseArea`
(`startVoice`/`stopVoice`/`lockVoice`), and the level bar are gone — no second voice
gesture; hold-to-talk lives only on the Memories take row. The camera button stays
and now sets `Capture.mode = "photo"` before `Capture.openCamera()`, so Today always
opens the same camera the Memories take verbs open, in photo mode, even after a
Memories video take left the mode on video.

The banner still opens the tray from Today; finding 10's "until each row is the
picture, a weekday, and Back" is now satisfied, so nothing needed unblocking there.
No new words: both new paints are existing registered binds (`Memories.dayHeading`,
`Memories.backLabel`), so the budget gate is untouched.

## Pins updated (failing test first)

Red was measured before any production edit: `tst_review_tray` 11 passed / **7
failed**, `tst_capture_session::qmlCaptureTakeImportNamesUnchanged` **failed** —
each new assertion failing on the old strings, the old controls, the old
header/tile shape, and the second hold-to-talk.

- `tst_review_tray.cpp::useForNextStaysHiddenUntilADayExists` →
  **`useForNextIsOffTheTray`**: the tray must not contain `Memories.useForNextLabel`
  nor call `useForNext(` at all (was: the control must stay, hidden until dated).
- `tst_review_tray.cpp::cannotTellHasZeroChips` keeps the ViewModel honesty half
  (a `Cannot tell` shortlist still yields zero chips) and now also requires the tray
  to paint neither `confidenceWord` nor `reasonLine`.
- `tst_review_tray.cpp::trayPaintsTheGateItIsGiven` keeps the NOTIFY declarations pin
  on the ViewModel header and now requires the tray to paint neither
  `Memories.shareDay(` nor `shareDayBlockedLine` (was: the tray must call shareDay).
- `tst_review_tray.cpp::needsDayHeaderChoosesADay` → **`trayHasNoDayChoiceChrome`**:
  no `chooseDay`, no `approveDay`, no `preselected`, no `dayChips`/`plainDays`, no
  `groupExtraLine`, no `togglePreselect` in the tray (was: chips, checkbox, and
  approve must exist there).
- `tst_review_tray.cpp::needsDayHeaderDoesNotStampNeedsADay` →
  **`trayPaintsNoHeaderTileSplit`**: the tray must not split header and tile rows,
  must not name an offer to stamp a day; the ViewModel half (chooseDay never stamps
  "Needs a day") is unchanged.
- `tst_review_tray.cpp::preselectsSingleton` now expects **one flat row** for one
  dated offer (was: `>= 2`, the header + tile shape).
- New **`trayRowsArePictureWeekdayAndBack`**: pins the named picture control bound to
  `row.source`, the `Memories.dayHeading(row.dayDate)` weekday, and the
  `Memories.backLabel` control calling `Memories.closeTray()`.
- `tst_capture_session.cpp::qmlCaptureTakeImportNamesUnchanged`: the CaptureBar line
  that pinned `Capture.startVoice()` (K16) now requires **no**
  `startVoice`/`stopVoice`/`lockVoice` in CaptureBar (K18: Today must not
  hold-to-talk) and requires `Capture.mode = "photo"` + `Capture.openCamera()` (the
  camera opens photo-only). The MemoriesScreen `startVoice` pin in
  `tst_memories_review` is untouched and green — that one is the take row, not a
  second gesture.

## Tests run (Qt 6.11.1 / gcc_arm64, offscreen, Ninja)

- Red, before the update (at `26a36486` + test edits): `tst_review_tray` 11 passed /
  7 failed; `tst_capture_session` 10 passed / 1 failed, as listed above.
- Green, after (`fb713cdd`):
  - `tst_review_tray` — **18 passed, 0 failed**
  - `tst_capture_session` — **11 passed, 0 failed**
  - `tst_memories_review` — **10 passed, 0 failed**
  - `tst_memories_view_model` — **32 passed, 0 failed**
  - `tst_memories_chrome` — **12 passed, 0 failed**
  - `tst_memories_person_search` — **6 passed, 0 failed**
  - `tst_capture_video` — **33 passed, 0 failed**
  - Full `ctest` — **130 passed, 6 failed of 136**. Five are the failures
    `10-review.md` and `16-pins.md` already attribute as pre-existing
    (`tst_capture_index_import`, `tst_capture_controller`,
    `tst_artwork_pipeline_log`, `tst_qml_today`, `tst_android_manifest`). The sixth,
    `tst_leave_by_view_model::anInactiveDemoKeepsTheStaleLadderCalm` (slack 226 vs 0),
    was measured failing **identically at base `26a36486`** in a scratch detached
    worktree built for the purpose — the pins job never built that suite, so it was
    never in the wave's known list; it is pre-existing on this date (2026-09-28) and
    untouched by this diff. Left alone, out of scope.
  - `client/tools/word_budget_check.py` — PASS at 24
    ("at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)").
  - `all_qmllint` — exit 0 (pre-existing warnings only).

A standalone Qt check confirmed the row picture mechanism before implementation: a
base64 `data:image/jpeg` URL loads `Image.Ready` in Qt 6.11.1 offscreen.

Not done here, per the job: no master merge (Kelby's 2026-09-28 ruling reserves merge
and publish for the publish job), no Door jobs filed, no memories-camera-release
refile, the import sheet stays closed, and the r2 branches and the amend-r1 branch
were not touched.
