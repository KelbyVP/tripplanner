# 00-survey — verify-ui wall-time research

## Read first

- `D:\Projects\TripPlanner\docs\reviews\wave-verify-ui-perf\00-brief.md`
- `D:\Projects\TripPlanner\docs\reviews\wave-verify-ui-perf\01-timing.md` (from `_verify-ui-aad7d1a8-timing.md`)
- Companion log if needed: `D:\Projects\TripPlanner\docs\reviews\wave-awt-memories-post-save-empty\_verify-ui-aad7d1a8.log`
- `tools/verify-ui.ps1` and how ctest / coverage / windeployqt are invoked (TripPlanner or worktree `D:\Projects\TripPlanner-wt-pr102` as needed)
- Paths on spark-a: `/home/kelby/projects/TripPlanner/...` (same relative docs under `project_exec`)

## Survey must deliver

Propose **concrete PRs** (small stack, no mega-diff) covering:

1. **Parallel ctest** — `ctest -j N` / `CTEST_PARALLEL_LEVEL`; estimated wall save on Dad warm; QML/GUI contention risks.
2. **Label / opt-in heavies** — e.g. capture photo/video/voice (~102 s combined) and other slow targets behind labels so default verify-ui runs thin smoke; full suite opt-in / nightly.
3. **Local `-SkipCoverage`** — iterate loops skip instrumentation; **keep coverage floor 99 on publish gate** (do not drop without Kelby).
4. **android-cmake cache** — `tst_android_cmake` (~44 s): cache configure, narrow smoke, or label full android-cmake off the default gate.
5. **windeployqt reuse** — cache/reuse deploy dir when inputs unchanged.

Also include: confirmed phase map (configure / ninja / windeployqt / pre-ctest / ctest / coverage); ranked cut list with estimated minutes saved (warm vs cold); iterate done-when (≤5 min warm goal) vs gate done-when (full 135 + coverage 99, aim ≤8 min warm); risks (flaky QML under `-j`, false greens if labels skip too much, MSVC coverage quirks).

## Non-goals

- Rewriting the whole suite.
- Dropping publish-gate coverage floor without Kelby.
- Hiding failures by skipping red tests.

## Output

Write full survey to ResultPath:

`D:\Projects\TripPlanner\docs\reviews\wave-verify-ui-perf\00-survey.md`

(spark-a: `/home/kelby/projects/TripPlanner/docs/reviews/wave-verify-ui-perf/00-survey.md`)

End the file with exactly:

```
FL_VERIFY_UI_PERF_SURVEY_DONE
```
