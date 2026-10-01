# wave-verify-ui-perf — 00 survey

**Status: COMPLETE** (2026-09-25). Research only — no product or tool edits. Concrete PR proposals below.

## Method

- Timing source: `docs/reviews/wave-verify-ui-perf/01-timing.md` (copied from `wave-awt-memories-post-save-empty/_verify-ui-aad7d1a8-timing.md`); companion log `_verify-ui-aad7d1a8.log` (PASS 135/135, coverage line 99, wall ~697 s warm on Dad2023).
- Full read of `tools/verify-ui.ps1` (1155 lines), `kit/cmake/TpAddTest.cmake`, `app/cmake/DeployQtRuntime.cmake`, `app/tests/tst_android_cmake.cpp`, `.github/workflows/ci.yml`, and the test registration CMakeLists under `app/tests`, `client/tests`, `features/*/tests`.
- This box (spark-a) is Linux aarch64 with no MSVC/Qt/PowerShell — **no measurements were taken here**. Every number below is either cited from the aad7d1a8 log or arithmetic on those numbers. Each PR carries its own measure-first verification step; do not merge on the estimates alone. (Same honesty rule as `docs/reviews/tp-19-verify-ui.md`.)
- All line cites to `tools/verify-ui.ps1` are the spark-a tree, which matches the Dad worktree as of aad7d1a8.

---

## 1) Confirmed phase map (warm, aad7d1a8)

| # | Phase | Evidence | Duration |
|---|---|---|---|
| 1 | Configure + generate | `-- Configuring done (14.1s)`, `-- Generating done (2.4s)` | **~17 s** |
| 2 | Ninja Release build (`verify-ui.ps1:844-861`, build dir `_work/build`) | `[1/1353] .. [1352/1353]` TripPlannerApp + test exes | **~3–4 min** |
| 3 | windeployqt / QML deploy — POST_BUILD on TripPlannerApp (`app/cmake/DeployQtRuntime.cmake:60-74`), then Debug test build (`verify-ui.ps1:906-922`, `_work/build-tests`) | log span ~5033–6566 (Scanning QML, Updating Qt*d.dll → PASS test-build) | **~2–3 min** |
| 4 | Pre-ctest checks — greps/manifests/qmllint, then width-class-matrix solo ctest (5.29 s) + text-scale (`verify-ui.ps1:929-946`) | `tst_qml_width_matrix` solo 5.29 s | **~10–20 s** (plus ~1 min PS steps) |
| 5 | **ctest (135), serial, under OpenCppCoverage `--cover_children`** (`verify-ui.ps1:977-1005` — no `-j`, no `-R`/`-E`) | `Total Test time (real) = 366.88 sec` | **366.88 s (~6.1 min) — dominates** |
| 6 | Coverage union parse + floor (`verify-ui.ps1:1043-1154`) | same PASS line | **~seconds** (instrumentation cost is *inside* phase 5, per-test) |

Sum check: ~17 s + ~4–5.5 min + ~6.1 min ≈ **11–12 min** wall ≈ the 697 s observed. Cold / kill-overlapped runs sit ~30+ min because phase 2 restarts from `[1/1353]`.

**Where the time is:** phase 5 (serial ctest) is the single biggest lever; phase 3 repeats on every app-touching relink; one test (`tst_android_cmake`) burns 44 s re-running a fresh Android configure every invocation.

**Isolation facts that matter for parallelism** (verified in code): every test runs as its own exe under `QT_QPA_PLATFORM=offscreen` with Qt bin prepended and `TP_URL`/`TP_ARTWORK_PASSWORD` stripped (`kit/cmake/TpAddTest.cmake:43-57`); networked tests use ephemeral ports and *assert* they are not on the production `:8091` (`host/tests/tst_artwork_channel.cpp:358` et al.); `QStandardPaths::setTestModeEnabled` confines writable paths in `tst_artwork_channel`. No ctest test binds a fixed port or a fixed repo write path found in this pass.

---

## 2) Proposed PRs (small stack, one lever each)

### PR 1 — Parallel ctest: `-Parallel` on verify-ui (+ ~3.5–4 min warm, gate and iterate)

**Change.** Add `[int]$Parallel = 4` (env `CTEST_PARALLEL_LEVEL` respected) to `tools/verify-ui.ps1` and insert `--parallel $Parallel` into the ctest argv at `verify-ui.ps1:1004`, for both the covered run and (after PR 3) the skipped-coverage run. GHA (`ci.yml:29-31`) keeps the default invocation; set `-Parallel 2` there only after a flake-free measurement (windows-2022 runners are 4 vCPU).

**Estimate.** Serial 366.88 s; the top-5 tests alone are ~166 s, so `-j4` has a theoretical floor of ~44 s + tail. Realistic: **~130–160 s (save ~3.5–4 min)**. This single PR moves the warm gate from ~11.6 min to ~7.5–8 min — i.e. it nearly delivers the gate done-when alone.

**Verification (measure-first).** On Dad: three consecutive warm runs at `-Parallel 4`; require 135/135 each time and diff the unioned per-file coverage line sets (the script already unions by file, `verify-ui.ps1:1046-1135`) against a serial baseline run. Then flip `-j2` on GHA for five PR runs.

**Risks.** OpenCppCoverage `--cover_children` under concurrent grandchildren is the unproven leg (see Risks §3). QML/timing-sensitive tests (`tst_qml_width_matrix`, `tst_ashore_window`) could flake under CPU contention — escape hatches: `-Parallel 1` flag and per-test `RUN_SERIAL` (already supported by `set_tests_properties` in `TpAddTest.cmake:65-68`).

### PR 2 — `heavy` LABELS + opt-in for the iterate loop (+ ~0.5–1 min on iterate; zero gate risk)

**Change.** Extend `tp_set_test_environment` (`kit/cmake/TpAddTest.cmake:60-69`) with a `LABELS` argument and thread `ARG_LABELS` through `tp_add_cpp_test`/`tp_add_qml_test`/`tp_app_cpp_test`. Tag exactly four tests `heavy`: `tst_capture_photo`, `tst_capture_video`, `tst_capture_voice` (`client/tests/CMakeLists.txt:99-107`, ~102 s combined) and `tst_android_cmake` (`app/tests/CMakeLists.txt:22`, 44 s). The verify-ui iterate switch (PR 3) runs `-LE heavy`; the publish-gate path **never** receives a label filter (see Risks §2).

**Estimate.** Removes ~146 s of serial work from the iterate ctest; less under `-j4`. **~0.5–1 min additional on iterate**, 0 on gate (gate runs all 135 — unchanged, per hard lock).

**Verification.** `ctest -N -LE heavy` on the test build prints exactly 131; gate invocation still prints 135 targets in `ctest -N`. No test source changes.

### PR 3 — `-SkipCoverage` iterate switch (keep the 99 floor on the gate untouched)

**Change.** Add `[switch]$SkipCoverage` to `tools/verify-ui.ps1`. When set: invoke `$CTestExe --test-dir $TestBuildDir --output-on-failure` **directly** (plus `--parallel` from PR 1, minus the label filter per PR 2), skip the OpenCppCoverage requirement (`verify-ui.ps1:954-963`), the coverage XML parse, the floor check, and the never-loaded sweep (`verify-ui.ps1:1043-1125`) — and **reuse the fail-closed ctest summary parse** (`verify-ui.ps1:1016-1041`) verbatim so a coverage-less run still cannot pass zero tests or swallow a red. The default invocation (no switch) is byte-for-byte today's gate: OpenCppCoverage, floor 99 (`-MinLineCoverage` default, `verify-ui.ps1:15`), never-loaded sweep. The floor itself is locked — this PR does not touch it.

**Estimate.** The aad7d1a8 timing shows no separate coverage *phase*; the instrumentation cost is per-test inside the 366.88 s. OpenCppCoverage's child-injection overhead is commonly 20–40 % — **estimate ~1.2–2.4 min off ctest for iterate runs; measure in-PR** (same warm tree, `-SkipCoverage` vs not).

**Verification.** On Dad: warm run with and without `-SkipCoverage`, record both walls in the PR; confirm the no-switch run still prints the coverage PASS line and the switch run still fails closed on an injected `QFAIL`.

### PR 4 — `tst_android_cmake`: persistent configure dir (+ ~0.5 min, gate and iterate)

**Change.** `androidConfigureSucceeds` (`app/tests/tst_android_cmake.cpp:232-267`) builds into a fresh `QTemporaryDir` every run, so the 44.28 s is a full cold Android toolchain configure each time. Replace the `QTemporaryDir` with a persistent per-worktree cache dir (e.g. `_work/android-configure-cache`, git-ignored) and keep running the **full** `cmake -S client -B <cachedir>` every run. Incremental reconfigure re-reads `app/CMakeLists.txt` and still fails on any regression, so the test's proving power is unchanged — it stops paying the cold-configure tax when the file didn't change. All pre-existing assertions (`:197-230`) stay. Per-worktree (not per-machine) keyed, so two worktrees never share a build dir.

**Estimate.** 44.28 s → ~10–15 s warm reconfigure. **~0.5 min saved on every verify-ui run**, gate and iterate; also blunts the cold path where this test re-pays the full 44 s.

**Verification.** Run the test twice on Dad (second run must be materially faster and still assert exit 0); break `if(ANDROID)` locally once and confirm the test still goes red on the cached dir.

### PR 5 — windeployqt stamp skip on unchanged inputs (+ ~0.5–1.5 min on app-touching rebuilds)

**Change.** The deploy is a POST_BUILD command on TripPlannerApp (`app/cmake/DeployQtRuntime.cmake:60-74`), so every relink rescans both QML trees and re-copies Qt DLLs. Wrap the two commands in a `cmake -P` helper that writes a stamp keyed by the deployed DLL set + qml dir listings; skip `windeployqt` when the stamp matches and the exe's import set is unchanged, fall through to a full deploy otherwise. Fail-closed backstop already exists: step 5c `check-qt-runtime.ps1` (`verify-ui.ps1:885-893`) fails the gate if the local runtime is wrong, so a stale deploy cannot PASS silently.

**Estimate.** **~0.5–1.5 min on runs where TripPlannerApp relinked** (the common case for app/qml work); **~0 on test-only warm runs** (ninja already skips the app target entirely — the 2–3 min phase-3 figure in the log spans a run that did build the app). Measure on Dad before merging; if the measured save is under ~30 s, drop this PR — it is the weakest of the five.

---

## 3) Ranked cut list (warm, baseline 697 s = 11.6 min)

| Rank | Cut | Where it applies | Est. save | New warm wall |
|---|---|---|---|---|
| 1 | PR 1 parallel ctest `-j4` | gate + iterate | ~3.5–4 min | ~7.5–8 min |
| 2 | PR 3 `-SkipCoverage` | iterate only | ~1.2–2.4 min (measure) | — |
| 3 | PR 5 windeployqt stamp | gate + iterate, app-touch only | ~0.5–1.5 min (measure, may drop) | — |
| 4 | PR 4 android configure cache | gate + iterate | ~0.5 min | — |
| 5 | PR 2 `heavy` labels | iterate only | ~0.5–1 min (overlaps PR 1) | — |

- **Gate (default invocation, ci.yml):** PR 1 + 4 + 5 ⇒ **~6.5–7.5 min warm**, full 135, coverage 99 — meets the ≤8 min goal with margin, no flags, no floor change.
- **Iterate (local, `-SkipCoverage` + labels):** PR 1–4 ⇒ configure ~17 s + warm ninja + ctest(131 targets, `-j4`, no coverage) ~90–120 s ⇒ **~2.5–3.5 min** — meets the ≤5 min goal.
- **Cold:** these PRs barely move the 1353-step build (the felt-30-min path). PR 4 and PR 5 each remove one repeated cost; the real cold lever is a compiler cache (sccache/clcache) — **out of scope for this wave, filed as follow-on**.

Stack order: PR 1 → PR 3 → PR 4 → PR 2 → PR 5 (PR 2 depends on PR 3's iterate switch to have a consumer; PR 5 is independent and droppable).

---

## 4) Done-when

- **Iterate:** a test-only warm run with the iterate flags finishes ≤5 min wall, every non-heavy test green, exit-code semantics unchanged (fail-closed summary parse still fires), and the default invocation without flags is untouched.
- **Gate:** default invocation on Dad runs all 135 with coverage line ≥99 in ≤8 min warm (target ~6.5–7); ci.yml unchanged in behavior (same one job, same script), `-Parallel 2` added only after five flake-free PR runs; coverage floor stays 99 — locked.

## 5) Risks

1. **Flaky QML under `-j`.** Offscreen platform + one-process-per-test removes display contention, but CPU contention can trip timing-sensitive QML suites (`tst_qml_width_matrix` drives 200 % text scale; `tst_ashore_window` asserts on windows of time). Mitigations: five-run flake comparison before flipping any default, `-Parallel 1` escape hatch, per-test `RUN_SERIAL` for a test that only fails under load (CMake supports it at the same `set_tests_properties` site).
2. **False greens if labels skip too much.** The `-LE heavy` filter exists **only** behind the local iterate switch; the publish-gate path has no label filter (verified: `verify-ui.ps1:1004` today has none, and PR 2 adds none to that path). Pre-publish full runs stay mandatory; new slow tests get `heavy` at registration via the one-word ARG, so the labeled set can only grow deliberately.
3. **MSVC coverage quirks under parallelism.** OpenCppCoverage `--cover_children` covering concurrent grandchildren is the one unproven mechanism in this stack. Gate on evidence: PR 1's parity check (unioned per-file line sets, serial vs `-j4`) must be byte-identical before `-j` rides the covered path; if it is not, the gate stays serial and parallelism ships only on the `-SkipCoverage` iterate path while the issue is chased upstream. Coverage floor stays 99 either way (locked — not this wave's call).
4. **Coverage-less iterate is not a green gate.** `-SkipCoverage` output must still parse the ctest summary fail-closed and still fails on any red test; it only removes instrumentation, never assertions.
5. **Cache staleness (PR 4/5).** The Android configure dir reconfigures from current sources every run (never trusts a prior exit); the windeployqt stamp's false-negative case is caught by the existing smoke-load check failing closed. Both caches are git-ignored and disposable.

## Hard locks respected

- TripPlanner only; no `assigned_model` / `prefer=*` anywhere (Door rows below carry priority + difficulty only).
- Coverage floor 99 untouched on the publish gate (`-SkipCoverage` is iterate-only; the default gate keeps OpenCppCoverage + floor).
- No failure is hidden: gate runs all 135 unfiltered; labels and skip-coverage live behind explicit local switches; fail-closed parsing preserved in every mode.
- No channel publish from this wave; research only.

## Door follow-ups (priority + difficulty only)

| Item | Priority | Difficulty |
|---|---|---|
| PR 1 parallel ctest `-Parallel` | High | Low |
| PR 3 `-SkipCoverage` iterate switch | High | Low |
| PR 4 tst_android_cmake persistent configure dir | Medium | Low |
| PR 2 `heavy` LABELS plumbing + tagging | Medium | Low |
| PR 5 windeployqt stamp skip (measure first; droppable) | Low | Medium |
| Follow-on: compiler cache for cold 1353-step build | Medium | Medium |

FL_VERIFY_UI_PERF_SURVEY_DONE
