# TP-2 Code Review (Wave stage 6)

This review examines the TP-2 implementation against the implement report at `docs/reviews/wave-remaining-drain/tp-2/05-implement.md` and the branch diff, focusing on access accidents (private members, stray globals), diary integrity, network confinement, word-budget compliance, and missing test coverage. Findings are graded as Major (must fix) or Nit (optional). This file will be updated as the review progresses.

## Summary and verdict

**FAIL as measured.** The TP-2 working tree (branch `tp-2-emergency-sheet`, currently identical to base `tp-1-viewmodel-phrases` — all work is uncommitted) delivers a correct `PhraseCardDelegate.qml`, a correct `create()` singleton factory, and a test file with accurate data assertions, but the central deliverable — `client/qml/emergency/PortEmergencySheet.qml` — **does not exist**, while `client/CMakeLists.txt:186` lists it in `QML_FILES` and the test instantiates it. The build cannot configure, and the test suite cannot pass. On top of that, the ViewModel singleton registers into the **wrong QML module** (an access accident), the working tree is contaminated with out-of-scope Brief-20 host changes the plan explicitly forbids touching, and two of the plan's six tests are missing. Diary integrity, network confinement, and the word budget all pass. Four Majors, five nits, below.

## Majors

### M1. MAJOR — `PortEmergencySheet.qml` does not exist; the build is broken and the deliverable is absent

`client/qml/emergency/` contains only `PhraseCardDelegate.qml`. Yet:

- `client/CMakeLists.txt:186` adds `qml/emergency/PortEmergencySheet.qml` to `qt_add_qml_module(TripPlannerPorts ...)`. `qt_add_qml_module` fails on a missing `QML_FILES` entry, so the client cannot even configure.
- `client/tests/qml/tst_port_emergency_sheet.qml:38-42` declares a `Component` wrapping `PortEmergencySheet`; every test that calls `createTemporaryObject(sheetType, ...)` fails with an unresolved type.

`PhraseCardDelegate.qml` is therefore dead code today — no consumer exists. The implement report itself (`05-implement.md`) still reads `Status: IN PROGRESS` and ends mid-tool-call, which is consistent with what the tree shows: stage 5 did not finish. Fix: write the sheet per the plan §Scope (modal bottom sheet, app-spec §2.5 scrim, 56 dp `Skin.penRed` call button with `dialNumber(localEmergencyNumber)`, pill filter bar `All/Emergency/Directions/Dining/Numbers`, 800 ms copy toast, ListView of `PhraseCardDelegate`).

### M2. MAJOR — `EmergencyPort` registers into `TripPlanner.Skin`, not `TripPlanner.Ports` (access accident)

`PortEmergencyViewModel.cpp` is still a source of `qt_add_library(TripPlannerClient)` (`client/CMakeLists.txt:22`). With `QML_NAMED_ELEMENT(EmergencyPort)` + `QML_SINGLETON` on the class, the type is registered under the module URI of the target that compiles it — and `qt_add_qml_module(TripPlannerClient ...)` is `URI TripPlanner.Skin` (`client/CMakeLists.txt:160-161`). The in-repo pattern proves the mechanism: `SkinController` → `Skin`, `FrameViewModel` → `Chrome`, `CaptureController`/`ScanSession` — all live in TripPlannerClient and all resolve under `import TripPlanner.Skin`. Only classes whose `.cpp` sits in their own module target resolve in that module (`PortsViewModel.cpp` in TripPlannerPorts → `Ports` under `TripPlanner.Ports`).

The plan (`travel-spec-brief23-tp2.md:87-97`) and spec review finding 2 both instructed: add `PortEmergencyViewModel.cpp` to `qt_add_library(TripPlannerPorts STATIC PortsViewModel.cpp ...)`. That was not done — the CMakeLists diff only adds the two QML files.

Consequences:

- The contract stated by the test's own comment (lines 6-7: "The sheet is registered under TripPlanner.Ports with the ViewModel exposed as the EmergencyPort singleton") is false. `import TripPlanner.Ports` does not expose `EmergencyPort`.
- The test only resolves the singleton because it incidentally imports `TripPlanner.Skin` (line 3) — an otherwise-unused import that is load-bearing and masks the accident. The future sheet, living in the `TripPlanner.Ports` module, would need a `TripPlanner.Skin` import to see `EmergencyPort` — a wrong-module dependency baked into the design.
- Note the plan contains a self-contradiction here (line 96-97: "add ... to qt_add_library(TripPlannerPorts ...)" vs "PortEmergencyViewModel.cpp stays in the client lib (no double-compile)"). The implementer followed neither half. The correct reading is MOVE (remove from TripPlannerClient's list, add to TripPlannerPorts's); leaving it in both would double-compile the translation unit.

Fix: move the `.cpp` from `TripPlannerClient`'s source list (line 22) into `qt_add_library(TripPlannerPorts)` (lines 87-89), then drop the now-unneeded `import TripPlanner.Skin` from the test. `TripPlannerPorts` already links `TripPlannerClient` PUBLIC (line 92), so `PortAgentDirectory`/`PortPhrasebookService` remain reachable.

### M3. MAJOR — Working tree contaminated with out-of-scope Brief-20 host changes; a naive commit sweeps them onto TP-2

`git status` on `tp-2-emergency-sheet` shows 17 modified files plus untracked files, and most of them are not TP-2: `host/pb_hooks/{collection_rules,delete_outcomes,synced_collections_pack}.js`, `host/pb_migrations/{020_phase1_schema,022_intown}.js`, untracked `host/pb_migrations/023_trip_items.js`, five `host/tests/**` files, `host/tools/ops-occasions-artwork.ps1`, `kit/data/sync_collections/packs/2026.09.1.json`, and `tools/verify.ps1` — all Brief-20 / in-town work, none of it the emergency sheet.

The plan's stop conditions (travel-spec-brief23-tp2.md:164) say verbatim: "Do not touch `tools/verify.ps1`" — and `tools/verify.ps1` is modified in this tree. The plan also names `client/CMakeLists.txt` as "the only shared file".

The TP-2 commit must be scoped to exactly: `client/CMakeLists.txt`, `client/PortEmergencyViewModel.{h,cpp}`, `client/qml/emergency/`, `client/tests/qml/tst_port_emergency_sheet.qml`. Anything else must not be staged. (These host edits may predate TP-2 or belong to a concurrent lane — either way they are not TP-2's to commit, and per the wave's branch discipline they belong to the Brief-20 branch and its own review lane. This review does not assess them beyond scope.)

### M4. MAJOR — Missing planned tests: copy/toast, dismiss, five-skin sweep

The plan's test list (travel-spec-brief23-tp2.md:114-129) specifies six tests. The file implements four:

1. `test_selectPort_setsTitle` — present, data assertions verified against `PortAgentDirectory.cpp:23-24` (Barcelona → "BCN Port Agency", "112"). Correct.
2. `test_callButton_visibleAndSized` — present, but unrunnable until M1 lands (instantiates the missing sheet).
3. `test_categoryPills_filterPhrases` — present, unrunnable until M1 lands.
4. `test_addressAndNumberCopy_toast` — **absent.** Nothing exercises `copyAddress()`/`copyNumber()`, the `addressCopied`/`numberCopied` signals, or the 800 ms toast.
5. `test_sheet_dismiss` — **absent.** No scrim-tap or drag-dismiss coverage at all.
6. Self-hosting smoke ("the sheet type is creatable") — weakly implied by test 2's `createTemporaryObject`, not asserted on its own.

Also missing: the plan's §Five-skin notes demand a `TpPropertySweep` skin sweep ("the today test already does this") so all five skins paint without contrast errors. Nothing of the sort exists in the new test. Together with M1, the whole suite is red today; even after the sheet lands, tests 4/5 and the skin sweep must be written or the TP-2 done-when is unmet.

## Passes (attacked, held)

### Diary integrity — PASS

No diary surface is touched. TP-2 writes nothing anywhere: no store, no `Today` binding, no `isLandDay` invention, no `PortsScreen` row wiring (correctly deferred to TP-3 per plan §Scope and spec-review nit 6). The test file's comment states the negative scope explicitly ("no diary entry point — that wiring is TP-3") and keeps it. `PortEmergencyViewModel.h:15-16` documents the model as "offline by construction: no network, no database — both services are static, compiled-in facts", and the code matches: `selectPort`/`phrases()` are pure in-memory reads over `PortAgentDirectory` and `PortPhrasebookService`. The fake-diary trap the wave was warned about is avoided.

### Network confinement — PASS

No network type appears anywhere in the new or changed client code: no `XMLHttpRequest`, no remote `Loader`, no `WebSocket`, no `http`. The only URL dispatch is the pre-existing TP-1 `dialNumber` (`PortEmergencyViewModel.cpp:107-119`), which hands `tel:` to the platform dialer via `QDesktopServices` — an OS handoff, not an app-level network call, with a clipboard fallback so a failed dial never fails silently. Enforcement is also structural: `tp_forbid_network(TripPlannerClient)` (`client/CMakeLists.txt:85`) and `tp_forbid_network(TripPlannerPorts)` (line 95) forbid network libraries at link time for both targets the TP-2 code lives in. The sheet joins a link-level network-forbidden module.

### Word budget — PASS (zero impact, verified against the gate)

`client/tools/word_budget_check.py:51-53` scans only top-level `client/qml/*.qml` (`_client_qml.glob("*.qml")`, non-recursive); `client/qml/emergency/` is excluded, same rule as `capture/`. Confirmed: no top-level `client/qml/*.qml` is modified in this diff, `word_budget_check.py` is untouched, `CHROME_BUDGET = 24` (line 25) is unchanged. The plan's "zero" measurement holds exactly. The brief-23-vs-gate 23/24 discrepancy remains TP-3's concern, as the plan says.

## Nits

1. **NIT — the load-bearing incidental import.** `import TripPlanner.Skin` in the test (line 3) is what makes `EmergencyPort` resolve today (see M2). It is never otherwise used. After the M2 fix it becomes genuinely dead and must be removed, or the next reader will repeat the accident.
2. **NIT — singleton lifetime details.** `create()` (`PortEmergencyViewModel.cpp:54-61`) uses a function-local static pointer — fine on the GUI thread where QML creates singletons, and the nullptr-parent + `CppOwnership` pairing matches Qt's documented pattern (GC-proof; intentional process-lifetime leak). A plain `static PortEmergencyViewModel instance; return &instance;` would be simpler and thread-safe. The header includes `<QQmlEngine>`/`<QJSEngine>` (PortEmergencyViewModel.h:7-8) where forward declarations would do — the includes belong in the `.cpp`.
3. **NIT — test-state coupling through the singleton.** All four tests share one process-wide instance. Safe today only because `selectPort` resets `selectedCategory` on port change (`PortEmergencyViewModel.cpp:71-76`); a future test that sets a category without switching ports leaks state into its neighbors. Worth one ordering comment.
4. **NIT — delegate sizing by parent.** `PhraseCardDelegate.qml:14` sizes via `width: parent ? parent.width : 0`. Works inside a ListView's contentItem, but the file's own `pragma ComponentBehavior: Bound` + `required property` discipline argues for a required `width` (or `anchors.fill: parent` at the use site) over an implicit parent contract. The mixed hard-coded `12`/`20` dp geometry alongside `Theme.sp()` type sizes is fine (colors are all `Skin.*`), just note the two systems.
5. **NIT — implement report truncation.** `05-implement.md` ends mid-tool-call with `Status: IN PROGRESS`. Whatever the cause, stage 5's own record is incomplete; stage 6's verdict above measures the tree, not the report. Re-run stage 5 to completion (M1, M2, M4), then commit scoped to `client/` only (M3).

## Verdict

Four Majors: one blocker (M1, missing sheet), one registration accident (M2, wrong module), one scope violation (M3, contaminated tree), one coverage gap (M4, missing tests). The parts that exist are genuinely good — the delegate matches Brief 23 K8 exactly, the test data assertions are verified against the directory, the harness decision (no CMake test change; `tp_add_qml_test` glob) was executed correctly per the spec review, and diary/network/budget all pass by construction and by link-level enforcement. Not landable. Fix M1+M2+M4 in a completed stage-5 pass, commit scoped to `client/` per M3, then re-review.
