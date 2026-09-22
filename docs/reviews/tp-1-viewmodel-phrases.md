# TP-1 ViewModel and 10-port phrases — result report

Started 2026-09-21 from origin/master 6104a59. Scope: Brief 23 PR Plan PR 1 only — extend `PortPhrasebookService` so all 10 Escape ports resolve a language/table (Madeira `pt`; Motril, Melilla, Ibiza, Palma `es`; Halifax/Sydney NS `en`/`fr`; Gibraltar `en`), add the new `PortEmergencyViewModel` wrapping `PortAgentDirectory::contactForPort` and `PortPhrasebookService::phrasesForPort` with `selectPort`, `dialNumber` (RFC 3966 `tel:` via `QDesktopServices`, clipboard fallback emitting `numberCopied()`), `copyNumber`, `copyAddress`, and add `isLandDay`/`portName` properties to `TodayViewModel`. Work proceeds TDD: failing tests first (`tst_port_phrasebook.cpp` additions for Madeira, Motril, Melilla, Ibiza, Palma, Gibraltar, Sydney NS; new `tst_port_emergency_vm.cpp` covering testPortSelection, testAllTenPortsLanguageMapping, testCategoryFiltering, testNumberSanitizationAndDesktopFallback, testUnknownPortFallback), then implementation, then the client gate. This report will be updated as the branch, tests, and PR land.

## Environment finding (2026-09-21)

The remote `origin` (git@github.com:KelbyVP/tripplanner.git) is unreachable from this checkout — `git fetch` fails with "Repository not found", so `origin/master` cannot be measured here; local `master` is at `b41449e9` and the branch `tp-1-viewmodel-phrases` was created from it. The house Windows gate (`tools/verify-ui.ps1` — MSVC/VsDevCmd/OpenCppCoverage, `C:\Qt\6.11.1`) cannot run on this Linux aarch64 box; the runnable equivalents were run instead: Qt 6.11.1 build + full `ctest` from `_work/build-linux-tests`, plus the no-network greps and the python chrome checks from the gate's steps.

## State found, and fixes to the crashed attempt

The working tree held a crashed prior attempt: implementation and tests present but never committed, and three real defects in it. All fixed:

1. `client/tests/tst_port_phrasebook.cpp` defined `testAllTenPortsLanguageMapping()` twice (a C++ redefinition — the file did not compile). Merged into one test that asserts `languageForPort()` for all 10 ports plus each port's phrase table via its "Thank you" row.
2. `PortEmergencyViewModel::selectPort` re-emitted on a same-port re-select and never reset the category filter — its own `testPortSelection`/`testCategoryFiltering` failed against it. `selectPort` now no-ops on the same port and clears a non-empty category filter (emitting `categoryChanged` + `phrasesChanged`) when a new port is selected.
3. A tautological `QVERIFY(vm.hasAshoreRange() || vm.ashoreRange().isEmpty())` in `isLandDayIsFalseOnASeaDay` (always true) replaced with a real assertion that the sea day still reports its crossing label through `portName()`.

## TDD evidence

- RED: with the defective pre-TP-1 mapping (Barcelona/Spain, Ponta Delgada/Portugal, Canada/Quebec/Halifax only) restored in `PortPhrasebookService.cpp`, `tst_port_phrasebook` failed 4 tests — Madeira resolved `en` instead of `pt`, and Madeira/Motril/Sydney NS returned empty phrasebooks. With the crashed `selectPort` restored, `tst_port_emergency_vm` failed `testPortSelection` (portChanged emitted on re-select, count 4 ≠ 3) and `testCategoryFiltering` (category stayed "Dining" after switching ports).
- GREEN: after restoring the fixes — `tst_port_phrasebook` 12/12, `tst_port_emergency_vm` 7/7.

## Full verification (2026-09-21, Linux aarch64, Qt 6.11.1, `_work/build-linux-tests`)

- Full build (all targets, `TripPlannerApp` included): clean.
- Full `ctest`: 127/130 passed. The 3 failures — `tst_artwork_pipeline_log`, `tst_qml_today`, `tst_qml_app` — are pre-existing on master, re-proven cleanly on 2026-09-21 by checking out master `b41449e9` into the same build dir (`_work/build-linux-tests`), rebuilding `tst_qml_app`, and re-running: it fails the byte-identical 2 subtests (65 passed / 2 failed, `test_destinations_name_every_page_and_refuse_a_typo` and `test_every_declared_overlay_opens_in_the_shell`), root-caused to Brief 20's `intown` overlay already on master vs stale expectations in `app/tests/qml/tst_shell.qml`. `tst_artwork_pipeline_log` (`TstArtworkPipelineLog::defaultPathIsRoamingTripPlannerLogs`) and `tst_qml_today` (`tp_qml::JournalPhoto::test_injected_cache_file_is_the_image_source`) fail the same subtests on both. No regression from TP-1.
- Targeted: `tst_port_agent_directory`, `tst_port_phrasebook` (12 tests), `tst_port_emergency_vm` (7 tests), `tst_ports_view_model`, `tst_today_view_model` — 100% passed.
- No-network sweep (gate step 1 equivalent): zero hits in production files; the only `http://` hits live under `features/today/tests/`, which the gate's sweep excludes. No `Qt6::Network` anywhere in client CMake. `PortEmergencyViewModel` uses only QtCore/QtGui (`QClipboard`, `QDesktopServices`, `QUrl`) — no network, no PocketBase, no QEventLoop.
- `word_budget_check.py`: PASS (at-rest chrome 24, unchanged — TP-1 adds no QML). `contrast_check.py`: PASS.

## Gate caveat

`tools/verify-ui.ps1` (99% line floor) is a Windows/MSVC/OpenCppCoverage gate and was NOT run — this box cannot execute it. The Windows house box must run it on this branch before merge; the OpenCppCoverage run here has no Linux equivalent configured.

## Tests added

- `client/tests/tst_port_emergency_vm.cpp` (new, 7 tests): `testPortSelection` (Barcelona/Ponta Delgada/Halifax → BCN Port Agency/Bensaude Shipping/F.K. Warren Ltd., 112/112/911; same-port re-select emits nothing), `testCategoryFiltering` (Dining → "La cuenta, por favor"/"A conta, por favor"; filter resets on port switch), `testNumberSanitizationAndDesktopFallback` (`+34 958 60 12 11` → `tel:+34958601211`; desktop dial copies to clipboard and emits `numberCopied()`; empty input no-ops), `testCopyAddress`, `testUnknownPortFallback` ("Sea Day" → Ship Guest Services, empty phrasebook, empty emergency number, no crash).
- `client/tests/tst_port_phrasebook.cpp` (+7 tests): `testAllTenPortsLanguageMapping` (all 10 ports: `pt`/`es`/`fr`/`en` codes and per-port tables), `testMadeiraLoadsPortuguese`, `testNewSpanishPortsLoadSpanish` (Motril, Melilla, Ibiza, Palma de Mallorca), `testSydneyNsLoadsFrenchLikeHalifax`, `testGibraltarResolvesEnglishWithNoForeignTable`.
- `features/today/tests/tst_today_view_model.cpp` (+8 tests): `isLandDay` true on port/fixture day, false on sea day and with no day, follows the day flip; `portName` reads the visible port and follows the flip.

## Result

- **Committed**: branch `tp-1-viewmodel-phrases` (off local master `b41449e9`), commit "TP-1 ViewModel and 10-port phrases", 12 files, +702/−14. Committed files: `client/PortPhrasebookService.{h,cpp}`, `client/PortEmergencyViewModel.{h,cpp}`, `client/CMakeLists.txt`, `client/tests/CMakeLists.txt`, `client/tests/tst_port_phrasebook.cpp`, `client/tests/tst_port_emergency_vm.cpp`, `features/today/TodayViewModel.{h,cpp}`, `features/today/tests/tst_today_view_model.cpp`, this report. `docs/reviews/tp-4-sync-pull.md` belongs to TP-4 and was left untouched. A later docs-only commit on the same branch corrects the stale commit hash this section once carried and firms up the pre-existing-failure proof.
- **PR blocked on environment**: `git push` fails — remote `origin` (git@github.com:KelbyVP/tripplanner.git) answers "Repository not found" (SSH auth/permission unavailable from this box) and the `gh` CLI is not installed. The commit is ready to push and open as PR `TP-1 ViewModel and 10-port phrases` (base `master`) from a box with repository access. No force-push used; none needed.
- **Out of scope, untouched** (per ticket): `PortEmergencySheet.qml`, phrase delegates, Ports/Today QML wiring (PR 2/PR 3), `word_budget_check.py`, the brief, PocketBase, TP-4 files.
- **Owed before merge**: one `tools/verify-ui.ps1` run on the Windows house box (99% line floor) — this Linux box cannot execute that gate.



