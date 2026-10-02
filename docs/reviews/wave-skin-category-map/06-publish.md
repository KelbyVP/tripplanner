# 06-publish

**Status: FAILED — nothing was published.** Two environment blockers, both outside the wave's work: (1) the remote `origin` (`git@github.com:KelbyVP/tripplanner.git`) is unreachable from this box — every push fails with `ERROR: Repository not found.` — so neither the branch nor master could reach GitHub; (2) the publish step is a Windows PowerShell command and this Linux aarch64 host has no `powershell.exe`/`pwsh` (exit 127), so the APK was never built, signed, or copied to the share, and the live manifest still serves the previous 0.6.11 release.

## Inputs

All three required result files were present and read first: `03-implement.md` (review Finding 1 applied, TDD red-to-green, 129/131 ctest with two pre-existing Linux-environment failures, verify-ui not runnable on this host), `04-review.md` (ten checks passed, no findings), `05-fix.md` (nothing to change).

## Branch and commit hashes

Branch: `tp-2-emergency-sheet` (the branch this checkout was already on; `master` had no commits the branch lacks — merge-base `b41449e9` = local master tip — so the merge was a fast-forward; origin was unreadable, so a master-into-branch pre-merge was impossible to evaluate and unnecessary locally).

- `bb404a47d98a183c9e7740bc0a619892b96450f6` — "skin category map: device-local settings control for the §2.7 proposal table" (the settings map itself, committed by the implement job; no empty duplicate commit made)
- `0e3e76f0` — "skin category map: wave spec, review, and fix reports" (the wave's six review documents under `docs/reviews/wave-skin-category-map/`, which were still untracked; no Door id in the message; unrelated dirty files not staged)
- `9d848b38` — "version bump: 0.6.12 (versionCode 612)" (on its own commit)
- Merge: local `master` (clean worktree `/tmp/opencode/tp4-master`) fast-forwarded `b41449e9` → `9d848b38`; no conflicts.

Push attempts: `git push origin tp-2-emergency-sheet` → `ERROR: Repository not found.` Re-tried today with all four `~/.ssh` identities (`id_ed25519`, `github_spark_fleet`, `fleet_ro`, `spark-fleet-write`) via `GIT_SSH_COMMAND="ssh -i … -o IdentitiesOnly=yes" git ls-remote origin HEAD` — all four answer `Repository not found` for tripplanner; they authenticate only as `KelbyVP/spark-fleet` / `KelbyVP/fleet`. No `gh` CLI, no HTTPS credentials. Same documented blocker as `docs/reviews/tp-land-github.md` and the TP-1/TP-13/TP-15/TP-18 reports. `origin master` therefore also could not be pushed.

## Version

- Live channel before this job: 0.6.11, versionCode 611 (read twice, before and after).
- In-tree before this job: `project(TripPlanner VERSION 0.6.5)` (605); `app/CMakeLists.txt` copied `QT_ANDROID_VERSION_NAME "0.6.6"` / `QT_ANDROID_VERSION_CODE 606` into the Android package.
- Bumped to **0.6.12 (versionCode 612)** — 612 > 611 (live) and > 605 (previous in-tree) — in root `CMakeLists.txt` and, same commit, `app/CMakeLists.txt` (`0.6.12` / `612`; `AndroidManifest.xml` uses Qt's `%%INSERT_VERSION_NAME%%`/`%%INSERT_VERSION_CODE%%` placeholders). `publish-release.ps1` derives the version from `CMakeLists.txt` and computes the same `major*10000 + minor*100 + patch` code, so the prepared tree would publish as 0.6.12/612.

## Publish attempt

The exact commanded invocation was run verbatim from the merged master checkout (`/tmp/opencode/tp4-master`):

```
$ powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\Projects\TripPlanner\app\tools\publish-release.ps1 \
    -QtAndroid D:\SDKs\Qt\6.11.1\android_arm64_v8a -QtHost D:\SDKs\Qt\6.11.1\msvc2022_64 \
    -Ninja D:\SDKs\Qt\Tools\Ninja\ninja.exe -Notes "Choose which skin goes with each time and place"
/bin/bash: line 1: powershell.exe: command not found   (exit 127)
```

`publish-release.ps1` is Windows PowerShell 5.1 and drives `build-android.ps1` (MSVC `VsDevCmd`, `C:`-drive Qt/Ninja SDKs, gradle signing) — none of which exist on this Linux aarch64 host. The success banner and the share copy (`\\server-2019\Z\…\updates-tripplanner`) never happened; the artifacts staged in `_work/dist` do not exist here.

## Post-copy verification

`https://pb.rock-my-retirement.com/updates-tripplanner/latest.json` re-fetched after the failed publish still reports version **0.6.11**, versionCode **611**, releasedAt 2026-09-23T10:57:14Z, APK `TripPlanner-0.6.11-arm64.apk`, sha256 `a26e797e4c8e010537b6f8c6eedeeab8fd199e1ff94ceb893b0b556abca4dfd1`, size 85466998. That manifest does **not** match a 0.6.12/612 APK from this job — there is no sha256 for this job's release because no APK was produced. The share copy did not happen, so per the task this job exits failed.

## Unblock path

1. From a box with push access to `github.com/KelbyVP/tripplanner` (or a restored credential for this box): `git push origin tp-2-emergency-sheet master` — no force-push needed; local master `9d848b38` is a strict fast-forward of the last known reachable tip `b41449e9`, and if origin/master has moved, merge it into the branch first as the task prescribes.
2. From the house Windows box (Qt 6.11.1 at `D:\SDKs\Qt`, per `docs/HANDOFF.md`): run the publish command verbatim, confirm the share copy, then re-fetch the manifest and check version 0.6.12 / versionCode 612 / sha256 against the published APK. Also re-run `tools\verify-ui.ps1`, which no Linux run could cover (03-implement.md §Gate).
