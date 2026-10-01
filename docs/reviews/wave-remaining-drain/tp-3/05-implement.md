# TP-3 Implementation — Wire Ports/Today entry to PortEmergencySheet

Started implementation of TP-3 per Brief 23 PR3: wiring entry points from the Ports and Today screens to PortEmergencySheet, gated on a clean TP-2 code review (majors would block this wave). This report will be updated continuously with evidence as TDD progresses.

## Blocker: dependency gate failed — TP-2 review has Majors

Status: **BLOCKED — TP-3 not started, no code written.**

The dependency gate (`docs/reviews/wave-remaining-drain/tp-2/06-code-review.md`) reads **FAIL** with four Majors and verdict "Not landable". No stage-5 re-run has landed since: I verified the tree on branch `tp-2-emergency-sheet` and all four Majors are still live.

### Evidence, Major by Major

- **M1 — `PortEmergencySheet.qml` still missing.** `client/qml/emergency/` contains only `PhraseCardDelegate.qml`. `client/CMakeLists.txt:186` still lists the missing file in `QML_FILES`, so the client cannot configure, and `client/tests/qml/tst_port_emergency_sheet.qml:38-42` still instantiates an unresolved type. The entire TP-2 deliverable is absent.
- **M2 — wrong-module registration still present.** `PortEmergencyViewModel.cpp` is still in the `qt_add_library(TripPlannerClient)` source list (`client/CMakeLists.txt:22`) and was never moved into `qt_add_library(TripPlannerPorts)` (lines 87-89). `EmergencyPort` therefore still registers under `TripPlanner.Skin`, not `TripPlanner.Ports`.
- **M3 — working tree still contaminated.** `git status` on `tp-2-emergency-sheet` still shows the out-of-scope Brief-20 set: `host/pb_hooks/{collection_rules,delete_outcomes,synced_collections_pack}.js`, `host/pb_migrations/{020_phase1_schema,022_intown}.js`, four `host/tests/**` files, `host/tools/ops-occasions-artwork.ps1`, `kit/data/sync_collections/packs/2026.09.1.json`, and `tools/verify.ps1` — the file the TP-2 plan forbids touching.
- **M4 — planned tests still missing.** Only `tst_port_emergency_sheet.qml` exists under `client/tests/qml/`; no copy/toast, dismiss, or five-skin sweep coverage has been added since the review.

### Consequence for TP-3

TP-3's job is to wire Ports and Today to `PortEmergencySheet` — a component that does not exist. Wiring entry points to a missing sheet cannot be test-driven, and any attempt would either build on the broken M1/M2 registration (sheet unreachable from `TripPlanner.Ports`) or require duplicating TP-2's scope. Per the gate rule ("if that review has majors, stop and record blocker"), implementation stops here.

### What unblocks TP-3

1. Complete the TP-2 stage-5 re-run: write `client/qml/emergency/PortEmergencySheet.qml` per the TP-2 plan §Scope (M1), move `PortEmergencyViewModel.cpp` into `qt_add_library(TripPlannerPorts)` (M2), add the missing copy/toast, dismiss, and skin-sweep tests (M4).
2. Commit TP-2 scoped to `client/` only (M3) — the host/ and `tools/verify.ps1` edits belong to the Brief-20 lane, not this wave.
3. Re-run the TP-2 review to a clean verdict; TP-3 can then start against a real sheet.
