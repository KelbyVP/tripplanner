# memories-layout-1002 — 01-implement

Ticket: Implement the Memories button layout (take row / Add photos / filter
columns / day lines / Drive offer). Client QML and its tests only.

- **Branch:** `fix/memories-layout-1002` (cut from origin/master `7fe14976573e228f9f2c402fd4dcb49b26ba4a2c` in a fresh detached worktree `/tmp/opencode/tp-memories-layout-1002`; the dirty house tree was not checked out, restored, cleaned, or reset)
- **Full SHA:** `a2274b5d5795e9b6eabd935b1849bc6026259a07`
- **Pushed:** `origin/fix/memories-layout-1002`, fast-forward new branch, no force. Not merged; version not bumped.

## What changed

`client/qml/MemoriesScreen.qml` (object names preserved; take/filter/can/Drive
behavior unchanged):

1. Take row is one line of three equal-width cells — Take photo, Take video,
   Talk — explicit `cellWidth = (width − 2·gap)/3` bindings, never sized to
   text, never wrapping. Labels stay `Memories.takePhotoLabel/takeVideoLabel/
   takeVoiceLabel`; clicks stay `photo mode + openCamera`, `video mode +
   openCamera`, `startVoice/stopVoice`. While `Capture.state === "recording"`
   the Talk cell is `Skin.talkLive` (#E69F00) with `Skin.talkLiveText` and its
   text stays the existing Stop bind + M:SS timer; at rest `Skin.talkRest`
   (navy) with `Skin.talkRestText` (kraft).
2. Add photos is the next row: one control, full width of the page inset,
   `Capture.importPhotos()`, ink text on the kraft ground with a navy border —
   not a navy pill, not repeated per day. Label stays `Memories.addPhotosLabel`.
3. Library / Photo / Video / Voice on their own next line, four equal columns,
   44px tall. Selected cell: navy fill + kraft text (`memoriesFilter*Fill`);
   unselected: `Skin.ink` at full opacity. Kind filter behavior unchanged; the
   underline marks are gone (the fill is the selection shape).
4. `memoriesLocalOnly` removed from the page. No new sentence.
5. Day headers are one 32px line (was 64px). The can (`memoriesCan`) is a 44px
   target at the end of the first day line (`row.index === 0`) while
   `Memories.trashCount > 0`, stroked `Skin.binCanStroke` (#D73027); it calls
   `Memories.openTrash()`. The word Trash paints nowhere; the toggle row is the
   Back control while the bin is open; Confirm is unchanged.
6. The Drive offer (`memoriesDriveOffer`) sits in the layout column under the
   photos — under "Nothing captured." on an empty library — with no
   `anchors.bottom`; the list's height gives up the offer's height so its
   bottom clears the block. Connect Google Drive is a full-width navy pill;
   Not now is centered text (not a second pill) still calling
   `Memories.notNow()`. Both controls stay hidden once `Memories.driveConnected`
   is true; the space line still shows when it has text.

Colours: the two fixed accents (#E69F00 live Talk ground, #D73027 can stroke)
are rows in `kit/SemanticPalette.cpp` — the one owner of colour — exposed as
NOTIFY properties on `SkinController` (`talkLive`, `talkRest`, `talkLiveText`,
`talkRestText`, `memoriesFilterOnText`, `memoriesFilterOffText`,
`binCanStroke`). No QML ternary names a raw skin role; no colour is derived in
QML. Contrast held: ink on #E69F00 ≥ 6.3:1 and #D73027 on kraft ≥ 3.16:1
across all five skins.

## Tests first, then green

- RED (before the layout change): `tst_qml_client` 86 passed / **10 failed**
  (the new geometry pins) and `tst_memories_chrome` 13 passed / **1 failed**
  (`memoriesScreenPaintsTheNewLayout`).
- GREEN (after): `tst_qml_client` **95/95**, `tst_memories_chrome` **14/14**,
  `tst_memories_review` **10/10**, `tst_drive_offer` **13/13**,
  `tst_semantic_palette` **16/16** (new `theMemoriesLayoutStatesAreRows` pin),
  `tst_skin_controller`, `tst_memories_view_model`, `tst_skin_category_map` —
  **8/8 ctest targets, 0 failed**.
- New QML geometry pins load the screen and check: the three take cells share
  one y and equal widths (one line, not a Flow), Add photos is below them and
  full page width, the four filters share one y and equal widths (~44px),
  `memoriesLocalOnly` is absent, and the Drive column sits in the layout under
  the empty line — not anchored to the screen bottom. The cells carry explicit
  bindings instead of a positioner, so the geometry holds on a machine with no
  camera (this host and the Windows runners both report `Platform.hasCamera`
  false; the tests pass there).
- Pin updates, none loosened: the take-verb pin now requires the one-line not-a-
  Flow row; the Add-photos pin requires its own full-width row below the take
  row; the underline pin now requires the fill-based selection (marks absent)
  and keeps the tap-area non-overlap; the can/back pin now requires the can to
  live on the first day line (absent from the toggle and absent from an empty
  page); `tst_memories_chrome.cpp` gains `memoriesScreenPaintsTheNewLayout`
  (32px day lines, can 44px/#D73027/openTrash/first-line-only, not-now is text,
  connect full width, offer not bottom-anchored, list clears the offer,
  take-row not a Flow/Row, Add photos bordered not filled);
  `tst_memories_review.cpp`'s stale "library sentence sits under the filter
  row" pin now requires the sentence's removal (the ticket deletes it).

## Verification on this host

Linux arm64, Qt 6.11.1 (the repo's pin), offscreen platform, Ninja, ctest.

- `word_budget_check.py`: `at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)` / `PASS word-budget` (budget unchanged at 24; no new chrome sentences)
- `contrast_check.py`: `PASS contrast`
- `all_qmllint`: exit 0; zero diagnostics for MemoriesScreen.qml
- Full `ctest`: 134 ran; the only failures are pre-existing at origin/master
  and identical with my changes stashed (proven by rebuilding the base):
  `tst_capture_session`, `tst_media_import`, `tst_artwork_pipeline_log`,
  `tst_qml_today`, `tst_android_manifest`, `tst_build_android`,
  `tst_qml_app` (3 failures — the memories document does not load in that
  binary on this host: "module TripPlanner.MemoriesUi is not installed";
  baseline-identical, unrelated to this branch). Zero regressions.

## verify-ui.ps1 result line

**NOT RUN — tools/verify-ui.ps1 is a Windows-only gate (Windows PowerShell 5.1
+ VsDevCmd/MSVC + OpenCppCoverage + C:\Qt kit) and this job ran on a Linux
arm64 host with none of those.** It was not invoked, and tools/verify.ps1 was
not run either (per the ticket they must not share a job). The
platform-independent gate steps were run individually and pass:

- `PASS word-budget` (24/24) and `PASS contrast` (client/tools, as the gate runs them)
- `PASS all_qmllint` (gate step 5b's target, exit 0)
- No-network / one-colour-owner / text-scale / multimedia patterns checked by
  inspection against the changed files: no hits introduced (no Qt.rgba/darker/
  lighter/tint, no raw-role ternary, every font size through Theme.sp, no
  network strings; the QtMultimedia import in MemoriesScreen.qml is baseline
  state — present at origin/master `7fe1497`, byte-unchanged by this branch —
  and is outside this ticket's scope to move).

The Windows runner should re-run `tools/verify-ui.ps1` by itself on this
branch; the QML tests it drives require no camera.

FLEET_DONE
