# TP-7.01 Implement — fix/drain-client-1008

Brief 27 PR 3. VoyageStatsCard placed at the top of the memories list,
visible only when `Memories.voyageStatsAvailable && !Memories.trashOpen`.

## Preconditions

- Fetched origin. `origin/master` contains `c77abf5` (verified with
  `git merge-base --is-ancestor`).
- Worktree `/tmp/opencode/wt-drain-client-1008` already had
  `fix/drain-client-1008` checked out (no second worktree added).
- `client/qml/VoyageStatsCard.qml` was present in the worktree, left
  untracked by the prior brief, together with its test
  `client/tests/qml/tst_voyage_stats_card.qml`. This commit tracks both and
  registers the card on the `TripPlanner.Memories` module — required for
  `MemoriesScreen` to resolve the type and for the card's own test to
  compile at all (it was failing at `compile()` with
  `VoyageStatsCard is not a type` before registration).

## Test first (red)

Two new tests, run before any production change:

1. `client/tests/qml/tst_memories_screen.qml` —
   `test_voyage_stats_card_sits_at_the_top_of_the_list`: the card named
   `voyageStatsCard` exists, is the first child of the memories list Flow
   (`memoriesGrid`), and is invisible while `showingEmpty` is true and
   `Memories.voyageStatsAvailable` is false (this harness has no trip
   repository) — the pin that keeps the card off `showingEmpty`.
2. `client/tests/tst_memories_chrome.cpp` —
   `voyageStatsCardSitsAtTheTopOfTheList`: source pin for the visibility
   contract the repository-less QML harness cannot flip — the card declares
   `Memories.voyageStatsAvailable && !Memories.trashOpen` inside the list
   Flow, ahead of the day-line `Repeater`, and never `showingEmpty`.

Red output (ctest, before the production change):

```
FAIL!  : TstMemoriesChrome::voyageStatsCardSitsAtTheTopOfTheList() 'card > grid' returned FALSE. (the voyage card is declared inside the memories list)
Totals: 15 passed, 1 failed, 0 skipped, 0 blacklisted, 1ms
FAIL!  : tp_qml::MemoriesScreen::test_voyage_stats_card_sits_at_the_top_of_the_list() 'the voyage card is on the memories screen' returned FALSE. ()
FAIL!  : tp_qml::tst_voyage_stats_card::compile() VoyageStatsCard is not a type
Totals: 102 passed, 2 failed, 0 skipped, 0 blacklisted, 631ms
```

## Production change

- `client/qml/MemoriesScreen.qml`: `VoyageStatsCard` instantiated as the
  first row of the `memoriesGrid` Flow, bound to
  `visible: Memories.voyageStatsAvailable && !Memories.trashOpen`. The take
  row, the filters, the trash can, and the Drive offer are untouched.
- `client/CMakeLists.txt`: the card joins `TripPlannerMemories`
  (`TripPlanner.Memories`) as a QML file with a `QT_RESOURCE_ALIAS`.
- `client/tools/word_budget_check.py`: registered exactly the ten binds the
  card paints — five CHROME (`voyageHeaderTitle`, `metricSailedLabel`,
  `metricCountriesLabel`, `metricDaysLabel`, `metricPortsLabel`) and five
  CONTENT (`voyageDistanceLine`, `voyageCountriesLine`,
  `voyageDurationLine`, `voyagePortSeaLine`, `voyageSpanLine`).
  `CHROME_BUDGET` stays 24.

## Green

```
PASS   : tp_qml::MemoriesScreen::test_voyage_stats_card_sits_at_the_top_of_the_list()
PASS   : tp_qml::VoyageStatsCard::test_card_creates_with_skin_background()
PASS   : tp_qml::VoyageStatsCard::test_card_does_not_own_visibility()
PASS   : tp_qml::VoyageStatsCard::test_metric_sailed_binds_to_viewmodel()
PASS   : tp_qml::VoyageStatsCard::test_metric_countries_binds_to_viewmodel()
PASS   : tp_qml::VoyageStatsCard::test_metric_days_binds_to_viewmodel()
PASS   : tp_qml::VoyageStatsCard::test_metric_ports_binds_to_viewmodel()
PASS   : tp_qml::VoyageStatsCard::test_span_line_binds_to_viewmodel()
PASS   : tp_qml::VoyageStatsCard::test_title_binds_to_memories_voyage_header()
PASS   : TstMemoriesChrome::voyageStatsCardSitsAtTheTopOfTheList()
Totals: 16 passed, 0 failed, 0 skipped, 0 blacklisted, 1ms   (tst_memories_chrome)
100% tests passed, 0 tests failed out of 2                  (tst_memories_chrome, tst_qml_client)
```

## Notes

- Qt 6.11.1 is on this machine (`/opt/Qt/6.11.1/gcc_arm64`); the client
  tests were built with Ninja against it and only the two test binaries
  above were run, before and after the change.
- One harness-only fix: `tst_voyage_stats_card.qml`'s
  `test_card_does_not_own_visibility` became runnable for the first time
  with the type registered and failed because `visible` reads effective
  visibility through the parent chain (a TestCase child always reads
  false). It now hosts the card in a shown Window, the same seam the
  memories screen tests document. No production behaviour involved.
- Word budget gate: `at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)` /
  `PASS word-budget`.
- Host tests: none added; `tools/verify.ps1` untouched.
- No PR opened, master untouched, no APK published.

## Pushed

`fix/drain-client-1008` at `fccc7031` pushed to origin.

FLEET_DONE
