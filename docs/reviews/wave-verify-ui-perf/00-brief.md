# wave-verify-ui-perf — brief

**Filer:** Cody · **Filed:** 2026-09-25 ~7:20 AM PT · **Machine:** Dad2023

## Goal

Cut Dad/GHA `verify-ui` wall time so the gate is useful without ~30+ minute sits. Prefer real wall-clock wins (parallelism, caching, labels/opt-in heavies, deploy reuse) — not hiding failures or dropping coverage floors.

## Timing source (cite)

- `docs/reviews/wave-awt-memories-post-save-empty/_verify-ui-aad7d1a8-timing.md` (copied into this wave as `01-timing.md`)
- Companion log: `_verify-ui-aad7d1a8.log` (PASS 135/135, coverage line 99)

### Key numbers (aad7d1a8 warm)

| Metric | Value |
|---|---|
| Wall clock | **~11.6 min** (06:37:22 PT → 06:48:59 PT, ~697 s) |
| ctest (135) | **366.88 s** serial (~6.1 min) — dominates wall |
| Slowest single | `tst_android_cmake` **~44 s** |
| Capture trio | photo + video + voice **~102 s** combined |
| Next tier | `tst_ashore_window` ~20 s; windeployqt/QML deploy ~2–3 min between ninja and ctest |

Cold / kill-overlapped paths feel much worse (~30+ min sits).

## Product

TripPlanner client `tools/verify-ui.ps1` + host/app tests. Kit: `D:\SDKs\Qt\6.11.1\msvc2022_64`.

## Wave order

1. **This job:** Door research survey → concrete PR proposals (`00-survey.md`).
2. Later (not this file): implement/PR only after survey clears — do not invent parallel test stacks.

## Hard locks

- TripPlanner only. Door: priority + difficulty only (**never** `assigned_model` / `prefer=*`).
- **Do not** drop publish-gate coverage floor 99 without Kelby.
- **Do not** hide failures by skipping red tests; cut via parallel ctest, label/opt-in heavies, local `-SkipCoverage`, android-cmake cache, windeployqt reuse.
- No surprise channel publish from this wave.
