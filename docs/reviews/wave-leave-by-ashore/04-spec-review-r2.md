# Spec Review r2 — wave-leave-by-ashore (amended spec)

This round-2 review re-attacks the amended spec (`docs/reviews/wave-leave-by-ashore/01-spec.md`) to verify whether the round-1 majors M1 and M2 — and the nits N1–N4 where `03-spec-fix-r1.md` claims them fixed — are genuinely cleared in the spec text itself, not merely asserted in the fix log. Each prior major receives an explicit CLEARED / NOT CLEARED verdict with path:line citations from the amended spec; all new findings are classified major vs nit. This is a review-only artifact: no code was implemented and the spec was not edited.

## Verdict

**Both prior majors are CLEARED and all four nits are CLEARED in the amended spec** — every fix is present in `01-spec.md`'s own text and every in-tree claim in `03-spec-fix-r1.md` re-verified against the actual files. One new nit (N5) surfaced in the amended M2 text; it is non-blocking and does not reopen M2.

| Prior finding | Verdict in amended spec |
|---|---|
| M1 (delete plan omits tests CMakeLists) | **CLEARED** |
| M2 (fresh AppFrame pin has no named home / is conditional) | **CLEARED** |
| N1 (wrong K citations) | **CLEARED** |
| N2 (second 23-of-23 site missed) | **CLEARED** |
| N3 (tst_hero_chrome path wrong) | **CLEARED** |
| N4 (walk tally 14 vs 15) | **CLEARED** |
| N5 (new: staleness aging mechanism unstated in T12) | **NEW — nit** |

## M1 re-attack — Work Item 1 delete plan vs tests CMakeLists: **CLEARED**

The amended spec now carries the fix in all three places the r1 review demanded:

- Plan sentence: `01-spec.md:15` names "the `tst_route_metrics` registration in `features/leave-by/tests/CMakeLists.txt` (`tp_add_cpp_test(tst_route_metrics tst_route_metrics.cpp LIBRARIES TripPlannerLeaveBy)`, tests/CMakeLists.txt:21-22" plus the configure-break rationale.
- Touch points: `01-spec.md:19` lists `features/leave-by/tests/CMakeLists.txt`.
- Pin table: `01-spec.md:87` (T1) lists both CMakeLists files.

Tree re-verification: `features/leave-by/tests/CMakeLists.txt:21-22` is exactly `tp_add_cpp_test(tst_route_metrics tst_route_metrics.cpp LIBRARIES TripPlannerLeaveBy)` — the fix log's line cite is precise. Repo-wide grep re-run this round finds `RouteMetricsService` only in its own `{h,cpp}`, its test, and `features/leave-by/CMakeLists.txt:6` — no QML or construction consumer has appeared since r1, so the fallback branch (`01-spec.md:17`) stays correctly dormant and delete-don't-wire remains the right plan. Every site the delete touches (sources :19, test file :19, main CMakeLists line `features/leave-by/CMakeLists.txt:6`, test registration :21-22, board row) is now inside the spec's touch points; done-when 1's "verify green" is reachable as written.

## M2 re-attack — fresh AppFrame end-to-end pin home: **CLEARED**

The amended spec fixes all three defects r1 filed (unnamed home, wrong runner story, conditional done-when):

- **Named home, with a true premise.** `01-spec.md:32` (step 5) names `app/tests/qml/tst_shell.qml` and claims it "already opens `leaveByScreen` through the frame and imports `TripPlanner.LeaveBy`". Re-verified in-tree: `tst_shell.qml:6` has the import; `AppFrame {` instances at `tst_shell.qml:122`, `:130`, `:316`; `findNamed(f, "leaveByScreen")` at `:329`, `:359`, `:620`. The premise is real, not aspirational. Stronger still: `app/tests/qml/tst_review_banner.qml:11-12` states AppFrame cases must live in `tst_shell.qml` because Pack's singleton parents to the first engine that builds AppFrame — a second AppFrame file crashes. The chosen home is not merely convenient; it is the tree's only valid one.
- **Correct runner story.** `01-spec.md:32` and `:98` (T12) put the pin under the `tst_qml_app` ctest target at `app/tests/CMakeLists.txt:57` with `TripPlannerLeaveByplugin` already linked — verified: `tp_add_qml_test(tst_qml_app ...)` begins at that exact line and `TripPlannerLeaveByplugin` appears in LIBRARIES at `app/tests/CMakeLists.txt:62`; `SOURCE_DIR .../qml` puts `tst_shell.qml` inside the target. The "inside `verify-ui.ps1`'s fail-closed ctest pass" claim also verifies: `tools/verify-ui.ps1:1004` runs ctest over `$TestBuildDir` with no `-R`/`-E` filter (so every configured test, including `tst_qml_app`, executes), and `tools/verify-ui.ps1:1006-1041` parses the summary fail-closed (unparseable summary, zero tests, any failure, or nonzero exit all `Write-Fail`).
- **Unconditional done-when.** `01-spec.md:36` (Work Item 2 done-when): "a fresh end-to-end pin exists unconditionally … whether or not drift is found"; `01-spec.md:103` (wave done-when 2) repeats it. The r1 escape hatch ("no drift found → no pin") is gone.
- **Seam separation kept honest.** The screen-binding seam staying in `app/tests/qml/tst_leave_by_screen.qml` checks out: that file instantiates `LeaveByScreen {` bare (`tst_leave_by_screen.qml:17`) with no AppFrame — matching the fix log's characterization.

One nuance recorded so nobody misreads it (not a defect): `tools/verify-ui.ps1:983-992` lists `app\tests` under OpenCppCoverage `--excluded_sources`. That excludes app test *sources from coverage measurement only* — ctest at `:1004` is unfiltered, so `tst_qml_app` still runs inside the fail-closed pass; its sources simply do not feed the line-coverage floor (step 8). The T12 gating claim survives.

## N1–N4 re-attack

### N1 — K citations: **CLEARED**

`01-spec.md:31` (Work Item 2 step 4) now reads "(K11/K23, `cacheEligible`)". Re-verified against the brief: K11 at `docs/design-brief-14-group-positions.md:134` is the paint-order law ("Fixture people only on look-lock without `TP_URL`"); K23 at `:146` is the cache law ("Never write `dot`, `line`, or fixture `groupRows`" / "Last-good must not paint `Kelby · near you`"). The fiction is gone: K21 at `:144` really is "Test first." No K21/K29 remnant anywhere in the amended spec.

### N2 — both 23-of-23 comment sites: **CLEARED**

Both sites are named in all three places: state-found `01-spec.md:40`, plan step 3 `01-spec.md:45`, risk 4 `01-spec.md:79`. Tree re-verification of the underlying claims: the stale comment exists at `features/leave-by/LeaveByViewModel.h:256` ("CHROME_BUDGET measures 23 of 23 … fails the gate at 24") and the second at `features/leave-by/tests/tst_leave_by_view_model.cpp:782` ("measures exactly 23 of 23 … this case fails before the gate does"). The arithmetic correction is exact: `client/tools/word_budget_check.py:25` sets `CHROME_BUDGET = 24` and `:276` gates on `if total > CHROME_BUDGET:` — a total of exactly 24 passes, so the "fails before the gate does" rationale is indeed false and correctly ordered dropped. The structural no-literal assertions the plan keeps are real at `tst_leave_by_view_model.cpp:788-790`. The "fix comments in the header only" remnant r1 attacked is gone.

### N3 — tst_hero_chrome path: **CLEARED**

`01-spec.md:47` touch points now read `features/today/tests/tst_hero_chrome.cpp` (registered in `features/today/tests/CMakeLists.txt:11`), noting `kit/tests/` holds `tst_frame_chrome.cpp`. Verified: the `tp_add_cpp_test(tst_hero_chrome tst_hero_chrome.cpp` registration sits at exactly `features/today/tests/CMakeLists.txt:11`, and both files exist at those paths. Brief 14 K22 itself points the Leave-by chrome raise at `tst_hero_chrome.cpp`, corroborating that this is the right pin.

### N4 — walk-test tally: **CLEARED**

`01-spec.md:55` now says "runs 15 `host/tests/walk/*` tests" with the parenthetical enumerating 15 (worker queue/lease and provider ×2 split out), and `01-spec.md:96` (T10) says 15. Verified against `tools/verify.ps1:426-440`: exactly 15 `walk/*.test.js` entries in that range (`display_fields.test.js` at `:441` is an occasions test, correctly outside the cited range); `host/tests/walk/` holds 15 `.test.js` files plus `worker_support.js`, a helper, not a test. No "runs 14" remnant.

## New findings this round

### N5 — nit: T12 does not say how the QML pin ages rows past the staleness thresholds

`01-spec.md:32`/`:98` require the new `tst_shell.qml` pin to drive "poll → staleness → refusal," but nothing states how the test produces rows older than 45 min / 4 h — real waits are impossible at test speed, so the pin must inject aged `created` timestamps through the group-feed seam (the host fakes `app/tests/CMakeLists.txt:1-5` already pull in `host/tests/fake`) or through an injectable clock. The seam is named and the mechanism is implementation detail, so this is a nit, not a major — filed only so the aging approach is chosen deliberately rather than invented mid-wave. Does not reopen M2.

## Verified correct this round (beyond the fixes)

- Fix log line-cite audit: every path:line asserted in `03-spec-fix-r1.md` §Verification re-checked and exact — `features/leave-by/tests/CMakeLists.txt:21-22`, `app/tests/CMakeLists.txt:57-63`, `app/tests/qml/tst_shell.qml`, `tools/verify-ui.ps1:1006-1041`.
- No amendment remnants: the amended spec contains no `K21`/`K29` fixture citation, no `kit/tests/tst_hero*` path, no "runs 14"/"14 host walk" tally, and no header-only "two comments" claim.
- M1 fallback still dormant: repo-wide grep (sources, CMake, QML, JS) shows no `RouteMetricsService` consumer outside its own files, its test, and `features/leave-by/CMakeLists.txt:6`.

## Disposition

No spec edits required by this review. M1, M2, N1–N4 are cleared on the spec's own text with verified tree grounding. N5 is advisory: when Work Item 2 step 5 is implemented, pick the aging mechanism (aged `created` timestamps via the fake feed is the smallest) and note it in the pin's comment — a one-line spec touch if the team wants it pinned, otherwise recordable in the wave notes. No implementation performed; the spec was not edited.
