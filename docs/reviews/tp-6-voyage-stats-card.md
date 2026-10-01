# TP-6 — Voyage stats card QML (Design Brief 27 PR Plan PR 2) — **BLOCKED**

**Status: BLOCKED — both preconditions unmet.** The slice's line-1 gate requires the TP-5 voyage stats properties on `origin/master`, and its second gate requires TP-1's `PortEmergencyViewModel` in `client/CMakeLists.txt` on `origin/master`. Neither is on `origin/master`: the remote cannot even be read from this box, the fleet's own latest GitHub reconciliation states origin/master has no TP-N content, and even local `master` (brief-20 tip `b41449e9`) carries neither. TP-5 exists only as unpushed local commits on `tp-5-voyage-stats-vm`/`tp-8-prepare-readiness-cards`. Per the gate — and per the directly analogous TP-2 precedent — this report records the blocker and **no files were edited**: no QML, no `client/CMakeLists.txt` change, no tests, no branch, no commit. This report file is the only file touched.

## Gate evaluation (fresh, this run, 2026-09-22)

**Gate 1 — TP-5 voyage stats properties on `origin/master`: FAIL.**

1. **No `origin/master` ref exists locally.** `git rev-parse --verify origin/master` → `fatal: Needed a single revision`; `git for-each-ref refs/remotes` is empty — there are no `refs/remotes/origin/*` refs at all.
2. **The remote cannot be read from this box.** `git fetch origin` and `git ls-remote origin` → `ERROR: Repository not found. Please make sure you have the correct access rights and the repository exists.` This matches the documented credential situation in `docs/reviews/tp-land-github.md` (deploy keys here answer only for `KelbyVP/fleet` and `KelbyVP/spark-fleet`; no `gh`, no HTTPS token).
3. **The fleet's latest GitHub measurement says TP content is absent.** The GitHub-reconciliation ticket context (`_work/fleet-prompts/j_01M33MQAX7B90ZNY36W2ZFM705.prompt`) states: "GitHub origin/master still has no PortEmergencyViewModel, no TP-N PRs (only open PR is #68 PocketBase)" — and `tp-land-github.md` records that nothing was ever pushed (push-blocked landing).
4. **TP-5 exists only as unpushed local commits.** `git branch --contains 5ef19a98` ("TP-5 wire voyage stats into MemoriesViewModel") lists only `tp-5-voyage-stats-vm` and `tp-8-prepare-readiness-cards`. The properties (`voyageStatsAvailable`, `voyageDistanceLine`, … in `client/memories/MemoriesViewModel.h:145-155`) are present on those stacked branches only.
5. **Even local `master` lacks TP-5.** `git show master:client/memories/MemoriesViewModel.h | grep -c voyageStatsAvailable` → `0`; local `master` sits at the brief-20 tip `b41449e9`, before TP-1.

**Gate 2 — `client/CMakeLists.txt` on `origin/master` contains `PortEmergencyViewModel`: FAIL.**

- `git show master:client/CMakeLists.txt | grep -c PortEmergencyViewModel` → `0`; no remote ref exists to show instead, and the best evidence (items 2-3 above) says origin/master equals or predates this state with no TP-1 merge. `PortEmergencyViewModel.cpp` is registered at `client/CMakeLists.txt:22` only on the unpushed TP branches (`tp-1-viewmodel-phrases` and everything stacked on it).

## Precedent applied

- **TP-2 (`docs/reviews/tp-2-emergency-sheet.md`) is the controlling precedent**: a line-1 "BLOCK unless on origin/master" gate over the same unreachable-origin environment was evaluated and the job exited with a blocked report and zero edits. This prompt uses the same absolute gate shape (unlike TP-9's conditional "if you add CMake sources" phrasing), so TP-2's handling governs, not TP-9's.
- **TP-10 (`docs/reviews/tp-10-capture-serializer.md`)** blocked the same way on an unlanded prerequisite (TP-4).

## Why the gate exists and why it still bites here

TP-6 PR 2 registers `qml/VoyageStatsCard.qml` under `TripPlannerMemories` in `client/CMakeLists.txt` — the same file TP-1 edits. Landing this PR before TP-1 (and TP-5, whose ViewModel properties the card binds) would either conflict with TP-1's CMake hunk or bind QML to properties origin/master does not carry. The fleet's landing order (`tp-land-github.md` §"How to land") is master → TP-1 → TP-5 → TP-8; TP-6 must run after TP-5 lands.

## What was NOT done (per the blocked-exit rule)

- No `client/qml/VoyageStatsCard.qml` created; no QML test written; no TDD cycle started.
- No `client/CMakeLists.txt` edit (no `TripPlannerMemories` QML_FILES registration).
- No `client/tools/word_budget_check.py` edit (the card's `Memories.voyage*` binds remain unregistered, as PR 2 would have added them).
- No branch created (nothing off `tp-5-voyage-stats-vm`), no commits, no resets, no force-push.
- `MemoriesScreen.qml`, `MemoriesViewModel.*`, `VoyageStatsService.*`, and all `PortEmergency*`/emergency QML untouched.

## How to unblock

1. From a box with repository access, land the stacked branches per `tp-land-github.md`: push `tp-1-viewmodel-phrases` → PR **"TP-1 ViewModel and 10-port phrases"** (base `master`), then `tp-5-voyage-stats-vm` → PR **"TP-5 Voyage stats ViewModel wiring"** (rebased onto master once TP-1 merges). Filer identity: `Travel, Cursor Cloud`; do not request Kelby as reviewer; run the Windows gate `tools/verify-ui.ps1` before merge.
2. Once TP-5 (hence TP-1) is on `origin/master`, re-run TP-6: TDD the card — failing QML test first (`client/tests/qml/tst_voyage_stats_card.qml` against the `TripPlannerMemoriesplugin` in `tst_qml_client`), then `client/qml/VoyageStatsCard.qml` (Rectangle on `Skin.card`/`Skin.rule`, header + four metrics + span strip from `Memories.voyage*` binds only, `visible: Memories.voyageStatsAvailable && !Memories.trashOpen`, zero text literals), register it in `client/CMakeLists.txt` under `TripPlannerMemories`, register the ten binds in `word_budget_check.py`, run the local Linux gates (word budget, contrast, build + ctest from `_work/build-linux-tests`) and `verify-ui.ps1` on the Windows house box.
3. Push branch `tp-6-voyage-stats-card` and open PR **`TP-6 Voyage stats card QML`** (filer `Travel, Cursor Cloud`).
