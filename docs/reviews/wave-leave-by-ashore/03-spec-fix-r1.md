# 03 — Spec fix r1 (wave-leave-by-ashore)

This note records the r1 amendments to `01-spec.md` made in response to the adversarial review `02-spec-review-r1.md`, which raised 2 majors and 4 nits. The spec was amended in place; this is a spec-only fix — no product implementation and no PRs. M1 adds the leave-by tests CMakeLists as a RouteMetricsService delete touch point, and M2 names the fresh AppFrame end-to-end pin (file + verify-ui.ps1 run path) and makes it unconditional in done-when 2; the nits fix K-citation numbering, stale 23-of-23 comment references, the tst_hero_chrome path, and the walk-test tally. Per-item detail follows below.

## Changes

**M1 — delete plan now includes `features/leave-by/tests/CMakeLists.txt`.** Work Item 1's plan sentence and touch points now list the removal of the `tst_route_metrics` registration (`tp_add_cpp_test(tst_route_metrics tst_route_metrics.cpp LIBRARIES TripPlannerLeaveBy)`, tests/CMakeLists.txt:21-22) alongside the existing deletions, with a note that leaving the registration behind breaks CMake configure on a missing source file. T1's "where it lives" also lists the tests CMakeLists. Verified in-tree: `features/leave-by/tests/CMakeLists.txt` is 22 lines and registers `tst_route_metrics` exactly as the review described.

**M2 — fresh AppFrame end-to-end pin has a named, unconditional home.** Work Item 2 gained a plan step 5 and a T-table row (T12) naming the pin home: new test functions in `app/tests/qml/tst_shell.qml` — the AppFrame QML test, which already opens `leaveByScreen` through the frame and imports `TripPlanner.LeaveBy` — driving poll → staleness → refusal through the group-feed seam, with the screen-binding seam staying in `app/tests/qml/tst_leave_by_screen.qml`. The pin runs under the `tst_qml_app` ctest target (`app/tests/CMakeLists.txt:57`, `TripPlannerLeaveByplugin` already linked), i.e. inside `verify-ui.ps1`'s fail-closed ctest pass. Done-when 2 and the wave done-when 2 now require the pin unconditionally, not contingent on drift being found. `app/tests/qml/tst_shell.qml` was chosen over the review's example suggestions because it is the tree's actual AppFrame test file (verified: it drives `leaveByOpen`/`leaveByScreen` and `TripPlanner.LeaveBy`), whereas `client/tests/qml/` has no leave-by test and `app/tests/qml/tst_leave_by_screen.qml` instantiates `LeaveByScreen` bare, not via AppFrame.

**N1 — K citations fixed.** Work Item 2 step 4 now cites K11/K23 (the actual Brief 14 fixture/last-good laws) instead of the nonexistent K29 / "Test first" K21.

**N2 — both 23-of-23 sites named; stale arithmetic flagged.** Work Item 3's state-found, plan step 3, and risk 4 now name both comment sites — `LeaveByViewModel.h:256` and `tst_leave_by_view_model.cpp:782` — instead of attributing "two comments" to the header alone, and instruct dropping the test comment's "fails before the gate does" rationale (the gate fires on `total > CHROME_BUDGET` at `word_budget_check.py:276`, so exactly 24 passes) while keeping the no-literal assertions.

**N3 — tst_hero_chrome path corrected.** Work Item 3's touch points now read `features/today/tests/tst_hero_chrome.cpp` (registered in `features/today/tests/CMakeLists.txt:11`), noting `kit/tests/` holds `tst_frame_chrome.cpp`, a different pin.

**N4 — walk-test tally corrected to 15.** Work Item 4's state-found and T10 now say 15 `host/tests/walk/*` tests, matching the parenthetical enumeration and `verify.ps1:426-440`.

## Verification

Post-edit grep of `01-spec.md` finds no `K21/K29`, no `kit/tests/tst_hero`, no "runs 14", no "14 host walk", no "two comments" claim, and no "fix the stale 23-of-23 comments in `LeaveByViewModel.h`" remnant. The pin-home claims were checked against the tree: `features/leave-by/tests/CMakeLists.txt:21-22` (M1), `app/tests/CMakeLists.txt:57-63` (`tst_qml_app` with `TripPlannerLeaveByplugin`), `app/tests/qml/tst_shell.qml` (AppFrame + LeaveBy imports), and `verify-ui.ps1`'s fail-closed ctest pass (`tools/verify-ui.ps1:1006-1041`).
