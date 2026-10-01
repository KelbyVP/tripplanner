# TP-5 Voyage stats ViewModel — adversarial code review (wave remaining-drain)

Reviewed `tp-5-voyage-stats-vm` @ `5ef19a98` ("TP-5 wire voyage stats into MemoriesViewModel",
stacked on TP-1 `77dc4aea`) against Brief 27 PR Plan PR 1 (`docs/design-brief-27-voyage-stats-memories.md`),
the wave remaining-drain inventory (`docs/reviews/wave-remaining-drain/00-inventory.md`), the implement
report (`05-implement.md`), and the prior approved review (`docs/reviews/tp-5-review.md`). I re-derived
the wiring from the commit diff rather than trusting the reports. **Verdict: no major blockers — the
implementation matches PR 1's contract; findings below are nits only.**

## What was re-verified adversarially

- **Disconnect safety (the one real hazard in this pattern).** `setTripRepository`
  (MemoriesViewModel.cpp:218) does `disconnect(&m_repo->notifier(), nullptr, this, nullptr)` —
  receiver-scoped to `this`, so it cannot sever Today/Leave-by/Frame/Pack connections that share the
  same session repo notifier. Within `MemoriesViewModel` exactly one connect site exists (this commit
  introduces the ViewModel's first trip-repo dependency), so the blanket form is safe. Attach/detach
  cycles do not accumulate connections: old repo disconnected before the new is connected, including
  the teardown path `pointMemoriesAt(nullptr)` → fixture.
- **K4 seam.** `pointMemoriesAt` (app/SessionAttach.cpp:62) resolves session repo / fixture exactly
  like `pointFrameAt`/`pointLeaveByAt`; no ad-hoc singleton wiring in `app/main.cpp`. Conforms to the
  Brief 14 K26 cross-attach contract.
- **K3/K6/K7 honesty.** No repo or empty days → `voyageStatsAvailable == false` and all five lines
  cleared; distance is `\u2014` when `<= 0` (never "0 nm"); span renders only when both extremes
  exist and differ. Tests cover all three: hidden-without-repo, hidden-with-empty-days,
  dash-on-zero-distance, span-clears-for-single-port. The unreachable `voyageDurationDays == 0` guard
  from the brief's pseudocode was deliberately dropped (duration == days.size() by construction) —
  correct, and documented in the branch report.
- **K5 labels** match the brief verbatim: `Voyage Retrospective`, `Sailed`, `Countries`,
  `Transatlantic`, `Calls & Sea` — pinned by `voyageHeaderAndMetricLabels`.
- **Scope.** Diff is exactly PR 1's four contract files + the branch report; `VoyageStatsService`
  pre-exists on master (`500f6a63`) and is correctly untouched; no QML, no `CMakeLists.txt`, no
  `word_budget_check.py`, no `host/` or network changes. TP-6/TP-7 boundaries respected.
- **Gate.** Two independent runs this wave agree: `tst_memories_chrome` 12/12, full Linux ctest
  126/130 with the 4 pre-existing environmental failures (Windows paths, missing `TripPlanner.InTown`
  module) touching no TP-5 file; word budget and contrast PASS.

## Blockers

**None.** Nothing here stops the line; the slice stays "ready; needs push + Windows gate" per the
inventory, and the implement report's ALREADY-DONE-IS-SUCCESS handling (re-verify, no rewrite) was the
correct call.

## Nits

1. **K7 prose-vs-code mismatch — `"Span unknown"` is unreachable (new this review).** Brief K7 says the
   span renders `"New York → Palma de Mallorca"` **or `"Span unknown"` if coordinates are absent**, but
   the brief's own pseudocode (brief lines 181–185) and the implementation clear the line instead. The
   prior review flagged the sibling K3 prose mismatch (nit 1 below) but missed this one. It matters at
   TP-6: QML computes nothing (K2) and adds no literals (word budget), so `VoyageStatsCard.qml` cannot
   render "Span unknown" from an empty `voyageSpanLine`. Either the ViewModel should emit the literal
   `"Span unknown"` (C++-side, CONTENT-registered) or K7's wording should be amended — resolve before
   or during PR 2 (TP-6).
2. **K3's "0 port/sea days" clause not enforced (inherited, prior NIT 1).** Code hides only on
   `days.isEmpty()`; a degenerate trip with days but zero port and zero sea days renders
   "0 ports · 0 sea / — / N days". Truthful, matches the brief's pseudocode, unreachable for real
   itineraries. Fix code or amend K3 alongside nit 1 in PR 2.
3. **Singular/plural grammar pinned by tests (inherited, prior NIT 2).** "1 days" / "1 ports · 0 sea"
   for edge trips. Note `voyageDistanceLineIsDashWhenDistanceIsZero` now *asserts* these strings, so a
   later grammar fix must change test and code together.
4. **Locale-grouped distance vs locale-independent countries line (inherited, prior NIT 3).**
   `QLocale().toString(nm)` vs `QString::number(countries)` can disagree on digit grouping under
   non-en locales. Fine for the en-US/en-GB targets; pin the locale if stable grouping is ever required.
5. **Tautological distance assertion (inherited, prior NIT 4).** The expected line is computed with the
   same service + locale as production; the `> 3000` bound plus `tst_voyage_stats.cpp` carry the value
   coverage. No action.
6. **Duplicated `escapeDays()` fixture (inherited, prior NIT 5).** Copy-pasted into
   `tst_memories_chrome.cpp` and `tst_voyage_stats.cpp`; a shared helper would prevent drift.
7. **Commit-message record inaccuracy (new, docs-only).** The commit message claims "full ctest
   127/130 with the 3 pre-existing Windows-only failures" citing `magic-number-hunter.md`; both re-runs
   this wave measured **126/130 with 4** environmental failures (as recorded in tp-1-review.md /
   tp-5-review.md). No code impact; noted so future gate comparisons use the correct baseline.

## Wave-brief conformance

The inventory's TP-5 row (APPROVED, ready, needs push + Windows `verify-ui.ps1`) remains accurate after
this re-review; no contradiction with `05-implement.md`. The open items are exactly the environment
gates the inventory already tracks: push/PR from a credentialed box and the Windows verify-ui run.
Nits 1–2 are explicitly suited to PR 2 (TP-6) per the prior verdict; none require reopening TP-5 or a
new PR.

*Review of `tp-5-voyage-stats-vm` @ `5ef19a98` (diff, branch tip, and worktree docs), Qt 6.11.1 gate
results as re-recorded in tp-5-review.md and 05-implement.md.*
