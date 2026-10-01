# TP-7 — Memories screen voyage stats (Brief 27 PR Plan, PR 3) — **BLOCKED**

**Status: BLOCKED — exited without editing.** The prompt's line-1 gate reads: "If `client/qml/VoyageStatsCard.qml` is missing (TP-6), write a blocked report and exit without editing." That file is missing from this tree, so per the gate this job produced **no source edits, no tool changes, no `verify-ui.ps1` changes, and no commits.** This report is the only file written.

## Gate evaluation (2026-09-22)

1. **`client/qml/VoyageStatsCard.qml` does not exist.** `ls` → `No such file or directory` on the current checkout (`tp-9-intown-interview`).
2. **The file has never existed in this repository's history.** `git log --all --oneline -- client/qml/VoyageStatsCard.qml` is empty across every local branch (`master`, `tp-1-viewmodel-phrases`, `tp-4-sync-pull`, `tp-5-voyage-stats-vm`, `tp-8-prepare-readiness-cards`, `tp-9-intown-interview`). A filesystem-wide case-insensitive search finds only `client/memories/VoyageStatsService.{h,cpp}` — the TP-5 ViewModel-side service, not the TP-6 card.
3. **TP-6 itself never ran.** Its own report (`docs/reviews/tp-6-voyage-stats-card.md`) is marked **BLOCKED** with zero edits: TP-6 was gated on TP-5/TP-1 landing on `origin/master`, which is unreachable from this box (no `refs/remotes/origin/*`; GitHub answers `Repository not found`), and the fleet's reconciliation notes confirm `origin/master` still has no TP-N content.
4. Consequently the dependency chain TP-6 ← TP-5 ← TP-1 is unlanded end-to-end. TP-7's slice depends on the card component and its contract (placement `voyageStatsAvailable && !trashOpen`, decoupled from `showingEmpty`, no restyle); integrating a card that does not exist would mean silently doing TP-6's work under TP-7, which the gate exists precisely to prevent.

## What was NOT done (per the blocked-exit rule)

- No edit to `client/qml/MemoriesScreen.qml` (no card include, no `voyageStatsAvailable && !trashOpen` bind, no decoupling from `showingEmpty`).
- No `client/tools/word_budget_check.py` changes — this also preserves the "avoid fighting TP-3" constraint; that file already exists from TP-3 and remains untouched.
- No `verify-ui.ps1` changes, no QML test changes (`client/tests/qml/tst_memories_screen.qml` untouched).
- No branch, no commits, no restyling of any card.

## How to unblock

1. Land the stack from a box with push access, per `docs/reviews/tp-land-github.md`: TP-1 (`tp-1-viewmodel-phrases`) → TP-5 (`tp-5-voyage-stats-vm`, whose commits add `VoyageStatsService` and the `voyage*` binds) → then re-run TP-6 to TDD and create `client/qml/VoyageStatsCard.qml` and register it in `client/CMakeLists.txt`.
2. Once `client/qml/VoyageStatsCard.qml` exists on the integration base, re-run this TP-7 job: add the card at the top of `MemoriesScreen.qml` gated on `voyageStatsAvailable && !trashOpen` (decoupled from `showingEmpty`), add only the Memories/voyage binds to `word_budget_check.py`, update `verify-ui.ps1`, and open the PR titled `TP-7 Memories screen voyage stats` (filer `Travel, Cursor Cloud`).
