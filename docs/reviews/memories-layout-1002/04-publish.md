# memories-layout-1002 — 04-publish

**EXIT FAILED — NOT PUBLISHED.**

The gate for this ticket is explicit: publish only when `03-fix.md` says SHIP.
`03-fix.md` ends with **DO-NOT-SHIP** (its "Verdict" section, final line), so
the release path was not taken.

## Reason

`03-fix.md` records one **BLOCKING — REMAINS** finding:

1. **`tools/verify-ui.ps1` was never executed** on the release candidate
   `6ebf4bfa82be9d0c00b4ab00430951c1dd6310f5`. The fix host (Linux arm64) has
   no PowerShell of any kind, no MSVC/VsDevCmd, no OpenCppCoverage, and no
   `C:\Qt` kit, so the Windows-only UI gate could not run there. It was
   invoked once (`pwsh tools/verify-ui.ps1`) and died with `command not found`
   (exit 127); no run of the gate exists after that job either.

`03-fix.md` states the release condition directly: *"Release stays blocked
until the Windows runner executes `tools/verify-ui.ps1` by itself on
`6ebf4bfa82be9d0c00b4ab00430951c1dd6310f5` and it passes."* That condition is
not met, so this ticket must not ship.

Finding 2 (restore unreachable on an empty library) is fixed and green at
`6ebf4bfa` per `03-fix.md`; only the gate-execution blocker stands.

## What was NOT done

Per the DO-NOT-SHIP gate, none of the publish steps were performed:

- No fast-forward of `origin/master` to `6ebf4bfa82be9d0c00b4ab00430951c1dd6310f5`;
  no push of `HEAD:master`. No force-push anywhere.
- No version bump: root `CMakeLists.txt` still reads
  `project(TripPlanner VERSION 0.6.31 LANGUAGES C CXX)`; no
  `release: 0.6.40 (versionCode 640)` commit was created;
  `app/android/build.gradle` was not touched.
- No fresh detached worktree was created for a publish; no build or signing
  was attempted on any host; `tools/verify.ps1` and `tools/verify-ui.ps1`
  were not run.
- The dirty trees and untracked `docs/reviews/` files were left exactly in
  place.

## State at close (read-only checks)

- Live channel `https://pb.rock-my-retirement.com/updates-tripplanner/latest.json`
  still shows **version 0.6.39 / versionCode 639** — unchanged, as required for
  a non-publish. No APK, sha256, or size was written anywhere.
- `master` and `origin/master` both still at
  `7fe14976573e228f9f2c402fd4dcb49b26ba4a2c`.
- Release candidate remains parked on `origin/fix/memories-layout-1002` at
  `6ebf4bfa82be9d0c00b4ab00430951c1dd6310f5`.

## Path to publish

1. Run `tools/verify-ui.ps1` **by itself** (never alongside
   `tools/verify.ps1`) on a Windows runner against
   `6ebf4bfa82be9d0c00b4ab00430951c1dd6310f5`, and record a pass.
2. Re-run this publish ticket; it should then find SHIP in the fix report and
   proceed with the 0.6.40 / versionCode 640 release.

FLEET_DONE
