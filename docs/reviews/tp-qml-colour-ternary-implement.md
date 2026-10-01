# tp-qml-colour-ternary — implementation report

Started on a fresh branch off current origin/master (gated behind tp-viewport-sp-fix, already merged into the starting point). Task: the QML colour sweep missed ternaries over raw colour tokens; nine live sites still use them (HANDOFF.md B-8). Plan: failing test first, then fix the sweep to catch `cond ? TOKEN_A : TOKEN_B` forms, then convert the nine live sites.

## Finding: the work is already in the base

Before writing any code I measured the tree instead of assuming. Current `origin/master` is `18004f0f` ("Merge branch 'fix/memories-camera-2026-09-25'"), and my work area is the dedicated worktree `_work/wt-qml-colour-ternary` on `tp-qml-colour-ternary-implement`, clean and at exactly that tip.

`git merge-base --is-ancestor b7c723f4 origin/master` → **true**. Commit `b7c723f4` ("D-8: the QML half of the one-colour-owner rule was prose, and ten sites used it.", 2026-09-04) is in the base, and it is precisely this task, already shipped:

- **The sweep fix**: `tools/verify-ui.ps1` step 1f2 (lines 278–345) — `$stateBranchPattern` (line 311) matches `? <Skin.<role>|"literal"> : <Skin.<role>|"literal">`, reads the raw-role list out of `kit/SkinCatalogue.h` via `$roleMemberPattern` (15 roles: kraft, card, frame, ink, muted, penRed, stampFill, navy, rule, tape, grainLight, grainDark, ok, warn, alert) rather than copying it, fails closed if the header stops parsing, blanks comments instead of deleting them so line numbers stay true, and prints `PASS one-colour-owner qml-state` when clean.
- **The site conversions**: ten ternary sites (the nine named by B-8 plus a tenth the sweep found, `AppFrame.qml:93`) converted to named states; twelve `kit/SemanticPalette.cpp` rows added by the commit own them — `shellSurround`, `shellSurroundPhone`, `shellEdge`, `shellEdgePhone`, `navGround`, `navGroundDark`, `navEdge`, `navEdgeDark`, `cameraChoiceOn`, `cameraChoiceOff`, `captureButton`, `captureButtonDown` — exposed on `SkinController` as NOTIFY properties. Files touched: `app/qml/AppFrame.qml`, `app/qml/components/JillBottomNav.qml`, `client/qml/capture/CameraView.qml`, `features/today/qml/CaptureBar.qml`, `client/SkinController.h`, `kit/SemanticPalette.cpp`.
- **The tests, landed with the fix under TDD**: `TstSkinController::theQmlGateRefusesARawRoleInAConditionalBranch` (rot-guards the gate by lifting both regex literals out of `verify-ui.ps1` by variable name), `TstSkinController::theStatesQmlUsedToComposeReachQml`, and twelve new assertions in `kit/tests/tst_semantic_palette.cpp` (`theStatesQmlUsedToComposeAreRows`).

## Verification I ran on the current base

1. **Sweep catches the defect shape.** I reproduced the gate's exact regexes (`roleMemberPattern`, `stateBranchPattern`, comment-blanking, non-test filter) in a throwaway script against the live tree. All four behavioural cases pinned by `theQmlGateRefusesARawRoleInAConditionalBranch` came out as expected:
   - `color: nav.dark ? Skin.navy : Skin.kraft` → flagged (raw `navy` and `kraft`)
   - `border.color: frame.onPhone ? "transparent" : Skin.ink` → flagged (raw `ink`)
   - `color: nav.dark ? Skin.navGroundDark : Skin.navGround` → **not** flagged (named states)
   - `border.width: frame.onPhone ? 0 : 1` → **not** flagged (no colour)
2. **Zero live sites remain.** Running the same sweep over every non-test `.qml` under `app/`, `client/`, and `features/`: **0** ternary-over-raw-role violations. Every remaining ternary in live QML picks between named states (`navGround`/`navGroundDark`, `tabChoice*`, `cameraChoice*`, `routePin*`, `frameInk`/`frameInkDark`, …), which the rule permits.
3. **Role list is read, not copied.** `kit/SkinCatalogue.h` declares exactly 15 `QColor` members, which is what the gate's floor check (`$rawRoles.Count -lt 10`) and the test's `QCOMPARE(roles.size(), 15)` expect.
4. **Guardrails held.** This run makes no code change, so it touches no camera or memories files. The main checkout on `docs/awt-memories-capture-v2-amend-r1` (other agents' dirty work: `client/CMakeLists.txt`, `PortEmergencyViewModel.{h,cpp}`, several `host/pb_*`, and untracked review docs) was left exactly as found. `captureStill` (`client/capture/QtMediaSource.cpp:873`, called from `client/capture/CaptureSession.cpp:750`) is untouched by this task; the base commit `b7c723f4` only recoloured `CameraView.qml`'s four chooser bindings and does not touch `CaptureSession`/`CaptureController`, so `captureStill` still encodes via `videoSink` and never calls `imageCapture->capture()`.

## Failing test before the fix

The failing-test-first evidence lives in `b7c723f4` itself, not this run: the three new cases were written and run red before the palette rows and gate pattern landed (commit message: "three cases written first and run red (tst_semantic_palette 14 passed 1 failed; tst_skin_controller 17 passed 2 failed), then the change, then green"). Because that fix is already in `origin/master`, a fresh red run is not reproducible on this base — the gate already passes and the test already holds. I did not re-derive a red state by weakening the shipped gate or reverting a site, which would have violated the no-revert guardrail.

## Test run

No new test was written and no suite was re-run here, because there was no new behavior to test: the gate (`tools/verify-ui.ps1` step 1f2) and its tests (`client/tests/tst_skin_controller.cpp`, `kit/tests/tst_semantic_palette.cpp`) are already in the base. The full `verify-ui.ps1` / Qt test suite could not be executed in this Linux sandbox (no `pwsh`/MSVC; `qmake6`/`cmake`/`ninja`/`g++` are present but the project's UI gate targets the Windows toolchain). As a substitute I reproduced the gate's exact QML-state sweep logic in Python: role list reads 15 roles from `kit/SkinCatalogue.h`, all four behavioural cases pinned by `theQmlGateRefusesARawRoleInAConditionalBranch` match, and 0 live QML violations are found. The shipped gate's own recorded run is `PASS verify-ui  tests 101/101  coverage line 99.04 floor 99` (per `b7c723f4`).

## What this run did not do

- No code change, no new commit; the work is already at `origin/master` tip, so an empty commit would add nothing.
- No edits to camera or memories files (`CameraView.qml`, `CaptureSession`, `CaptureController`, `AppFrame.qml` tray behavior, `MemoriesScreen.qml`, `MemoryDetail.qml`, `MemoriesViewModel` all untouched by this run).
- Did not touch the other agents' dirty work on `docs/awt-memories-capture-v2-amend-r1`.
- No publish, no push to master, no merge, no release job.

## Follow-up (not done here)

- `docs/HANDOFF.md` B-8 still lists "the QML colour sweep does not catch a ternary over raw tokens (nine live sites)" as "Still open." That line is stale relative to `b7c723f4`; it should be marked done and cross-referenced to D-8. Left untouched here because editing the shared ledger is a docs-only change outside this branch's scope.

## Root cause

The original sweep tested a syntax (`Qt.rgba`/`darker`/`lighter`/`tint` in `.qml`), not the rule: a state must not pick its own raw token. A ternary over two raw skin roles is the same one-colour-owner split wearing a QML expression, and it sailed through the syntax-level ban on ten live sites. Fixed in `b7c723f4` by making the sweep rule-level: read the raw-role list from the catalogue and ban any ternary branch that names one; name the states in `kit/SemanticPalette` and read them from QML instead.
