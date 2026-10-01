# TP-2 — Port emergency sheet QML (Design Brief 23, PR 2) — **BLOCKED**

**Status: BLOCKED — precondition not met.** The gate for this slice requires `PortEmergencyViewModel` to be on `origin/master` (TP-1 landed). It is not: TP-1 exists only as unpushed local commits, `origin/master` is unreadable from this box, and even local `master` does not contain the TP-1 commit. Per the TP-2 brief, this report records the blocker and **no files were edited** — no QML, no CMake changes, no tests were written. The report file itself is the only file touched.

## Gate evaluation: `PortEmergencyViewModel` on `origin/master`

Every check fails or, at best, cannot confirm TP-1 on the remote — and the best available direct evidence says it is absent:

1. **No `origin/master` ref exists locally.** `git rev-parse --verify origin/master` → `fatal: Needed a single revision`. `git for-each-ref` shows only local heads (`master`, `tp-1-viewmodel-phrases`, `tp-4-sync-pull`, `tp-5-voyage-stats-vm`, `tp-8-prepare-readiness-cards`, `tp-9-intown-interview`); there are no `refs/remotes/origin/*` refs at all.
2. **The remote cannot be read from this box.** `git fetch origin master` (SSH deploy identity) → `Please make sure you have the correct access rights and the repository exists.`; HTTPS fetch → `could not read Username for 'https://github.com'`; `gh` CLI is not installed. This matches yesterday's reconciliation findings exactly.
3. **Yesterday's reconciliation already answered this.** `docs/reviews/tp-land-github.md` (dated Mon Sep 21 2026, checkout `house`, branch `tp-1-viewmodel-phrases`) records a **push-blocked landing**: TP-1's commit `77dc4aea` ("TP-1 ViewModel and 10-port phrases") plus docs commit `c2c51289` exist only on the local branch `tp-1-viewmodel-phrases`; "nothing could be pushed and no PR could be opened"; and per the ticket, "`origin/master` has no `PortEmergencyViewModel`, no TP-N files, and the only open PR is #68 (PocketBase)."
4. **Even local `master` lacks TP-1.** `git branch --contains 77dc4aea` lists only `tp-1-viewmodel-phrases`, `tp-5-voyage-stats-vm`, `tp-8-prepare-readiness-cards`, `tp-9-intown-interview` — **not** `master`. `git ls-tree -r master` contains no `PortEmergencyViewModel` files; local `master` still sits at the brief-20 tip `b41449e9`. So TP-1 has not merged anywhere, local or remote.
5. **The VM files exist only on the TP branch/working context.** `client/PortEmergencyViewModel.{h,cpp}` are present on disk via the stacked TP branches, which is precisely the unlanded state described above.

## Additional environmental blocker (would apply even if TP-1 were landed)

The slice's own exit criteria are unreachable on this box: the TP-1/TP-5/TP-8 reconciliation proved there is **no working credential** for `git@github.com:KelbyVP/tripplanner.git` (deploy keys here authenticate only to `KelbyVP/fleet` and `KelbyVP/spark-fleet`; no `gh`, no HTTPS token, no `~/.netrc`/`~/.git-credentials`/`GITHUB_TOKEN`). So "push and open the PR when verify-ui is green" could not complete here regardless. Also, `tools/verify-ui.ps1` is a Windows/MSVC/OpenCppCoverage gate and cannot run on this Linux aarch64 box (documented in `tp-land-github.md` §Gates); the runnable Linux equivalent used by prior slices is the build + `ctest` from `_work/build-linux-tests`.

## What was NOT done (per the blocked-exit rule)

- No `client/qml/emergency/PortEmergencySheet.qml`, no `client/qml/emergency/PhraseCardDelegate.qml` created.
- No `client/CMakeLists.txt` edit, no QML resource registration.
- No test files written, no TDD cycle started.
- No edits to PortsScreen, TodayScreen, `word_budget_check.py`, or anything else.
- No commits made; this report is left untracked, consistent with TP-10's blocked report precedent (`docs/reviews/tp-10-capture-serializer.md`).

## How to unblock

1. From a box with repository access, push the stacked branches per `tp-land-github.md` §"How to land": `git push -u origin tp-1-viewmodel-phrases` and open PR **"TP-1 ViewModel and 10-port phrases"** (base `master`; filer identity `Travel, Cursor Cloud`; do **not** request Kelby as reviewer); run the Windows gate `tools/verify-ui.ps1` before merge.
2. After that PR merges, `origin/master` will contain `PortEmergencyViewModel` and the TP-2 gate passes.
3. Re-run TP-2: TDD QML slice per Design Brief 23 PR 2 (K1, K5, K8, K9) — `client/qml/emergency/PortEmergencySheet.qml` + `PhraseCardDelegate.qml` bound to the TP-1 ViewModel, 16 dp scrim at 60% opacity, 56 dp call button in `Skin.penRed`, All/Emergency/Directions/Dining/Numbers pills, three-line phrase cards, copy toast, isolated `emergency/` directory, QML resources only in `client/CMakeLists.txt` — then push branch `tp-2-emergency-sheet` and open PR **"TP-2 Port emergency sheet QML"**.
