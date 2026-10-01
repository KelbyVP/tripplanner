# TP-8 Code Review

This document records the code review for the TP-8 finish in the wave-remaining-drain sequence. It reviews the implementation described in `05-implement.md` alongside the working branch and draft PR #71, focusing on correctness, consistency with the surrounding TripPlanner code, and whether the change fully completes the tip. It also notes any overlap with the earlier `docs/reviews/tp-8-review.md` if that file already covers this same tip.

## Inputs and draft PR #71

- **Implementation record**: `05-implement.md` classifies TP-8 as **already-done-is-success**: branch `tp-8-prepare-readiness-cards` already carries the complete Brief 22 implementation at tip `90a7dfd4` (`TP-8 readiness cards in Prepare`, full SHA `90a7dfd45c08156ba8555c9a0238ec6aa57e0b72`), stacked `master → TP-1 (77dc4aea) → TP-5 (5ef19a98) → TP-8 (90a7dfd4)`. I confirmed the branch exists locally with exactly that tip and single TP-8 commit on top of `5ef19a98`.
- **Draft PR #71 could not be fetched from this box**: `gh` is not installed and the remote `git@github.com:KelbyVP/tripplanner.git` answers `Repository not found` with every credential here — the same push-blocked constraint recorded in `docs/reviews/tp-land-github.md`. That #71 is the TP-8 PR is established by the repo's own docs: `docs/reviews/travel-remaining-wave.md:5` and `docs/reviews/wave-remaining-drain/00-inventory.md:15` both list "TP-8 | #71 | `tp-8-prepare-readiness-cards` (stack on TP-5) | `90a7dfd4`". This review therefore audits the local tip `90a7dfd4`, which is precisely the commit #71 would carry; no remote-only state exists to review.

## Earlier coverage of the same tip

- **`docs/reviews/tp-8-review.md` does not exist** — checked the working tree, untracked files, and the TP-8 branch. The sibling files `tp-1-review.md`, `tp-4-review.md`, `tp-5-review.md` exist, but no TP-8 counterpart was ever written under that name.
- The same tip is nevertheless already covered in three places: `docs/reviews/tp-8-prepare-readiness.md` (inside the branch itself — the full Brief 22 report with contract-by-contract analysis and the gate table), `docs/reviews/tp-land-github.md` (records TP-8 as "code reviewed green" in the branch table), and `docs/reviews/wave-remaining-drain/00-inventory.md` (TP-8 row: "review ok (tp-land-github)").
- Consequently this document does not re-derive the whole Brief 22 contract analysis; it spot-checks the diff against that report and re-verifies the claimed gates. Nothing found so far contradicts the earlier documents.

## What the commit contains (audited diff, 15 files, +1220/−11)

- `client/prepare/PrepareViewModel.{h,cpp}` — `chip` role added to `EntryRequirement`/`RequirementListModel` (composed in C++: `6-month rule`, `eTA exempt`, `eTA needed`, `90/180 rule`, `UK border`, `Check entry` — QML paints, never maps, K9). New `PortListModel` (roles `portName`/`country`) built from `ITripRepository::days()`: `port`/`disembark` kinds with a non-blank name, deduplicated by name, in itinerary order (K3/K6). Singleton `create()` ownership fix.
- `client/qml/prepare/PrepareScreen.qml` (+590) — the readiness view as inline components: `EntryRequirementsCard` (country answer + `✓`/`⚠` glyph + chip), `LuggageWeighInCard`/`LuggageBarRow` (fill ratio with 1 px track margins, 0.9 warn threshold, kg⇄lb toggle), `PortClimateRail` (temp band answer, rain/wind/sun badge, first two layer chips), one `?` popover, `Prepare.emptyLine` plate. Pack half untouched (K1).
- `kit/SemanticPalette.cpp` + `client/SkinController.h` — three new states `luggageRoomy`→navy, `luggageNear`→warn, `luggageOver`→alert, exposed as NOTIFY properties (not invokables). The bar picks a state, never a raw role (K5/verify-1f2); the over state pairs the alert bar with a `!` mark and the bold numeral (K11); exempt rows render the calm `✓` with the chip carrying the condition (K4).
- `client/pack/LuggageBalanceCalculator.{h,cpp}` — `Q_INVOKABLE QString bagLabel(bagId)`; empty for unknown ids.
- `client/PackViewModel.cpp`, `app/SessionAttach.cpp`, `app/main.cpp`, `host/ArtworkSession.h` — singleton-ownership fix plus repository attach for `Prepare`, exactly mirroring the Pack pattern (QPointer, will-destroy hook, null repository on the miss path).
- Tests: `client/tests/qml/tst_prepare_screen.qml` (+305, 12 functions, auto-discovered by the existing `tst_qml_client` runner — no CMake entry needed), `tst_prepare_view_model.cpp` (+93, chips / 10-port itinerary order / empty-plate edges), `tst_luggage_balance.cpp` (+10, `testBagLabel`).

## Static review findings

**Correct — and one genuine latent bug fixed.** The `PackViewModel::create`/`PrepareViewModel::create` ownership fix is real: parenting the static singleton to the first `QQmlEngine` let that engine's destructor delete it and leave the static dangling for the next engine (which the new QML test file exposed as a segfault). The fix matches the existing Ports/Memories pattern and the comment documents the root cause. The port-list and chip composition live entirely in C++ as the architecture requires; the colour work goes through states, not raw roles; scope is clean (no Brief 23/27 files, no network sources, no CMake surprises — the new QML test is discovered at run time, and no `client/CMakeLists.txt` change was needed because no new QML file was added).

**Non-blocking observations:**

1. `evaluate()` emits `requirementsChanged()` after clearing `portModel` on the no-repository path. The signal name doesn't cover ports, but `isEmpty` doesn't depend on ports and `portModel` is a CONSTANT property, so nothing can desync — cosmetic only. Related asymmetry: the null-repository branch guards `m_ports->rowCount() > 0` before clearing, the empty-days branch clears unconditionally; both are harmless since both models are always constructed in the constructors.
2. `firstRowDetails`/`firstPortAdvisory` are captured in the index-0 delegate's `Component.onCompleted`. Safe today because both models only ever `beginResetModel`/`endResetModel` (which rebuilds all delegates), but would go stale if the models ever moved to granular insert/remove — worth a comment if `RequirementListModel` is ever upgraded.
3. The empty-plate visibility `Prepare.isEmpty && entryCard.count === 0` is belt-and-braces; both terms count the same requirement rows. Harmless.
4. The luggage `?` body is composed in QML from `LuggageCalc` notifying properties, while entry/climate explanations come from C++. Acceptable under K7 (explanations live behind the `?`), and the bindings stay live because every term is a NOTIFY property.
5. Port dedup is by name only; the same port name under two countries would keep the first country. Not reachable with real itinerary data.
6. Test craft is honest: visibility assertions run inside a shown `Window` (the documented `tst_capture_screen` seam), and the luggage tests pin expectations to `LuggageCalc`'s own state ("the singleton may already carry weight from another test in this process") instead of absolute numbers — robust against test-order coupling. The `findNamed` recursive-child traversal plus `contentItem.children[0]` is brittle-looking but matches the existing QML test seams in this repo.

## Independent re-verification (this review, Release, Qt 6.11.1 gcc_arm64)

The drain's build artifacts were no longer on disk (`_work/build` has since been reconfigured Debug against the `tp-2-emergency-sheet` main worktree), so I re-verified from scratch rather than trusting the recorded runs: fresh worktree `_work/wt-tp8` at `90a7dfd4`, configured `cmake -S . -B _work/build-tp8 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/home/kelby/Qt/6.11.1/gcc_arm64` (left in place as wave evidence). Results, all green:

| Gate (my run) | Result |
|---|---|
| Build `tst_prepare_view_model` `tst_luggage_balance` `tst_semantic_palette` (Release, 356 steps) | PASS, 0 errors |
| `ctest -R "tst_prepare_view_model\|tst_luggage_balance\|tst_semantic_palette"` | 3/3 passed |
| `tst_qml_client` (includes the 12 new `PrepareScreen` functions) | Totals: **67 passed, 0 failed**, 0 skipped |
| `word_budget_check.py` | `at-rest chrome words: 24` — **PASS** (matches the recorded baseline exactly) |
| `contrast_check.py` | **PASS** (all skins, 4.5 floor) |
| App smoke `TripPlannerApp --smoke --page readiness` (Release, full attach wiring) | **exit 0**, no QML errors from `PrepareScreen`/readiness (the onboarding-overlay and layout-anchor warnings in the log are pre-existing on unrelated screens) |

Not re-run here: `qmllint`/`all_qmllint` and the Windows-only `verify-ui.ps1` steps (MSVC/VS coverage/width matrix) — the Windows gate remains a pre-merge requirement exactly as recorded in `tp-land-github.md` and `00-inventory.md`; nothing in the diff suggests it would behave differently there (no new QML files, so no width-matrix surface added).

## Verdict

**Approve — TP-8 is correctly closed as already-done on `90a7dfd45c08156ba8555c9a0238ec6aa57e0b72`.** The diff implements Brief 22's readiness cards the way the repo's architecture demands (C++ composes, QML paints; colour via states; scope confined to prepare/pack client files plus attach plumbing), fixes a real latent singleton-ownership defect on the way, and carries tests-first coverage for every new surface. My independent Release re-run reproduces the recorded gates: 3/3 C++ suites, `tst_qml_client` 67/67, both Python gates, and the readiness smoke. The six observations above are cosmetic or future-proofing notes; none blocks merge.

Remaining before #71 can merge (unchanged from the wave inventory): push from a credentialed box, the Windows `verify-ui.ps1` gate, and a real reviewer on the draft PR — none of which is code work on this tip.
