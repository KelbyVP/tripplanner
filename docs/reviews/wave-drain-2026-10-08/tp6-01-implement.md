# TP-6.01 Implement — fix/drain-client-1008

Brief 27 PR 2. The `VoyageStatsCard.qml` component: a Rectangle on
`Skin.card`/`Skin.rule` whose title and metrics are `Memories.*` binds only,
with zero QML text literals and no visibility of its own (the screen owns
`visible`).

## State found

The PR 2 deliverables were already on the branch, committed and pushed in
`fccc7031` (PR 3's commit, which also tracked the card and its test that the
prior brief had left untracked in this worktree). This job therefore
verified the branch state against the PR 2 contract instead of re-editing
it, and produced fresh red→green evidence for the card's test:

- `client/qml/VoyageStatsCard.qml` — `Rectangle`, `color: Skin.card`,
  `border.color: Skin.rule`; title (`voyageHeaderTitle`), four metrics
  (sailed/countries/days/ports, each label + value) and the span strip, all
  ten `text:` lines being `Memories.*` binds; `grep 'text: *"'` → 0 literals;
  the card sets no `visible` of its own (the span strip's
  `visible: text.length > 0` is internal content, not the card's screen
  presence). The take row is untouched.
- `client/CMakeLists.txt` — `qml/VoyageStatsCard.qml` registered with a
  `QT_RESOURCE_ALIAS` inside the `TripPlannerMemories` `qt_add_qml_module`
  (`TripPlanner.Memories`), lines 295–304.
- `client/tools/word_budget_check.py` — the ten binds registered: five
  CHROME (`voyageHeaderTitle`, `metricSailedLabel`, `metricCountriesLabel`,
  `metricDaysLabel`, `metricPortsLabel`) and five CONTENT
  (`voyageDistanceLine`, `voyageCountriesLine`, `voyageDurationLine`,
  `voyagePortSeaLine`, `voyageSpanLine`). `CHROME_BUDGET` stays 24.

## Preconditions

- Fetched origin. `git merge-base --is-ancestor c77abf5 origin/master` →
  yes. Worktree `/tmp/opencode/wt-drain-client-1008` already had
  `fix/drain-client-1008` checked out (no second worktree added); local
  HEAD equals `origin/fix/drain-client-1008` at `c9884de0`.
- Qt 6.11.1 present on this machine (`/opt/Qt/6.11.1/gcc_arm64`); the
  worktree's existing `build/` was reused.

## Red first

The test guards the binds, so the red side was demonstrated by mutation:
with the card's span bind temporarily replaced by a literal
(`text: "West to East"`), rebuilt, and only the card's test run:

```
FAIL!  : tp_qml::VoyageStatsCard::test_span_line_binds_to_viewmodel() Compared values are not the same
   Actual   (): West to East
   Expected (): 
Loc: [/tmp/opencode/wt-drain-client-1008/client/tests/qml/tst_voyage_stats_card.qml(115)]
Totals: 2 passed, 1 failed, 0 skipped, 0 blacklisted, 14ms
```

The bind was then restored byte-identical (`git diff` on the file empty)
and the full card suite went green:

```
PASS   : tp_qml::VoyageStatsCard::test_card_creates_with_skin_background()
PASS   : tp_qml::VoyageStatsCard::test_card_does_not_own_visibility()
PASS   : tp_qml::VoyageStatsCard::test_metric_countries_binds_to_viewmodel()
PASS   : tp_qml::VoyageStatsCard::test_metric_days_binds_to_viewmodel()
PASS   : tp_qml::VoyageStatsCard::test_metric_ports_binds_to_viewmodel()
PASS   : tp_qml::VoyageStatsCard::test_metric_sailed_binds_to_viewmodel()
PASS   : tp_qml::VoyageStatsCard::test_span_line_binds_to_viewmodel()
PASS   : tp_qml::VoyageStatsCard::test_title_binds_to_memories_voyage_header()
PASS   : tp_qml::VoyageStatsCard::cleanupTestCase()
Totals: 10 passed, 0 failed, 0 skipped, 0 blacklisted, 16ms
```

Run as the eight `VoyageStatsCard::…` functions of `tst_qml_client` only —
no other ctest. The same suite passed 10/0 before the mutation as the
baseline.

## Gates

- `python3 client/tools/word_budget_check.py` →
  `at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)` / `PASS word-budget`.
  Exactly at `CHROME_BUDGET` 24; no floor lowered.
- `tools/verify.ps1` / `tools/verify-ui.ps1` not run (Windows house box;
  never run simultaneously in any case). No `host/tests` file was added, so
  no verify.ps1 list change.

## Scope kept

- No `MemoriesScreen.qml` edit in this job (its wiring landed with
  `fccc7031`), no `MemoriesViewModel`/service rewiring, no take-row
  restyle, no Claude.md gate edits, no adb, no APK.
- Nothing re-committed on the code: the branch already carried PR 2 at
  `fccc7031`. This job adds only this report.

## Pushed

`fix/drain-client-1008` pushed to origin (report commit on top of
`c9884de0`). No PR opened.

FLEET_DONE
