# memories-layout-1002 — 03-fix

Applied the 02-review blockers. Fixed finding 2 in code on
`fix/memories-layout-1002`; finding 1 (the unexecuted Windows UI gate) remains
and cannot be executed on this host — details under "verify-ui.ps1 result line"
below. Read 02-review.md and 01-implement.md; the review's SHIP/DO-NOT-SHIP
input was FIX.

- **Branch:** `fix/memories-layout-1002` (the branch named in 01-implement.md)
- **Base SHA (reviewed):** `a2274b5d5795e9b6eabd935b1849bc6026259a07`
- **New full SHA:** `6ebf4bfa82be9d0c00b4ab00430951c1dd6310f5`
- **Pushed:** `origin/fix/memories-layout-1002`, fast-forward
  `a2274b5d..6ebf4bfa`, no force. Not merged; master untouched; version not
  bumped.
- **Worktree:** fresh `/tmp/opencode/tp-fix-memories-layout-1002`, detached from
  nothing — branch checked out at the reviewed SHA. The stale implement
  worktree at the old path was clean (empty `git status`) before it was
  removed; nothing was discarded. The dirty house tree was not checked out,
  restored, cleaned, or reset; no `git restore`, path checkout, `clean`, or
  `reset --hard` anywhere. No phone was examined. `tools/verify.ps1` was never
  run.

## Finding 2 — fixed: restore is reachable on an empty library

With an empty library and a non-empty trash, the bin was unreachable: the only
can (`memoriesCan`) lived on `row.index === 0` of the grid, zero items create
no day-header rows, so the last deleted memory could never be restored. The
state is real and pinned by the repo's own `tst_memories_review.cpp:38–52`.

The fix follows the review's suggested minimal shape, on the "Nothing
captured." line (`client/qml/MemoriesScreen.qml`):

- The empty line is now an `Item` (`memoriesEmptyLine`) carrying the existing
  `memoriesEmpty` Text bind (byte-equal text/colour/font/alignment properties)
  plus a right-anchored 44×44 `Loader` (`memoriesEmptyCan`) holding the same
  can: same paint body, `Skin.binCanStroke`, same 44px `MouseArea`-bounded tap
  target — never full width — calling `Memories.openTrash()`.
- Gate: `active: screen.showingEmpty && Memories.trashCount > 0 &&
  Memories.capturedCount === 0`. The Loader keeps the can **absent, not merely
  invisible**, whenever the trash is empty or the library has rows — the
  existing "absent from an empty page" pin (`findNamed(item, "memoriesCan") ===
  null`) still passes unmodified against the trash-empty state this harness can
  produce, and the two cans can never coexist: the day-line can requires a row,
  the empty-line can requires `capturedCount === 0`. At most one `memoriesCan`
  instance exists at any moment.
- While the seat is inactive the line keeps the text's height (no 44px dead
  gap); when it is active the line grows to 44px so the can never paints over
  the Add photos row or the Drive offer. The Drive offer still sits under the
  line; the `list.y + list.height ≤ offer.y + 1` pin still passes.
- The day-line can, the take row, the filters, Add photos, and all
  capture/camera/Drive code are untouched. No new sentence: word budget stays
  24.

## Tests first, then green

RED (before the QML change), both failing for the right reason:

- `tst_memories_chrome` 14 passed / **1 failed** — the new
  `theCanIsReachableOnAnEmptyLibraryWithANonEmptyTrash` pin: the empty-line
  can must be Loader-gated, gated on `Memories.trashCount > 0` &&
  `Memories.capturedCount === 0`, right-anchored at the end of the line, a 44px
  target, never `width: parent.width`, stroked `Skin.binCanStroke`, calling
  `Memories.openTrash()`, never painting the word Trash. (A first draft of the
  span check failed on its own span arithmetic — the `Loader` keyword sits
  above the Loader's `objectName` line — fixed in the test before the code
  change; the pin then failed only because the can did not exist.)
- `tst_qml_client` 95 passed / **1 failed** — the new
  `test_empty_line_carries_the_can_seat_for_a_non_empty_trash`: the seat
  exists, is a `Loader`, is inactive while `Memories.trashCount === 0`, is
  44×44, shares the empty text's line, sits at its right edge, and the line
  keeps the text's height while inactive. (The harness singleton has no
  repository seam, so trash-count > 0 is not reachable from QML; the presence
  side is pinned by the chrome pin above, and the VM restore path stays pinned
  by `tst_memories_review.cpp`.)
- The existing `memoriesScreenPaintsTheNewLayout` needed one line to keep its
  meaning under the second can: it now searches for the day-line
  `memoriesCan` from `memoriesDayTitle` onward. Its assertion is unchanged —
  the day-line can still sits between the title and Share with every original
  check. It stayed green in the RED run.

GREEN (after): `tst_qml_client` **96/96** (95 + the seat test),
`tst_memories_chrome` **15/15**, `tst_memories_review`, `tst_semantic_palette`,
`tst_drive_offer`, `tst_memories_view_model`, `tst_skin_controller`,
`tst_skin_category_map` — **8/8 ctest targets, 0 failed**.

## Verification on this host

Linux arm64, Qt 6.11.1 (`-DCMAKE_PREFIX_PATH=/opt/Qt/6.11.1/gcc_arm64`), Ninja,
Debug, offscreen platform.

- Full `ctest`: **141 ran, 134 passed, 7 failed — exactly the baseline set
  01-implement.md recorded at origin/master**: `tst_capture_session`,
  `tst_media_import`, `tst_artwork_pipeline_log`, `tst_qml_today`,
  `tst_android_manifest`, `tst_build_android`, `tst_qml_app` (its 3
  sub-failures are the pre-existing "module TripPlanner.MemoriesUi is not
  installed" host gap). Zero regressions.
- `word_budget_check.py`: `at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)` /
  `PASS word-budget`
- `contrast_check.py`: `PASS contrast`
- `all_qmllint`: exit 0; zero diagnostics naming `MemoriesScreen.qml`.

## verify-ui.ps1 result line

**NOT RUN — no run of tools/verify-ui.ps1 exists after this job either.** It
was invoked once, alone, as the ticket directs: `pwsh tools/verify-ui.ps1` →
`command not found` (exit 127). This Linux arm64 host has no PowerShell of any
kind (`pwsh`, `powershell`, `powershell.exe` all absent), and the gate
hard-requires Windows PowerShell 5.1 + `powershell.exe` child steps, VsDevCmd /
MSVC, OpenCppCoverage, and the `C:\Qt` kit (its steps 0, 1a–1c, 5). None of
these can exist here. `tools/verify.ps1` was not run, per the ticket.

Everything the gate drives that is platform-independent passes on the pushed
tip (full ctest, word budget, contrast, qmllint above), so the gap is
gate-execution, not a known code defect. **Release stays blocked until the
Windows runner executes `tools/verify-ui.ps1` by itself on
`6ebf4bfa82be9d0c00b4ab00430951c1dd6310f5` and it passes.**

## Findings status

1. **BLOCKING — REMAINS.** `verify-ui.ps1` unexecuted (see result line). Not
   fixable in this ticket: the gate is Windows-only and this host has no
   PowerShell, no MSVC, no OpenCppCoverage, no C:\Qt. The Windows runner must
   run it alone on the pushed tip.
2. **BLOCKING — FIXED** at `6ebf4bfa` (see above), tests first, pushed
   fast-forward, no force.
3. Non-blocking (`localOnlyLine` dead surface in the word-budget CHROME list)
   — untouched, as the review filed it; budget verified identical at 24.
4. Non-blocking (fixed-accent palette pattern) — untouched; the new empty-line
   can follows the same intentional pattern (Canvas over the fixed
   `Skin.binCanStroke` row).

## Verdict

Finding 2 is fixed and independently verified; every platform-independent gate
the review ran is green on the new tip, plus the full suite with only the
baseline failures. The one remaining blocker is the Windows UI gate, which no
run of this ticket's host can execute.

DO-NOT-SHIP

FLEET_DONE
