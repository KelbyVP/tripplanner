# TP-5 Adversarial Review — Voyage stats into MemoriesViewModel (PR #72 / Brief 27 PR 1)

Adversarial re-verification of commit `5ef19a98 "TP-5 wire voyage stats into MemoriesViewModel"`
on branch `tp-5-voyage-stats-vm`, stacked on `tp-1-viewmodel-phrases` (`77dc4aea`), local master
tip `c15ef9a6`. Verified in a clean worktree (`_work/wt-tp5`) against Qt 6.11.1, not taken on
faith from the finish report. Scope per the prompt: adversarial review of the ViewModel wiring,
graded Major vs nit.

## Gate (independently re-run, not inherited)

- Fresh CMake/Ninja configure at `tp-5-voyage-stats-vm` + full build: clean, no new warnings.
- `tst_memories_chrome` rebuilt and run directly: **12/12 slots pass** (2 pre-existing + 8 new
  voyage tests; the finish report's "8 new tests" is the 8 slots — correct).
- Full `ctest`: **126/130**. The 4 failures are all environmental and none touch TP-5 files:
  `tst_artwork_pipeline_log` (asserts a Windows `AppData/Roaming` path), `tst_qml_today`
  (baked-in `D:\...` path in `JournalPhoto.qml`), `tst_qml_app` and `tst_qml_width_matrix`
  (QML module `TripPlanner.InTown` not installed on this box). All four are the same pre-existing
  set already recorded in `docs/reviews/tp-1-review.md` against master; TP-5 touches none of these
  paths. **No TP-5 regression.**
- `client/tools/word_budget_check.py`: **PASS**, at-rest chrome 24 words (`qml 19 + nav 5 + stub 0`).
  TP-5 adds zero QML literals, so the budget is unchanged. (Note: the brief's "ceiling: 23" is
  stale — `CHROME_BUDGET` is actually 24; pre-existing, out of scope for this PR.)

## Scope / guard rails — clean

- **No QML touched.** `VoyageStatsCard.qml` and `MemoriesScreen.qml` are untouched (PR 2/3 scope);
  TP-5 is pure ViewModel + one attach call. Correct for "PR 1".
- **No `CMakeLists.txt` / `word_budget_check.py` / host edits** in this commit — so no solo-merge
  contention on those paths, and the access-control contract / network confinement under `host/`
  are untouched. No `QNetwork*` introduced; stats read `ITripRepository` in-process.
- **No invented diary placeholders.** The card is computed entirely from
  `ITripRepository::days()` via `VoyageStatsService`; no fake diary rows or placeholder
  destinations are fabricated. The one fixture-backed path (no-session → `FixtureRepository`,
  see below) is the documented design fixture shared with Frame/Leave-by, not invented diary data.

## Wiring correctness

- `setTripRepository` (client/memories/MemoriesViewModel.cpp:218) follows the established
  Today/Leave-by seam exactly: disconnect the old repo's `TripRepositorySignals::changed` before
  reconnecting the new one, then recalculate. `pointMemoriesAt` (app/SessionAttach.cpp:62) hands
  the session's repository while a session lives and the design fixture when none does — the same
  resolution as `pointFrameAt`/`pointLeaveByAt`. On session teardown `onSessionWillDestroy` calls
  `pointMemoriesAt(nullptr)`, which repoints to the fixture and disconnects the dead repo's
  notifier, so no dangling `changed` connection remains. Only one connect site exists, so the
  `disconnect(..., nullptr, this, nullptr)` is safe.
- K1/K2/K6/K7 all hold: zero QML logic, all six display strings are finished strings computed in
  C++, distance is an em-dash `\u2014` when `<= 0` (never a zero), and the span reads
  west→east and is cleared when either extreme is missing or the two coincide (covered by
  `voyageSpanLineClearsForASinglePort`). K5 CONSTANT labels match the brief verbatim
  (`voyageHeaderAndMetricLabels`).

## Findings

### MAJOR
- **None.** The core wiring, honesty (K3), localization, and lifecycle are correct and tested.

### NIT
1. **K3's "0 port/sea days" clause is not enforced.** K3 says the card is hidden when days are
   empty *or* hold 0 port/sea days. The code (MemoriesViewModel.cpp:239-246) only hides on
   `days.isEmpty()`; it does not hide when the days exist but carry zero port **and** zero sea
   days. Such a trip would render a card reading "0 ports · 0 sea / — / N days". This is not a
   dishonesty bug (the em-dash and "0 ports · 0 sea" are truthful, no placeholder is invented) and
   it matches the brief's *own* reference pseudocode — the brief's `voyageDurationDays == 0` guard
   is unreachable because `voyageDurationDays == days.size()`, and that guard was correctly
   dropped here (documented in the finish report). Reachable only for a degenerate trip with no
   port/sea days. Recommend either adding the `portDaysCount == 0 && seaDaysCount == 0` check or
   amending K3's wording so text and code agree.
2. **Grammatical singular/plural** (MemoriesViewModel.cpp:261-264): `"1 days"` and `"1 ports · 0
   sea"` render for a one-day / one-port trip. K2 assigns "pluralizations" to the C++ layer, so
   this is a visible grammar slip in the edge case. Cosmetic; the real 17-day voyage is unaffected.
3. **Locale-sensitive distance formatting** (MemoriesViewModel.cpp:255): `QLocale().toString(nm)`
   uses the ambient locale, so the K6 example `"3,412 nm"` is only guaranteed on en/comma-grouping
   locales; on other locales the grouping separator (or digits) differ. `uniqueCountriesLine`
   uses `QString::number` (locale-independent), so the two lines can disagree on digit grouping.
   Target platforms (en-US / en-GB) are fine; if a stable grouping is required, pin the locale.
4. **Tautological distance assertion** (tst_memories_chrome.cpp:128): the expected line is
   computed with the same `VoyageStatsService` + `QLocale` the production code uses, so it only
   proves plumbing consistency, not the value. The `> 3000` bound plus `tst_voyage_stats.cpp`
   pin the actual value, so coverage is adequate — no action required, noted for completeness.
5. **Duplicated fixture** — `escapeDays()` is copy-pasted into `tst_memories_chrome.cpp` and
   `tst_voyage_stats.cpp`. If the Escape itinerary fixture changes, both must be updated by hand.
   Consider a shared test helper.

## Verdict

**APPROVED — no major defects.** The wiring is correct, in-scope (no QML, no CMake/word-budget/host
edits), lifecycle-safe, offline, and free of invented diary data, with the K3/K6/K7 honesty rules
honored. The four findings are all nits (the leading one being a K3 wording-vs-code mismatch that
is inherited from the brief's own pseudocode). Safe to merge as PR 1 of Brief 27; address NIT 1/2
in a follow-up or in PR 2 alongside the card.

*Review run on `tp-5-voyage-stats-vm` @ `5ef19a98` in worktree `_work/wt-tp5`, Qt 6.11.1 / Linux
arm64, build `build-tp5`.*
