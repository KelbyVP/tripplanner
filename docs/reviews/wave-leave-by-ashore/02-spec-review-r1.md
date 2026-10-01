# Adversarial Review — Leave-by/Ashore Finish-and-Verify Spec (r1)

This review adversarially examines `docs/reviews/wave-leave-by-ashore/01-spec.md` (and its companion `00-survey.md`) as a continuation of Briefs 12/13/14, focusing on the flagged attack surfaces: the delete-vs-wire decision on RouteMetricsService, AppFrame/post-021 pin risks, CHROME/count drift, walk-pack provenance, scope creep, and verify pins. Findings below are classified major vs nit as they are established.

## Verdict

The spec's shape survives: finish-and-verify is the right call, delete-don't-wire on `RouteMetricsService` is correct and well-evidenced, no scope creep found, and the walk-pack provenance claims all check out. But **2 major** plan defects block the done-when as written (an omitted build file in the delete plan; no named home for the wave's headline AppFrame re-pin), plus **4 nits** (wrong K citations, a mislocated chrome-comment fix, a wrong test path, a miscounted walk-test tally).

## Majors

### M1 — Work Item 1's delete plan omits `features/leave-by/tests/CMakeLists.txt` (build breaks as planned)

The plan removes `RouteMetricsService.{h,cpp}`, `tests/tst_route_metrics.cpp`, and "the `RouteMetricsService.cpp` line in `features/leave-by/CMakeLists.txt`" — but the test binary is registered as its own target in **`features/leave-by/tests/CMakeLists.txt:21-22`** (`tp_add_cpp_test(tst_route_metrics tst_route_metrics.cpp LIBRARIES TripPlannerLeaveBy)`), which the spec never lists as a touch point. Delete exactly what the spec lists and CMake configure fails on a missing source file; done-when 1 ("verify green") is unreachable as written. Fix: add the tests CMakeLists to touch points and to the plan sentence. (The main `CMakeLists.txt:6` line is correctly identified.)

### M2 — The wave's headline deliverable — the fresh AppFrame end-to-end pin — has no named home

Work Item 2's done-when requires "a fresh end-to-end pin exists for poll-interval + staleness + refusal on the AppFrame path," but the pin list (T1–T11) names only pre-existing C++/host tests (`tst_group_channel`, `tst_sync_pull_channel`, `tst_day_trip_repository`, `tst_leave_by_view_model`) — none of which exercise the AppFrame-hosted QML path. There is no existing QML test for LeaveByScreen under AppFrame (`client/tests/qml/` has no leave-by screen test; `app/tests/` has `tst_screen_runtime.cpp`/`tst_qml_main.cpp` only), and neither touch points nor T2 names the file or the runner for the new pin. Worse, done-when 2's "no behavior drift found **or** drift fixed and pinned" lets the wave conclude without the fresh pin whenever drift is "not found." As written, the central re-pin is unverifiable and its home gets invented mid-wave — exactly the "missing verify pins" failure mode this review was asked to attack. Fix: name the pin's file (e.g., a new `client/tests/qml/tst_leave_by_screen.qml`, or a named extension of `app/tests/tst_screen_runtime.cpp`) and how it runs under `verify-ui.ps1`; make the fresh pin unconditional in done-when 2.

## Nits

### N1 — Wrong K citation for the fixture/last-good rule: "(K21/K29)" is Brief 14 fiction

Work Item 2 step 4 cites "(K21/K29, `cacheEligible`)". Brief 14 has **no K29**, and its **K21 is "Test first"** (`docs/design-brief-14-group-positions.md:144`). The actual law is **K11** (paint order; "Fixture people only on look-lock without `TP_URL`", :134) and **K23** ("Never write `dot`, `line`, or fixture `groupRows`... last-good must not paint `Kelby · near you`", :146). `cacheEligible` is real (`LeaveByViewModel.h:299`, `.cpp:278`). The behavior exists and is pinned — but at K11/K23, and the re-pin should cite the rows it is actually re-verifying.

### N2 — "Two comments" in `LeaveByViewModel.h` is one comment; the fix plan misses the second site

The spec claims `LeaveByViewModel.h` "still cites '23 of 23' in two comments." It has exactly **one** (`LeaveByViewModel.h:256`); the second stale site is **`tst_leave_by_view_model.cpp:782`** ("CHROME_BUDGET measures exactly 23 of 23... fails the gate at 24"). Work Item 3's fix ("fix the stale 23-of-23 comments in `LeaveByViewModel.h`") therefore leaves the test-file comment stale. Note also both comments' arithmetic is now false in the same direction: the gate is 24 (`word_budget_check.py:25`) and the measured total is 23, so one literal reaches exactly 24 and **passes** (`if total > CHROME_BUDGET`, :276) — the test comment's "fails before the gate does" rationale no longer holds. `tp-5-review.md:22` already filed this drift as pre-existing. Fix both sites (or drop the arithmetic claim); the structural no-literal assertions at `tst_leave_by_view_model.cpp:788-790` themselves remain sound.

### N3 — Touch-point path error: `kit/tests/tst_hero_chrome` does not exist

The bound-chrome pin lives at **`features/today/tests/tst_hero_chrome.cpp`** (registered in `features/today/tests/CMakeLists.txt:11`). `kit/tests/` contains `tst_frame_chrome.cpp` — not the same pin. An implementer chasing Work Item 3's cited path lands in the wrong directory; T8's unqualified "`tst_hero_chrome`" is findable, but the touch point should name the real path.

### N4 — Walk-test tally: 15, not 14

`verify.ps1:426-440` lists **15** `host/tests/walk/*.test.js` (worker_queue and worker_lease are two; provider and provider_ollama are two) — the spec says "runs 14 ... tests" while its own parenthetical enumerates 15 items. The line range is correct; the count is not. A verify plan that miscounts its gate inventory invites "which one is missing" confusion mid-wave.

## Verified correct (recorded so the checks are visible)

- **Delete-vs-wire (Work Item 1).** Repo-wide grep confirms `RouteMetricsService` is referenced only by its own files, its test, `CMakeLists.txt:6`, the tasks board (TASK-CORE-06, `docs/tasks-board.md:208`), and review docs — no QML reference, no construction, no registration. "Delete, don't wire" is the smallest reconciliation and matches both prior filings (`solid-modular-dsk-high.md` finding 7; `magic-number-hunter.md` C1/C2). The fallback trigger is stated; the `VoyageStatsService` haversine clone (`client/memories/VoyageStatsService.{h,cpp}`) is correctly deferred as other-wave territory. The done-when grep is satisfiable (engine's own haversine is the only remaining hit in `features/leave-by/`).
- **Constants and chain (Work Item 2).** `kDefaultGroupRefreshMs = 15000` (`DayTripRepository.cpp:23`), `kStaleFromMin = 45` / `kDropFromMin = 240` (`GroupLine.h:25,27`), `m_hasFeed` (`LeaveByViewModel.h:329`), `shareCheckin` (`DayTripRepository.h:114`) — all exact. Brief 14 K25's five refusal wordings confirmed (`design-brief-14:164-170`). All named existing tests exist (`tst_group_line`, `tst_leave_by_view_model`, `tst_look_lock_plates`, `host/tests/checkin/*`, `tst_group_channel.cpp`, `tst_sync_pull_channel.cpp`, `tst_day_trip_repository.cpp`).
- **Skin/CHROME (Work Item 3).** Chartroom confirmed (`SkinCatalogue.cpp:101-119`); `AppFrame.qml` `leaveByOpen`/`onDarkPage` as described; `AshoreWindow` correctly located at `kit/AshoreWindow.{h,cpp}` (the spec reflects the current tree even though Brief 12's file list predates the move); `tst_ashore_window.cpp` exists (`features/today/tests/`); gate at `word_budget_check.py:25` = 24 as claimed.
- **Walk-pack provenance (Work Item 4).** `verify-ui.ps1` §2d at lines 663-681 exactly as described (source ∈ {placeholder, pipeline}, per-port sha256, TripPath coverage); `walk_pack_check.ps1` present with `-SelfTest`/`-Dir`/`-CMakePath`/`-TripPath`; `verify.ps1:153` sync-walk-methods twin gate exact; manifest `bundle_version "2026.08.25.1"`, `source: "pipeline"`, Halifax basis 17 min walk / 8 min taxi; fixture `travelMeta` "17 min walk + buffer" — consistent. Migrations `015_walks.js`, `016_checkins.js`, `021_trip_generalization.js`, `022_intown.js`, `023_trip_items.js` all present; risk 5 (post-021 drift) is a real, named check.
- **Scope.** No creep: Work Item 3's diary-surface re-pins are Brief 12 surface per the survey's gap 3; non-goals match the briefs' locks (Brief 13 K1; Brief 14 K1/K24); the 021 trace is read-only; nothing new is specced. Risks 1-2 (dirty `tp-2-emergency-sheet` tree, no remote access) match the survey.

## Disposition

Fix M1 and M2 by editing the spec (one touch-point line; one pin-home row in the T-table plus a tightened done-when 2); N1–N4 are one-line corrections each. No re-spec, no implementation, no PRs — consistent with the job's constraints.
