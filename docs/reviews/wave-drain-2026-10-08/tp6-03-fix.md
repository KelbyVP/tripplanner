# TP-6.03 Fix — fix/drain-client-1008

Responding to `tp6-02-review.md` (VERDICT: CHANGES). The review's only
findings were procedural: it ran before `tp6-01-implement.md` existed and
before `fix/drain-client-1008` was visible on origin. Both inputs now
exist — the implement report is in the wave review directory (branch and
house) and the branch is pushed at `e8066174` (`HEAD == origin/
fix/drain-client-1008`). The review listed no code findings, so no
production change was required; this job re-verified the PR 2 contract on
the branch and produced fresh red→green evidence for the card's test.

## Preconditions

- Fetched origin. `git merge-base --is-ancestor c77abf5 origin/master` →
  yes.
- Worktree `/tmp/opencode/wt-drain-client-1008` already had
  `fix/drain-client-1008` checked out (no second worktree added); local
  HEAD `e8066174` equals `origin/fix/drain-client-1008`.
- Qt 6.11.1 present on this machine (`/opt/Qt/6.11.1/gcc_arm64`); the
  worktree's existing `build/` was reused. The worktree carries another
  job's in-progress files (`client/tests/CMakeLists.txt` modification and
  untracked port-emergency/ashore test files); none were touched, staged,
  or reverted.

## Contract re-verified (unchanged)

- `client/qml/VoyageStatsCard.qml` — all ten `text:` lines are
  `Memories.*` binds; `grep 'text: *"'` → 0 literals; the only `visible`
  is the span strip's internal `visible: text.length > 0` (line 134); the
  card owns no visibility. `client/CMakeLists.txt:295-304` registers the
  card with `QT_RESOURCE_ALIAS VoyageStatsCard.qml` in the
  `TripPlannerMemories` module.
- `client/tools/word_budget_check.py` — ten binds registered (five CHROME
  incl. `voyageHeaderTitle`, five CONTENT incl. `voyageSpanLine`);
  `CHROME_BUDGET` stays 24. `python3 client/tools/word_budget_check.py`
  → `at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)` /
  `PASS word-budget`. No floor lowered.

## Red first (mutation, as in tp6-01)

No production change existed to drive red, so red was demonstrated by
mutation: the card's span bind temporarily replaced by a literal
(`text: "West to East"`), rebuilt, and only the span test run:

```
FAIL!  : tp_qml::VoyageStatsCard::test_span_line_binds_to_viewmodel() Compared values are not the same
   Actual   (): West to East
   Expected ():
Loc: [/tmp/opencode/wt-drain-client-1008/client/tests/qml/tst_voyage_stats_card.qml(115)]
Totals: 2 passed, 1 failed, 0 skipped, 0 blacklisted, 14ms
```

The bind was then restored byte-identical (`git diff` on
`client/qml/VoyageStatsCard.qml` empty) and the full card suite — the
eight `VoyageStatsCard::…` functions of `tst_qml_client` only — went
green:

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
Totals: 10 passed, 0 failed, 0 skipped, 0 blacklisted, 28ms
```

A pre-mutation baseline of the same suite also passed 10/0.

## Gates and scope

- `tools/verify.ps1` / `tools/verify-ui.ps1` not run (Linux Spark; the
  Windows house box is not this machine). No `host/tests` file was added,
  so no verify.ps1 list change. No coverage floor touched.
- No `adb`, no phone, no APK, no `:8091`, no `pb`, no Claude.md edits.
- Nothing code-side re-committed: the branch already carries PR 2
  (`c9884de0` and earlier). This job adds only this report.

## Pushed

`fix/drain-client-1008` pushed to origin (this report commit on top of
`e8066174`). No PR opened, no merge.
