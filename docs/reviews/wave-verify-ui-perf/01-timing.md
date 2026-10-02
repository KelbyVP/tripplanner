# 01-timing.md — verify-ui timing (tip aad7d1a8)

Copied from `wave-awt-memories-post-save-empty/_verify-ui-aad7d1a8-timing.md` (mojibake tabs fixed: `tst_*` names).

Source: `_verify-ui-aad7d1a8.log` (wrapper `_run-verify-ui-aad7d1a8.cmd`).

Wall clock (file times): **06:37:22 PT → 06:48:59 PT ~ 11.6 min** (697 s).

Earlier wall felt longer because a prior killed run (`_verify-ui-acd06c12`) overlapped attention.

Kit: `D:\SDKs\Qt\6.11.1\msvc2022_64`. Result: **PASS verify-ui 135/135 coverage line 99**.

## Phase breakdown

| Phase | Evidence | Approx duration |
|---|---|---|
| Configure | -- Configuring done (14.1s) | **14.1 s** |
| Generate | -- Generating done (2.4s) | **2.4 s** |
| Ninja build | [1/1353] .. [1352/1353] TripPlannerApp + test exes | **~3–4 min** (bulk of pre-ctest) |
| windeployqt / QML deploy | After link: Scanning QML, Updating Qt*d.dll, Creating qml/ through PASS test-build | **~2–3 min** (log span ~5033–6566) |
| Pre-ctest checks | width-class-matrix solo **5.29 s**, text-scale | **~10–20 s** |
| **ctest (135)** | Total Test time (real) = 366.88 sec | **366.88 s (~6.1 min)** — dominates wall |
| Coverage | Same PASS line (coverage line 99 floor 99; MSVC branch n/a). No separate multi-minute coverage tool phase. Cost is inside Debug/test build. | **~0 extra wall** after ctest |

Sum check: configure/generate (~17 s) + build/deploy (~4–5.5 min) + ctest (6.1 min) ≈ **11–12 min** wall. Matches.

## Slowest ctest targets (unique max)

| Sec | Test |
|---:|---|
| 44.28 | tst_android_cmake |
| 42.39 | tst_capture_photo |
| 39.57 | tst_capture_video |
| 20.18 | tst_capture_voice |
| 19.79 | tst_ashore_window |
| 14.74 | tst_travel_item_store |
| 12.20 | tst_qml_app |
| 10.23 | tst_artwork_channel |
| 9.08 | tst_update_service |
| 6.06 | tst_qml_width_matrix (also solo 5.29 s pre-suite) |
| 4.82 | tst_update_view_model |
| 4.08 | tst_today_view_model |

Sum of unique test durations ≈ **359 s** (close to 366.88 real — mostly serial).

Capture trio (photo+video+voice) ≈ **102 s**. Top 5 ≈ **166 s**.

## Proposed cuts (real wins first)

1. **Parallel ctest** — `ctest -j N` / `CTEST_PARALLEL_LEVEL`. Serial 367 s; 2–4 way should cut wall if tests are process-isolated. Watch QML/GUI display contention.
2. **Trim / cache tst_android_cmake (44 s)** — heaviest single test. Cache configure, narrow scope, or label full android-cmake nightly and keep cheap smoke on PR verify-ui.
3. **Capture tests (102 s)** — shorter fixtures, shared session setup, or LABELS capture so default verify-ui runs thin smoke and full capture is opt-in.
4. **Skip / local-opt coverage on iterate** — keep floor-99 on gate; local loops get `-SkipCoverage` / non-instrumented test build so configure+build drops hard.
5. **windeployqt cost** — cache deploy dir when inputs unchanged, or deploy once per worktree and reuse for ctest.
6. **Incremental ninja** — warm `_work/build` helps; avoid clean unless needed. Cold 1353-step build is the long pole.
7. **tst_ashore_window / tst_qml_app / tst_artwork_channel** — next tier (~42 s). Profile sleeps, redundant launches, network waits.

## Target shape

- **Iterate loop:** configure reuse + parallel ctest + skip coverage + capture smoke → aim **≤5 min** warm.
- **Gate (publish):** full 135 + coverage 99, but parallel ctest + android-cmake cache → aim **≤8 min** warm instead of ~12+ (or the felt-30 cold/kill path).

## Do not

- Drop coverage floor on the publish gate without an explicit Kelby call.
- Hide failures by skipping red tests; cut time with parallelism, caching, and labeled opt-in heavies.

Filed for Door follow-through: `docs/reviews/wave-verify-ui-perf/`.
