# memories-layout-1002 — 02-review

Reviewed `a2274b5d5795e9b6eabd935b1849bc6026259a07` (named in 01-implement.md) on
`origin/fix/memories-layout-1002`, in a fresh detached worktree
(`/tmp/opencode/tp-review-memories-layout-1002`), against its cut point
`origin/master` `7fe14976573e228f9f2c402fd4dcb49b26ba4a2c`. The house checkout was
not touched. Nothing was merged, published, or pushed. No phone was examined.

## How this was checked

- Read the full diff of the seven changed files and both versions of
  `MemoriesScreen.qml` end to end.
- Re-ran the platform-independent gates on the branch myself:
  `word_budget_check.py` → `at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)` /
  `PASS word-budget`; also re-ran it at the base commit → identical 24/PASS.
  `contrast_check.py` → `PASS contrast`. `all_qmllint` → real exit 0, zero
  diagnostics naming `MemoriesScreen.qml` (the 155 pre-existing app/kit warnings
  are baseline; the branch touches none of those files).
- Independently configured and built with the repo's Qt
  (`-DCMAKE_PREFIX_PATH=/opt/Qt/6.11.1/gcc_arm64`, Ninja, Debug) and ran the eight
  ctest targets 01-implement.md claims green: `tst_qml_client`,
  `tst_memories_chrome`, `tst_memories_review`, `tst_semantic_palette`,
  `tst_drive_offer`, `tst_memories_view_model`, `tst_skin_controller`,
  `tst_skin_category_map` — **8/8 passed, 0 failed** on my build.
- Confirmed the reachability of the empty-library trash state in the ViewModel and
  its pins in `client/tests/tst_memories_review.cpp:38–52` before writing finding 2.

## Contract checklist

1. **Take row — three equal cells, one line; Talk never wraps; recording Talk
   #E69F00 with Stop + timer.** PASS. `takeRow` is a plain `Item`
   (`MemoriesScreen.qml:35`), not a Flow/Row, with `cellWidth = (width − 2·gap)/3`
   (`:45`); the three cells share `y: 0` at `x` 0 / gap / 2·gap, so nothing wraps.
   The QML pin `test_take_row_is_one_line_of_three_equal_cells` holds one-y and
   equal-width (<0.5px). While `Capture.state === "recording"` the Talk cell takes
   `Skin.talkLive` (`:116`), a fixed `#e69f00` row in `kit/SemanticPalette.cpp`;
   the text is still the existing `Memories.stopLabel + " " + M:SS` bind with
   `Capture.voiceElapsedS` (`:125–134`), byte-equivalent to the baseline. At rest it
   is `talkRest` (navy) with `talkRestText` (kraft).
2. **Add photos — one full-width control under the row; ink on kraft, navy
   border, not a navy pill; not per day.** PASS. `addRow` (`:153–184`) anchors
   left/right to the page insets under `takeRow`, transparent fill over the kraft
   ground, `border.color: Skin.navy`, `Skin.ink` text, one tap calling
   `Capture.importPhotos()`. It is a top-level row, not inside the day Repeater;
   `tst_memories_review.cpp` still rejects `memoriesDayAdd`/`importPhotosToDay`.
   The chrome pin counts exactly one `Skin.navy` in the block — the border — so it
   is not a pill.
3. **Filters — four equal columns on their own line; selected navy + kraft;
   unselected full-opacity ink.** PASS. `filterRow` (`:190–309`) is 44px tall with
   `cellWidth = (width − 3·gap)/4`; the four cells share one y with equal widths
   (pinned). Selection is the `memoriesFilter*Fill` navy rectangle plus
   `memoriesFilterOnText` (= `t.kraft`); unselected text is `memoriesFilterOffText`
   (= `t.ink`) with the old 0.45 opacity gone — full-strength ink, `opacity` 1
   pinned. The underline marks are gone; the fill is the selection shape. Kind
   behavior (`setKindFilter`) unchanged.
4. **"Pictures live only in this app" gone; no new chrome sentence; word budget
   passes.** PASS. No `memoriesLocalOnly` anywhere in the page QML; pinned by three
   tests. The Drive block's lines (`noOffPhoneCopyLine`, `driveSpaceLine`) and every
   other string are the baseline ViewModel binds — no new sentence. Word budget
   24/PASS on both base and branch (I ran both).
5. **Day headers one short line; 44px can, stroke #D73027, not the word Trash,
   not a full-width blank hit target.** PASS. Header height is
   `row.isHeader ? 32 : row.tile` (`:452`), the 64px band gone. The can
   (`:477–520`) is a 44×44 `Canvas` stroked `Skin.binCanStroke` (fixed `#d73027`
   palette row), gated to `row.index === 0` while `Memories.trashCount > 0`; its
   `MouseArea` fills only the 44px canvas. The word Trash paints nowhere on the
   page; while the bin is open the toggle row says Back via the existing
   `backLabel` bind and Confirm is untouched. See finding 2 for the empty-library
   consequence of "the can lives on the first day line".
6. **Drive offer under the photos, never covering the last row; Connect full
   width; Not now text; both hide when connected.** PASS. `driveOffer`
   (`:708–783`) sits inside the layout column with no `anchors.bottom` (the chrome
   test proves the block between offer and toast holds no bottom anchor); the
   flickable surrenders `driveOffer.height + spacing` (`:418–421`) and hugs its
   content when short, and the QML pin holds `list.y + list.height ≤ offer.y + 1`,
   so the last row is never covered. Connect is a full-width navy pill
   (`width: parent.width` inside a full-width Row); Not now is a centered `Text`
   (no Rectangle) calling `Memories.notNow()`; both gate on `!Memories.driveConnected`;
   the space line still shows whenever it has text.
7. **Capture behavior, camera code, Drive sign-in unchanged; verify-ui.ps1 run
   alone.** First half PASS — the diff touches no capture/camera/Drive C++ and every
   QML tap handler is byte-equivalent to baseline (photo forces mode then
   `openCamera()`, video likewise, Talk `startVoice/stopVoice`, Add photos
   `importPhotos()`, Connect/Not now call the same VM slots; `tst_qml_client`
   re-verifies the mode-forcing pin). Second half **FAILS — finding 1, blocking**.

## Findings

### Blocking

1. **BLOCKING — `verify-ui.ps1` was not run; the contract requires it run alone.**
   01-implement.md states plainly: "**NOT RUN** — tools/verify-ui.ps1 is a
   Windows-only gate … this job ran on a Linux arm64 host," and asks the Windows
   runner to re-run it by itself on this branch. The contract line "verify-ui.ps1
   was run alone" is therefore unmet, and no run of it exists anywhere yet. I
   cannot run it here either (no PowerShell 5.1/VsDevCmd/MSVC/OpenCppCoverage/C:\Qt
   kit on this host), and I did not try to fake it. Everything the gate drives that
   is platform-independent passes — I rebuilt and re-ran all eight test targets,
   the word budget, contrast, and qmllint above — so this is a gate-execution gap,
   not a known code defect. Release stays blocked until the Windows runner executes
   `tools/verify-ui.ps1` by itself on `a2274b5` and it passes.

2. **BLOCKING — with an empty library and a non-empty trash, the bin is
   unreachable: the last deleted memory can never be restored.** The state is
   reachable and pinned by the repo's own test (`tst_memories_review.cpp:38–52`):
   take one item, `confirmTrashSelected()` → `count() == 0`, `trashCount() == 1`,
   then `openTrash()` → `restoreSelected()`. At baseline that worked on-screen: the
   toggle row showed whenever `Memories.trashLabel.length > 0` (i.e. trash
   non-empty) and carried the can. On this branch `Memories.openTrash()` has
   exactly one caller — the can (`MemoriesScreen.qml:518`), which exists only on
   `row.index === 0` of the grid — and with zero items there are no day-header
   rows, so no can is ever created. The toggle row now shows only while the bin is
   open and its tap only calls `Memories.closeTrash()`. Result: trash your last
   memory and Restore is gone until some later capture or import happens to create
   a day line; otherwise the record simply ages out to a tombstone
   (`refreshPurgesExpired`). The new tests deliberately pin the can "absent from an
   empty page," so this is a design consequence the ticket must decide on, not a
   slip to silently accept. Suggested minimal fix that honors every contract line:
   when `Memories.trashCount > 0 && Memories.capturedCount === 0`, draw the same
   44px `memoriesCan` (same stroke, same 44px target, never full-width) at the end
   of the "Nothing captured." line; keep it absent when the trash is empty.

### Non-blocking

3. `MemoriesViewModel::localOnlyLine` (CONSTANT property) is now painted nowhere
   yet remains registered in `word_budget_check.py`'s CHROME list. Harmless — the
   budget is identical (24) at base and branch, verified by running both — but it
   is dead surface until a later ticket drops or reuses the bind.

4. The two new fixed accents (#E69F00, #D73027) are skin-independent palette rows,
   which conveniently means the two `Canvas`-drawn controls (the can, and the
   baseline play mark) cannot go stale on a Ctrl+T skin change; all skin-routed new
   colours sit on reactive `Rectangle`/`Text` bindings backed by `NOTIFY
   skinChanged` properties. No action needed; recorded so the pattern stays
   intentional.

## Verdict

Everything the contract describes is correctly implemented and now independently
verified on this host — the layout, the colours, the removals, the pins, and the
untouched capture/camera/Drive code all check out. What blocks release is the
unexecuted Windows UI gate (finding 1) and the reachable restore dead end the new
geometry introduces (finding 2).

FIX
