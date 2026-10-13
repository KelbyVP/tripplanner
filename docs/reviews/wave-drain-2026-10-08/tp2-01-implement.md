# TP-2.01 Implement — fix/drain-client-1008

Brief 23 PR 2. `client/qml/emergency/PortEmergencySheet.qml` and
`PhraseCardDelegate.qml` built on the `TripPlanner.Ports` module, with the
`EmergencyPort` singleton exposed and every sheet word a view-model bind.

## Preconditions

- Fetched origin. `origin/master` contains `c77abf5` (verified with
  `git merge-base --is-ancestor`). No fetch error.
- Worktree `/tmp/opencode/wt-drain-client-1008` did not exist this run (the
  wave's earlier worktrees were cleaned up between jobs), so it was created
  fresh — once — with `fix/drain-client-1008` tracking
  `origin/fix/drain-client-1008` at `1369ab7`, so the wave's prior commits
  (TP-7 report, voyage card) ride along. No second worktree; the house
  checkout was never touched.
- Measured, as the brief asked: `PortEmergencyViewModel.cpp` is already in
  `qt_add_library(TripPlannerClient)` (`client/CMakeLists.txt:25`) and
  `Today.isLandDay` already exists (`features/today/TodayViewModel.h:76`).
  No second view model was added.
- The ViewModel was compiled but **not QML-visible**: the header had no
  `QML_NAMED_ELEMENT`/`QML_SINGLETON` and no `create()` factory.

## Where the singleton lives (the module decision)

The type registers under the module URI of the target that compiles the TU.
With the cpp left in `TripPlannerClient`, `EmergencyPort` lands in
`TripPlanner.Skin` — the same mechanism as `SkinController` → `Skin`. The
sheet lives on `TripPlanner.Ports`, which already depends on
`TripPlanner.Skin`; the sheet imports `TripPlanner.Skin` and therefore sees
both `Skin` (for `penRed`) and `EmergencyPort`. The sheet CAN see the
singleton, so per the brief the cpp was **not moved** and stayed in the
client source list — it compiles exactly once. Verified in the build:
`EmergencyPort` appears in `qml/TripPlanner/Skin/TripPlannerClient.qmltypes`,
and `PortEmergencySheet 1.0` / `PhraseCardDelegate 1.0` appear in
`qml/TripPlanner/Ports/qmldir`.

## Test first (red)

New `client/tests/qml/tst_port_emergency_sheet.qml` (7 tests, ASCII only) —
auto-discovered by the existing `tp_add_qml_test(tst_qml_client)`, so no test
CMake change. It covers: modal bottom drawer + 85% height, selectPort title
and agent binds, the 56 dp `Skin.penRed` call button, the call button's K6
clipboard fallback through the bind, category pills filtering the Portugal
dining table, copy rows raising the 800 ms "Copied" toast, and scrim-tap
dismiss. Run before any production change:

```
FAIL!  : tp_qml::tst_port_emergency_sheet::compile() PortEmergencySheet is not a type
Totals: 113 passed, 1 failed, 0 skipped, 0 blacklisted, 914ms
```

## Production change

- `client/PortEmergencyViewModel.{h,cpp}` — `QML_NAMED_ELEMENT(EmergencyPort)`,
  `QML_SINGLETON`, and a static `create()` (the Skin pattern, CppOwnership,
  function-local static). Four bound-chrome additions so the sheet paints no
  text literals: `categories` (the pill labels All/Emergency/Directions/
  Dining/Numbers), `selectedCategoryLabel` plus `selectCategory(label)`
  (the "All" ↔ empty-filter mapping lives in C++, not QML), `callLabel`
  ("Call 112", composed; empty when the port has no number), and `copyToast`
  ("Copied"). No behavior change to `selectPort`/`dialNumber`/copy —
  `tst_port_emergency_vm` was re-run and stayed green (1/1).
- `client/qml/emergency/PortEmergencySheet.qml` — Drawer from the bottom
  edge, modal, `CloseOnPressOutside`, `Overlay.modal: Skin.scrim`, card
  background radius 4, height 85% of the overlay. Content: title
  (`portName`), country, the 56 dp `emergencyCallButton` in `Skin.penRed`
  dialing `localEmergencyNumber`, agent name/phone/address rows with
  `copyNumber`/`copyAddress`, the pill `Repeater` over `categories`, phrase
  cards over `phrases`, and the copy toast on an 800 ms Timer. Zero QML text
  literals; colors all from Skin roles.
- `client/qml/emergency/PhraseCardDelegate.qml` — the K8 micro-card: English
  in `Skin.muted`, translation 18 dp bold `Skin.ink`, phonetic italic
  `Skin.muted`, all through `modelData`.
- `client/CMakeLists.txt` — the two QML files join
  `qt_add_qml_module(TripPlannerPorts ...)` (with `QT_RESOURCE_ALIAS` to the
  module root, per the VoyageStatsCard pattern) and `QtQuick.Controls` joins
  the module DEPENDENCIES for the Drawer. Nothing else in the file moved.

## Green

```
PASS   : tp_qml::PortEmergencySheet::test_sheet_is_a_modal_bottom_drawer()
PASS   : tp_qml::PortEmergencySheet::test_selectPort_sets_title_and_agent()
PASS   : tp_qml::PortEmergencySheet::test_call_button_is_56dp_pen_red()
PASS   : tp_qml::PortEmergencySheet::test_call_button_reaches_the_vm_dial_fallback()
PASS   : tp_qml::PortEmergencySheet::test_category_pills_filter_phrases()
PASS   : tp_qml::PortEmergencySheet::test_copy_rows_show_the_copied_toast()
PASS   : tp_qml::PortEmergencySheet::test_scrim_tap_dismisses()
Totals: 122 passed, 0 failed, 0 skipped, 0 blacklisted, 5264ms
100% tests passed, 0 tests failed out of 1                  (tst_qml_client)
```

## Notes

- Qt 6.11.1 is on this machine (`/home/kelby/Qt/6.11.1/gcc_arm64`); the
  client tests were built with Ninja into `/tmp/opencode/build-drain-tp2`
  and only `tst_qml_client` was run for the red/green pair (plus
  `tst_port_emergency_vm` once as a no-regression check).
- Word budget: `CHROME_BUDGET` stays 24 and the gate passes —
  `at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)` / `PASS word-budget`.
  `client/tools/word_budget_check.py` was not edited: `client/qml/emergency/`
  is not scanned (same rule as `capture/`), and the sheet adds zero literals
  anyway.
- Host tests: none added; `tools/verify.ps1` untouched (the new test is a
  client QML test, not under `host/tests`).
- Not touched: `PortsScreen.qml`, `TodayScreen.qml`, `MemoriesScreen.qml`
  (TP-3's scope), Claude.md gate numbers, any publish path. No adb, nothing
  at :8091.
- No PR opened; master untouched; no APK published.

## Pushed

`fix/drain-client-1008` at `fb03eff` pushed to origin.

FLEET_DONE
