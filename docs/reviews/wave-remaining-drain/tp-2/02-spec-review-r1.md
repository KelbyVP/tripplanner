# TP-2 Spec Review (Wave stage 2) — Port emergency sheet QML

Scope: `docs/design-brief-23-port-emergency-phrasebook.md` (Brief 23, PR 2 QML) reviewed against `docs/reviews/travel-spec-brief23-tp2.md` (the execute-ready PR plan for TP-2) and `docs/reviews/wave-remaining-drain/00-inventory.md`. This is an adversarial spec review of the **plan**, not the brief. It grades each requested finding major vs nit.

## Summary

The plan `travel-spec-brief23-tp2.md` is largely sound: it correctly measures the TP-1/#70 serial dependency, correctly identifies and scopes the QML registration gap, handles the word budget correctly (zero, with the 23-vs-24 budget discrepancy flagged), and avoids the fake-diary trap by keeping TP-2 scope to the sheet alone. It contains **one MAJOR factual error** about the QML test harness that would misdirect an implementer, plus nits (missing crisp done-when, minor coupling notes). Bottom line: correct plan with one real hole to patch before execution.

## Findings (graded)

### 1. MAJOR — Test harness is mis-measured; `client/tests/qml/` EXISTS

The plan (travel-spec-brief23-tp2.md:130-134) claims `client/tests/qml/` does not exist and says "If no QML-test harness exists under `client/tests/`, TP-2 files the plan to add a minimal one."

Both halves of that are factually wrong:

- `client/tests/qml/` **exists** with 10 QML tests including `tst_ports_screen.qml`, `tst_intown_screen.qml`, `tst_memories_screen.qml`, `tst_pack_screen.qml`, etc.
- `client/tests/CMakeLists.txt:239` registers `tp_add_qml_test(tst_qml_client SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/qml" ...)`, which globs every `*.qml` in that directory into a single test target linked against `TripPlannerPortsplugin` and the rest.

Consequence: adding `tst_port_emergency_sheet.qml` to the existing `client/tests/qml/` directory requires **no CMakeLists change at all** — it is auto-picked-up. The plan's own "add a minimal harness" contingency is dead weight and contradicts the plan's own "measure" discipline (it measured 13 files / +726 on #70 but did not measure `client/tests/qml/`, a factual gap). This is the strongest finding in the review: a plan whose entire test section is built on an incorrect premise, though the correct action (add one file) is trivial.

### 2. MAJOR but correctly handled — QML registration gap (no change required to plan)

The plan correctly identifies that #70 compiled the ViewModel into the static client lib without `QML_NAMED_ELEMENT`/`QML_SINGLETON`/`create()`, leaving it unreachable from QML, and that this is a genuine gap between #70's delivery and the brief's PR 1 ("register QML types"). The fix is named: add `.cpp` to `qt_add_library(TripPlannerPorts ...)` (client/CMakeLists.txt:87-94 confirmed links `Qt6::Qml/Quick`), add `QML_NAMED_ELEMENT(EmergencyPort)` + `QML_SINGLETON` + factory to the header, and let the existing `qt_add_qml_module(TripPlannerPorts)` (URI `TripPlanner.Ports`, client/CMakeLists.txt:178) pick it up. No new module needed. Good. Only nuance: the plan must ensure it lands cleanly with the solo rule — it already names this. Grade MAJOR-in-substance, but the plan already owns it, so no change required. Reported for completeness.

### 3. Correctly handled — Serial dependency on TP-1/#70 (no plan change)

The plan proves TP-2 cannot build/run until #70 lands: the ViewModel and 10-port phrase data exist only inside #70 (and the local branch), not on master, and the inventory confirms TP-2 = BLOCKED on TP-1 landing (00-inventory.md:16, 104). It also correctly stacks the client/CMakeLists.txt solo rule with TP-6. This is a genuine hard gate, not a soft one — the first failing test cannot even be written against master because the ViewModel symbol is absent. Grade MAJOR, correctly mitigated; no change required.

### 4. Word-budget — correct (nit: budget constant doc mismatch)

Plan says zero chrome words because `word_budget_check.py:53` scans only top-level `client/qml/*.qml`, and `emergency/` is excluded (same rule as `capture/`). Confirmed against the actual script: `CHROME_BUDGET = 24` (script line 25), so the plan's flag that the brief's `23` is a doc error is accurate. Registering `Today.*` in `ALLOWED` correctly belongs to TP-3, not TP-2. Nit: the plan could note the sheet is excluded so no one re-introduces a scanned bind later — but that is TP-3's job. No change required.

### 5. MAJOR-ish? missing done-when — NIT (plan has stop-conditions but no crisp "done when")

The plan lists failing tests and stop conditions but never states a single crisp "done when." A reviewer should demand: "done when all 6 sheet tests pass, all five skins paint under `TpPropertySweep`, full ctest has no new failures, and `client/CMakeLists.txt` is the only shared file touched." Because the plan's tests cover the sheet and skins are swept via the today-test pattern, this is largely inferable. Nit, but worth stating — the plan's own "succeed when" is absent and the sheet has no standalone entry point to assert.

### 6. NIT — fake diary risk avoided, but should be stated as an explicit negative

The plan correctly excludes the `TodayScreen.qml` ashore chip and `PortsScreen.qml` row wiring from TP-2 (they are PR 3 / TP-3), and moves the open-on-entry integration test to TP-3, leaving a self-hosting "type is creatable" smoke test. So it does not fake a diary chip. Good. The only residual risk: the sheet's self-hosting test must not invent a synthetic `isLandDay`/port header to make the smoke test pass. State this negative scope explicitly in the done-when. Nit.

### 7. NIT — delegate/registration coupling not cross-checked

The plan names `PortEmergencySheet.qml` and `PhraseCardDelegate.qml` as two new files but the "register resources" step in the brief (PR 2) lists only the sheet's registration; the plan adds both to `TripPlanner.Ports` QML_FILES. That is consistent. One coupling worth checking at execution: the delegate must be resolvable from within the sheet's `Repeater`/`ListView` without a separate type registration if placed in the same directory and module. Non-blocking.

## Verdict

Patch the one MAJOR (drop the "no harness" contingency; add `tst_port_emergency_sheet.qml` to existing `client/tests/qml/`, auto-picked-up by `tst_qml_client`) and add a one-line done-when. Everything else stands. No re-scope, no refile. The serial block on TP-1/#70 and the shared `client/CMakeLists.txt` solo rule are correctly documented; TP-2 remains blocked on TP-1 landing per the inventory.
