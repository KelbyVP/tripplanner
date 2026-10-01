# tp-qml-colour-ternary — review

**Verdict: DO-NOT-SHIP.** The implement branch `tp-qml-colour-ternary-implement` (head `18004f0f`) is byte-identical to `master`: `git log master..tp-qml-colour-ternary-implement` is empty, `git diff master..tp-qml-colour-ternary-implement` is empty, and the worktree `_work/wt-qml-colour-ternary` is clean with no uncommitted or untracked changes. The branch therefore contains none of the ticket's deliverables (no failing test, no sweep fix, no site conversion), and the predecessor report at `docs/reviews/tp-qml-colour-ternary-implement.md` is a three-line plan stub, not a completed result.

## Predecessor input

`docs/reviews/tp-qml-colour-ternary-implement.md` is present (not missing), so this review proceeds past the stop gate. It is not a result: it is one paragraph stating intent ("Plan: failing test first, then fix the sweep to catch `cond ? TOKEN_A : TOKEN_B` forms, then convert the nine live sites"). It records no failing-test runner output, no sweep change, no list of the converted sites, no gate output, and no commit hash. The stated plan was not executed.

## Branch forensics

- `git rev-parse master` == `git rev-parse tp-qml-colour-ternary-implement` == `18004f0f`.
- `git log --oneline master..tp-qml-colour-ternary-implement` → (no commits).
- `git diff master..tp-qml-colour-ternary-implement` → (no output).
- `git -C _work/wt-qml-colour-ternary status --porcelain` → (clean); no untracked files.
- `git reflog tp-qml-colour-ternary-implement` → single entry, `branch: Created from origin/master`; the branch never advanced.
- `git log --all --oneline --grep=colour` / `--grep=ternary` → no matching commit anywhere.

Conclusion: no commit and no working-tree change was ever produced for this ticket.

## Focus items

1. **Sweep catches ternaries over raw tokens — NOT SATISFIED.** `tools/verify-ui.ps1` step 1f2 (`one-colour-owner qml-state`, lines ~306–345) is unchanged on the branch; no commit touches it. The banned-role list it reads from `kit/SkinCatalogue.h` still yields only the fifteen `QColor` members (`kraft, card, frame, ink, muted, penRed, stampFill, navy, rule, tape, grainLight, grainDark, ok, warn, alert`).
2. **All nine live sites converted — NOT SATISFIED.** No `.qml` file changed. The live raw-token ternary sites named in B-8 remain in the tree, e.g. `app/qml/components/JillBottomNav.qml:15-16,40-41`, `app/qml/components/PersistentFrame.qml:22-24`, `app/qml/AppFrame.qml:139,151,153`, `app/qml/components/TravelItemSection.qml:39,58`, `client/qml/travel/TravelItemSheet.qml:164,168,183,187,224,231,290,301`, `client/qml/travel/FlightRouteMap.qml:214,224`, `client/qml/capture/CameraView.qml:49,61,80,92`, `client/qml/SettingsScreen.qml:71,80`, `client/qml/onboarding/OnboardingOverlay.qml:116-117`.
3. **No unrelated QML touched — VACUOUSLY TRUE.** No QML (or any other) file was touched; this is true only because nothing was done.

## Why the sites survive the sweep (context for the implementer)

The raw-token ternaries above survive step 1f2 not because the ternary *shape* is uncaught, but because step 1f2's banned-role list is read from `kit/SkinCatalogue.h` (fifteen `QColor` members: `kraft, card, frame, ink, muted, penRed, stampFill, navy, rule, tape, grainLight, grainDark, ok, warn, alert`). The live sites instead use tokens exposed on the `Skin` singleton from `client/SkinController.h`'s `Q_PROPERTY(QColor …)` set — `frameInk/Dark`, `shellSurround(Phone)`, `shellEdge(Phone)`, `navGround/Dark`, `navEdge/Dark`, `navSelected(Unselected)Dark`, `tabChoiceOn(Off)Text`, `routePinFinal(Way)Dot`, `cameraChoiceOn/Off`, `actionButtonOn(Off)Text`, `penBlue`, … — none of which appear in `SkinCatalogue.h`. So even a shape-correct ternary scan would not flag these sites unless the role list is the full raw-token set of the `Skin` object. Any rework should point the sweep's role source at the complete raw-token surface (or reconcile `SkinCatalogue.h` against `SkinController.h`) before relying on it.

## Blocking findings

- **B-1 (blocker): empty deliverable.** `tp-qml-colour-ternary-implement` has no commit and no working-tree change relative to `master` (`18004f0f`). None of the ticket's three deliverables — failing test, sweep fix, site conversion — is present. There is nothing to merge.
- **B-2 (blocker): predecessor report is a plan, not a result.** `tp-qml-colour-ternary-implement.md` contains only the stated plan; it records no failing-test output, no sweep diff, no converted-site list, no gate result, no commit. It cannot be used to verify any focus item.
- **B-3 (blocker): live raw-token ternary sites remain.** The B-8 defect persists in the tree (e.g. `JillBottomNav.qml:15,16,40,41`, `PersistentFrame.qml:22,23,24`, `AppFrame.qml:139,151,153`). Until the sweep catches these shapes *and* the sites are converted, the gate still passes while the split remains.

## Ship line

DO-NOT-SHIP.
