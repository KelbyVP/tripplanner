# memories-r3-integrate — 18-integrate

Job: merge `fix/memories-sideways-0626` into `fix/memories-ux-0627`, then declare
`pixels_upright`, `hold_baked`, and `hold_degrees` on `CaptureSchema::mediaSchema()`
so the import validator accepts the rows `recordToJson` already writes. No master
merge, no force push, no APK.

## Predecessor result

**`17-tray.md` is present** and was read: it recorded new tip
`fb713cdd9aceb0b5bdae60bf91c6d267269c5780` (tray rows are the picture, a US weekday,
and Back; Today camera photo-only), on top of the pins tip `26a36486`, which is
exactly what this job continued from. Door result path
(`/home/kelby/projects/TripPlanner/docs/reviews/memories-ux-wave/18-integrate.md`) is
visible from this seat; this same file is written there and in the worktree (not
committed, per the wave convention set in `01-plan.md`).

## Merge (pushed)

Origin was fetched before editing; the origin tips matched the filing record
(`fix/memories-ux-0627` at `fb713cdd`, `fix/memories-sideways-0626` still at the
required `0f1f873a`), so **the required sideways commit itself was merged**, not a
moved tip.

- **Merge commit: `320af8202273df0fcab98561c496ced8b790b64f`** — "Merge
  fix/memories-sideways-0626 into fix/memories-ux-0627", parents `fb713cdd` (r3 UX:
  pins + tray) and `0f1f873a2781b26b3df1f47d83ff877eebeb62de` (sideways:
  hold_degrees). Clean merge, no conflicts; both the UX work and `hold_degrees` are
  kept.
- Fast-forward pushed to `origin/fix/memories-ux-0627` (`fb713cdd..320af820`); no
  force. `git merge-base --is-ancestor 0f1f873a HEAD` confirms the required commit
  is an ancestor of the pushed tip.

## Schema change (failing import test first)

The merged `CaptureIndex.cpp` `recordToJson` inserts `pixels_upright`, `hold_baked`
(CaptureIndex.cpp:147-148, pre-existing on the UX branch) and `hold_degrees`
(sideways, CaptureIndex.cpp:149) unconditionally, but `CaptureSchema::mediaSchema()`
declared none of them, and `CaptureIndexImport` refuses undeclared keys — so every
row the real index wrote was refused. This was the pre-existing
`tst_capture_index_import` ctest failure the earlier reports carried, now also
carrying the sideways fields.

**Red, before the edit** (full offscreen run at the merge, before touching
`CaptureSchema.cpp`): 16 passed, **5 failed** — the five tests from the job brief,
each failing because the ledger rows carry undeclared fields:

1. `aLedgerWrittenByTheRealIndexImportsGreen` — failure message names all three:
   "capture_media.hold_baked is not declared by the schema;
   capture_media.hold_degrees is not declared by the schema;
   capture_media.pixels_upright is not declared by the schema"
2. `everyMediaKeyTheLedgerWroteReachesTheStore`
3. `anAnchorRowAndAnObservationRowBothImport`
4. `importingTwiceLeavesOneRowPerId`
5. `aNullCoordsRowImportsBecauseTheLedgerWritesNullForNoFix`

**Fix:** the three fields appended to `mediaSchema()` in
`client/store/CaptureSchema.cpp` (1 file, +3): `flag("pixels_upright")`,
`flag("hold_baked")`, `whole("hold_degrees")` — all required, matching the writer:
`recordToJson` inserts each unconditionally (old rows read back as `false`/0), which
is exactly the file's own "required means the ledger writes the key unconditionally"
contract.

**Green, after:** `tst_capture_index_import` — **21 passed, 0 failed** (the 5 red
tests above all pass).

- New schema commit: **`29e19a57d7ea5b39c2415d3939689d98b1638285`**
  ("memories-ux: declare pixels_upright, hold_baked, hold_degrees on the media
  schema"), fast-forward pushed (`320af820..29e19a57`); no force.
- No historical tall file was rotated and no tall JPEG was turned: the diff touches
  only `CaptureSchema.cpp`. `hold_degrees` stays the capture-time display hold for
  new takes only; `uprightPortraitIsNotTurned` and the rest of `tst_capture_index`
  stay green.

## Tests run (Qt 6.11.1 / gcc_arm64, offscreen, Ninja)

- Red, before the schema edit: `tst_capture_index_import` 16 passed / 5 failed
  (listed above).
- Green, after (`29e19a57`):
  - `tst_capture_index_import` — **21 passed, 0 failed**
  - Full `ctest` — **131 passed, 5 failed of 136**. The 5 are exactly the
    pre-existing failures `16-pins.md`/`17-tray.md` already attributed
    (`tst_capture_controller`, `tst_artwork_pipeline_log`, `tst_qml_today`,
    `tst_android_manifest`, and
    `tst_leave_by_view_model::anInactiveDemoKeepsTheStaleLadderCalm`, measured
    pre-existing at base `26a36486` by the tray job). `tst_capture_index_import`
    left that list, all untouched by this diff.
  - The memories/capture suites at the merged tip: `tst_capture_index`,
    `tst_capture_session`, `tst_capture_video`, `tst_review_tray`,
    `tst_memories_review`, `tst_memories_view_model`, `tst_memories_chrome`,
    `tst_memories_person_search` — **all green** (9/9 in the filtered run).
  - `client/tools/word_budget_check.py` — PASS at 24 ("at-rest chrome words: 24
    (qml 19 + nav 5 + stub 0)").

## Worktree note

`git worktree add` for the branch would have failed: `fix/memories-ux-0627` is still
checked out at `/tmp/opencode/tp-memories-ux-0627` — the clean r2 leftover both
`16-pins.md` and `17-tray.md` already reported. It was left untouched. This job
worked in a new detached worktree
`/home/kelby/projects/TripPlanner/_work/wt-memories-r3-integrate` from
`origin/fix/memories-ux-0627` and pushed `HEAD:fix/memories-ux-0627`, which cannot
collide with that checkout. The main checkout
(`/home/kelby/projects/TripPlanner`, on `docs/awt-memories-capture-v2-amend-r1`) and
the branch `docs/awt-memories-capture-v2-amend-r1` were not touched; the r3-tray
worktree `_work/wt-memories-ux-r3-tray` was not touched.

## Pushed state

`origin/fix/memories-ux-0627` is now at `29e19a57d7ea5b39c2415d3939689d98b1638285`:
`019f572f` (filters) → `26a36486` (pins) → `fb713cdd` (tray) → `320af820` (merge of
sideways `0f1f873a`) → `29e19a57` (media schema declares the three sideways
fields). No master merge, no publish (reserved for the wave's publish job), no Door
jobs filed, no memories-camera-release refile, the import sheet stays closed, and
the amend-r1 branch was not touched.
