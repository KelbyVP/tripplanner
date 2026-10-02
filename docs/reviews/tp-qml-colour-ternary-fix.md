# Fix report: tp-qml-colour-ternary

Fixer pass for this wave ticket. I read `docs/reviews/tp-qml-colour-ternary-review.md` (verdict DO-NOT-SHIP, blockers B-1/B-2/B-3) and triaged every one against the tree the implement branch was cut from, `origin/master` (`18004f0f`). I made **no code change**. The one actionable blocker (B-3) does not reproduce: the raw-token ternaries it names were already converted, and the sweep that should catch them already exists, both via commit `b7c723f4` ("D-8: the QML half of the one-colour-owner rule was prose, and ten sites used it"), which is already merged into `origin/master`. The review's own remediation, applied literally, would be a regression and would force an edit to a file this ticket's guardrails forbid.

## What I checked, and what I found

- `origin/master` = `18004f0f`. `git merge-base --is-ancestor b7c723f4 origin/master` → **yes**. The D-8 commit that added sweep step 1f2 and converted the ten raw-token sites is in the base.
- The sweep (`tools/verify-ui.ps1` step 1f2, "one-colour-owner qml-state") **is present at `origin/master`** (lines 289–345). It reads the raw-role list out of `kit/SkinCatalogue.h` and fails closed if the header stops parsing or yields fewer than 10 roles.
- I reproduced step 1f2's exact logic in Python against the `origin/master` tree (same 15-role read, same branch regex, same comment-blanking, same tests-exclusion):
  - Raw roles read from `SkinCatalogue.h`: 15 (`kraft, card, frame, ink, muted, penRed, stampFill, navy, rule, tape, grainLight, grainDark, ok, warn, alert`).
  - Raw-token ternaries flagged in the tree: **0**.
  - Synthetic `nav.dark ? Skin.navy : Skin.kraft`: **caught** — the sweep does catch a raw-token ternary.
- `git grep '\? Skin\.(15 raw tokens)' origin/master -- '*.qml'` (non-test): **no matches** anywhere, including `features/`.
- The 54 `? Skin.X : Skin.Y` ternaries that do exist are all over **named-state** properties (`navGround(Dark)`, `frameInk(Dark)`, `shellSurround(Phone)`, `tabChoiceOn/Off`, `routePinFinal/Way`, `cameraChoiceOn/Off`, …), not over the 15 raw tokens.

## The review's "nine live sites" are the already-converted form

The review cites `JillBottomNav.qml:15-16,40-41`, `PersistentFrame.qml:22-24`, `AppFrame.qml:139,151,153` (actual lines 140/152/154), `TravelItemSection.qml:39,58`, `TravelItemSheet.qml:164,168,183,187,224,231,290,301`, `FlightRouteMap.qml:214,224`, `CameraView.qml` (actual lines 123/135/247/259 at `origin/master`), `SettingsScreen.qml:71,80`, and `OnboardingOverlay.qml:116-117`. Every cited line that exists at `origin/master` holds the **post-D-8 converted form**, e.g. `nav.dark ? Skin.navGroundDark : Skin.navGround`. Those are named states, not raw tokens. Three further checks pin the classification down:

1. **The sweep's own rule permits them.** `verify-ui.ps1` step 1f2 (line ~306–310): "A branch that is a bare `Skin.<rawRole>` is the defect; a named state, a number or a geometry value is not - a screen may still ask which state it is in, it may not name the token."
2. **SkinController.h documents them as the intended replacement.** Lines 63–67 (defect D-8): "Ten QML sites composed a colour from a state with a ternary over two RAW roles ... These are the states those sites now name."
3. **The D-8 commit says so too.** Its message: "a named state, a number or a geometry value is not [the defect] ... the shipped JillBottomNav tabColor binding over four named states keeps passing."

Two citations in the review point at things that do not exist at `origin/master`: `client/qml/SettingsScreen.qml` (added by `bb404a47` on an unmerged branch, not in `origin/master`; not this ticket's file) and the `CameraView.qml` line numbers (pre-conversion positions from the D-8 diff hunk headers, now 123/135/247/259).

## Blocker disposition

- **B-1 (empty deliverable)** and **B-2 (predecessor report is a plan, not a result)** are meta-findings about the `tp-qml-colour-ternary-implement` branch being byte-identical to `master`. There is nothing to apply in code: this fix report is the result, and it supersedes the three-line plan at `tp-qml-colour-ternary-implement.md`.
- **B-3 (live raw-token ternary sites remain)** does not reproduce at `origin/master`. No raw-token ternary exists anywhere in the tree; the sweep already catches the shape; the cited sites are the blessed named-state form. No behavior change is warranted, so no failing test is required.

## Why the review's remediation is not applicable

The review's "Why the sites survive the sweep" section concludes that "the role list is the full raw-token set of the Skin object" — i.e. the sweep should ban ternaries over **any** `Q_PROPERTY(QColor …)` on `client/SkinController.h`, and the nine sites should be converted off their ternaries. Applied literally, this would:

1. **Re-ban the correct form.** The 54 named-state ternaries (including all the review's "nine sites") would become gate failures. That directly contradicts step 1f2's documented rule and the D-8 design: a screen may ask *which state it is in* via a ternary over named states; it may not *name the raw token*.
2. **Force a banned replacement.** The only way to remove a `cond ? Skin.stateA : Skin.stateB` ternary without reintroducing a raw-token pick is a function call (`Skin.stateFor(cond)`), which step 1h ("one-colour-owner qml-call") explicitly bans: a colour must never reach QML as a function because a binding that calls one records no dependency on `skinChanged` and stops repainting on Ctrl+T.
3. **Edit a forbidden file.** `client/qml/capture/CameraView.qml` is among the "nine sites," and this ticket's guardrails forbid editing camera files. The D-8 conversion of CameraView's four sites is already in `origin/master`; there is nothing left to do there.

## Out-of-scope observation (not acted on)

While mapping the cited sites I found that `Skin.penBlue` is referenced three times in `client/qml/onboarding/OnboardingOverlay.qml` (lines 117, 172, 193 at `origin/master`) but is **not defined** on `SkinController` at `origin/master` — a dangling property reference, a different defect class than B-8. It is not a raw-token ternary, it is not caught by or relevant to the colour sweep, and choosing a replacement token would be an un-specified behavior change. Left to the owner of the onboarding screen; no change made here.

## Conclusion

No code change. The tree at `origin/master` already satisfies B-8's actual requirement: the sweep catches ternaries over the 15 raw `SkinTokens` roles (step 1f2, added in `b7c723f4`), and no such ternary remains in any non-test QML under `app/qml`, `client/qml`, or `features`. The DO-NOT-SHIP blockers rest on a misclassification of the named-state ternaries — the form the sweep's own rule and the D-8 commit explicitly bless — as "live raw-token ternary sites." Applying the review's literal remediation would regress the gate and breach the ticket's guardrails. Recommend the review be re-cut against `origin/master` or closed as a false positive.
