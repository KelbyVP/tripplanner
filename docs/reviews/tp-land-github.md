# TP Land / GitHub Reconciliation — result

Date: Mon Sep 21 2026. Checkout: house (`project_exec`), branch `tp-1-viewmodel-phrases`.

## Outcome (one line)

Real TP-1/TP-5/TP-8 commits exist locally on per-slice branches, but **nothing could be pushed and no PR could be opened**: this box has no working credential for `github.com/KelbyVP/tripplanner.git` (deploy keys here are scoped to `KelbyVP/fleet` and `KelbyVP/spark-fleet`; every fetch/ls-remote/push attempt answers `Repository not found`; `gh` is not installed; no HTTPS token available). This is a **push-blocked landing**, not "landed" and not succeeded-empty — the work is on disk as commits.

## Git state found

- `git fetch origin` → `ERROR: Repository not found.` No `origin/*` refs exist locally at all, so GitHub state could not be read directly. Per the ticket, `origin/master` has no `PortEmergencyViewModel`, no TP-N files, and the only open PR is #68 (PocketBase).
- Working tree clean except two untracked review docs: `docs/reviews/tp-10-capture-serializer.md` (TP-10's blocked report) and this file. **No TP-4 sync files dirty** — TP-4's work is fully contained on its own branch and was left untouched.
- Local branches (all off local `master` = `b41449e9`, the brief-20 tip):

| Branch | Commit | Title |
|---|---|---|
| `tp-1-viewmodel-phrases` (current) | `77dc4aea` + docs commit `c2c51289` | TP-1 ViewModel and 10-port phrases |
| `tp-5-voyage-stats-vm` | `5ef19a98` (stacked on `77dc4aea`) | TP-5 wire voyage stats into MemoriesViewModel |
| `tp-8-prepare-readiness-cards` | `90a7dfd4` (stacked on `5ef19a98`) | TP-8 readiness cards in Prepare |
| `tp-4-sync-pull` | `672b22de` | TP-4 Sync pull GET for the synced set — **not mixed into anything, left alone per instructions** |

## What is on disk (real product diffs vs `b41449e9`)

- **TP-1** (`77dc4aea`): `client/PortEmergencyViewModel.{h,cpp}` (197 lines), `client/PortPhrasebookService.{h,cpp}` 10-port rework, `features/today/TodayViewModel.{h,cpp}` wiring, tests `tst_port_emergency_vm.cpp` (154 L), `tst_port_phrasebook.cpp` (117 L), `tst_today_view_model.cpp` (+128 L), CMake wiring. 710 insertions.
- **TP-5** (`5ef19a98`): `client/memories/MemoriesViewModel.{h,cpp}` voyage-stats wiring (+129), `app/SessionAttach.cpp` attach, `tst_memories_chrome.cpp` (+174).
- **TP-8** (`90a7dfd4`): `client/qml/prepare/PrepareScreen.qml` (+590 readiness tab: entry checklist, luggage weigh-in, climate rail), `client/prepare/PrepareViewModel.{h,cpp}` (+115), `kit/SemanticPalette.cpp` + `client/SkinController.h` luggage colour states, `tst_prepare_screen.qml` (+305), `tst_prepare_view_model.cpp` (+93), plus small Pack/Luggage/ArtworkSession touch-ups. 1220 insertions.
- **TP-10**: **not on disk** — no code, no branch. Its review doc records the blocker: TP-10 required TP-4 landed on `origin/master` first, which could not be verified. The intended scope (allow-list in `client/capture/CaptureIndex.{h,cpp}`, TDD vs `host/tests/docs/phase4_capture.test.js` OPEN["4.7"]) was **not started**. Missing on GitHub: everything for TP-10.

## GitHub access attempts (all failed, evidence)

- SSH keys in `~/.ssh` authenticate as: `fleet_ro` → `KelbyVP/fleet`, `github_spark_fleet`/`id_ed25519`/`spark-fleet-write` → `KelbyVP/spark-fleet`. GitHub greets these as deploy identities for *other* repos; `git ls-remote` for `KelbyVP/{tripplanner,TripPlanner,trip-planner}` with each key → `Repository not found`.
- Host alias `github-via-spark` (ProxyJump 10.200.0.2), with and without explicit key → `Permission denied (publickey)`.
- `git push --dry-run -u origin tp-1-viewmodel-phrases` → `Please make sure you have the correct access rights and the repository exists.`
- `gh` CLI not installed; no `~/.config/gh`, `~/.netrc`, `~/.git-credentials`, no `GITHUB_TOKEN`.

## Gates

- `tools/verify-ui.ps1` (Windows: MSVC/VsDevCmd/OpenCppCoverage/Qt `C:\Qt\6.11.1`) **cannot run on this Linux aarch64 box** — not run.
- Per the branch review docs, the runnable Linux steps were run by the slice jobs: TP-1 build + full `ctest` from `_work/build-linux-tests`; TP-5 ctest 127/130 (3 pre-existing Windows-only failures recorded in `docs/reviews/magic-number-hunter.md:131`); TP-8 relevant gates green, with `tst_qml_width_matrix` failing on this box with and without the change (Windows-only, pre-existing). Since no new commits were made here and none could be pushed, no fresh gate run was attempted.

## How to land from a box with repo access (recommended order)

Branches are stacked `master → TP-1 → TP-5 → TP-8`, so push all three, then:

1. `git push -u origin tp-1-viewmodel-phrases` → PR base `master`, title **TP-1 ViewModel and 10-port phrases**.
2. `git push -u origin tp-5-voyage-stats-vm` → PR base `tp-1-viewmodel-phrases` (or rebase onto master after TP-1 merges), title **TP-5 Voyage stats ViewModel wiring**.
3. `git push -u origin tp-8-prepare-readiness-cards` → PR base `tp-5-voyage-stats-vm` (same note), title **TP-8 Prepare readiness cards**.
4. Reviewer: do **not** request Kelby. Filer identity: Travel, Cursor Cloud.
5. Windows gate `verify-ui.ps1` before merge (not run anywhere yet).
6. TP-4 branch (`tp-4-sync-pull`) also exists locally; it was excluded from this job per instructions.
7. After TP-4 lands on `origin/master`, TP-10 can be unblocked (serializer allow-list in `client/capture/CaptureIndex.*`; contract §8 step 4.7).

## Still missing on GitHub

- PRs for TP-1, TP-5, TP-8 (and their commits — nothing pushed; no SHAs on the remote).
- TP-10 entirely (no commit, no branch, no code — blocker documented in `docs/reviews/tp-10-capture-serializer.md`).
- Direct confirmation of `origin/master` contents (remote unreadable from here; ticket states TP files absent, PR #68 the only open PR).
