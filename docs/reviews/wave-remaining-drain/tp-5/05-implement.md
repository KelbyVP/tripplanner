# TP-5 Voyage stats ViewModel wiring (Brief 27 PR1 / draft #72) — implement report

## Verifying already-approved work first (ALREADY-DONE-IS-SUCCESS)

Root cause for this job: the prior finish job left `missing_result` (empty). The work on branch
`tp-5-voyage-stats-vm` was previously reviewed at `docs/reviews/tp-5-review.md` and APPROVED, so the
first step is to re-verify that branch still holds the wiring and tests rather than rewriting working
code. This report records the verification outcome, the confirming commit SHA, and test counts; it
TDD-fixes only concrete gaps versus Brief 27 PR1 / draft #72.

## Result: already-done confirmed, no rewrite, no gaps to TDD-fix

**Confirming commit SHA:** `5ef19a98f31a913a3ee8b88dd4c343b98135290b`
(`"TP-5 wire voyage stats into MemoriesViewModel"`, on branch `tp-5-voyage-stats-vm`, stacked on
`tp-1-viewmodel-phrases` `77dc4aea`). Re-verified in the existing clean worktree
`_work/wt-tp5` at that exact commit — HEAD there is `5ef19a98`, branch
`tp-5-voyage-stats-vm`. No rewrite was performed; the wiring and tests already present were
confirmed still present and passing.

**Test counts (re-run just now, not taken on faith):**
- `ctest -R tst_memories_chrome` → **passed** (the 12 slots: 2 pre-existing + 8 new voyage slots + init/cleanup).
- Full Linux `ctest` → **126/130 passed**. The 4 failures — `tst_artwork_pipeline_log`,
  `tst_qml_today`, `tst_qml_app`, `tst_qml_width_matrix` — are exactly the pre-existing
  environment set already recorded in the approved review (hard-pinned Windows `AppData/Roaming`
  and `D:\` paths plus the uninstalled `TripPlanner.InTown` module); none touch any TP-5 file. No
  regression.
- `client/tools/word_budget_check.py` → **PASS** (24 at-rest chrome words, unchanged).
- `client/tools/contrast_check.py` → **PASS**.

**Gap check vs Brief 27 PR1:** the review recorded no MAJOR findings — only nits (NIT 1 K3's
degenerate 0-port/0-sea clause not enforced, a wording-vs-code mismatch inherited from the brief's
own pseudocode and agreed safe; NIT 2 singular/plural grammar on 1-day/1-port edge trips; NIT 3
locale-grouped distance; NIT 4 tautological distance assertion; NIT 5 duplicated fixture). The
approved verdict explicitly recommends merging as PR 1 and addressing NIT 1/2 in PR 2. None of
these is a Brief 27 PR1 requirement gap requiring a TDD change here, and TP-5 scope forbids the
QML card work (TP-6) and MemoriesScreen embed (TP-7). Therefore **no TDD fix was warranted**;
applying the finished, approved, fully-green wiring as-is satisfies ALREADY-DONE-IS-SUCCESS.

## What was verified (map to the brief's PR Plan)

- **Files** — the four contract files are present and unchanged since approval:
  `client/memories/MemoriesViewModel.h/.cpp`, `app/SessionAttach.cpp`,
  `client/tests/tst_memories_chrome.cpp` (plus the report `docs/reviews/tp-5-voyage-stats-vm.md`).
- **Wiring** — `setTripRepository` (MemoriesViewModel.cpp:218) follows the Today/Leave-by seam:
  disconnect the previous repo's `changed`, connect the new one, recalculate. `pointMemoriesAt`
  (app/SessionAttach.cpp:62) resolves the session repo, falling back to the fixture, and repoints
  to null on session teardown. Lifecycle-safe.
- **Properties** — six content properties (NOTIFY `voyageStatsChanged`) + five CONSTANT label
  getters match the brief verbatim.
- **Honesty K3 / K6 / K7** — no repo or empty days → hidden and cleared; distance is an em-dash
  when `<= 0`; span clears when the extremes name one port. No invented stats, no diary rows.

## Scope guards honored

- No QML touched (`VoyageStatsCard.qml` not created → TP-6; `MemoriesScreen.qml` untouched → TP-7).
- No host/ access-control or network confinement changes; no `QNetwork*` added.
- No publish performed; push/PR remains blocked in this environment (no SSH to GitHub, no `gh`).

## Environment / gate note

Verification ran on Linux (Qt 6.11.1, Debug, arm64) via the existing `_work/wt-tp5` worktree and
its `build-tp5` Ninja build. `tools/verify-ui.ps1` (Windows MSVC + OpenCppCoverage line-coverage
floor + qmllint) remains Kelby's Windows gate; the runnable steps were re-executed individually
here as recorded above.
