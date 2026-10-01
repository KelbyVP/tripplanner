# TP-3 report — Ports and Today emergency entry (Brief 23, PR 3)

**Status: BLOCKED — gate failed. No files were edited; no commit, push, or PR was made.**

TP-3 was to add the Ports/Today entry points per Brief 23 PR 3: in `client/qml/PortsScreen.qml` a narrowed row MouseArea (`parent.width - 56`) with an emergency button (z: 2) that opens the sheet without calling `Ports.activateRow()`; in `features/today/qml/TodayScreen.qml` an ashore chip visible on `Today.isLandDay` opening the sheet for `Today.portName`; and `client/tools/word_budget_check.py` CONTENT/ALLOWED entries for `Today.isLandDay`, `Today.portName`, `Today.portInfoLabel` with `CHROME_BUDGET` 23. The task's BLOCK gate requires TP-1 (`PortEmergencyViewModel`) to be on `origin/master` and TP-2 (`client/qml/emergency/PortEmergencySheet.qml`) to exist before any file is edited. Both conditions failed, so the job exits here per the block instruction.

## Gate evidence

**Condition A — TP-1 on `origin/master`: FAIL (unverifiable / not present).**
- `git branch -r` returns nothing: the clone has zero remote-tracking refs; `git rev-parse --verify origin/master` fails (`ORIGIN_MASTER_MISSING`).
- `git fetch origin` fails outright: `ERROR: Repository not found.` for `git@github.com:KelbyVP/tripplanner.git` — the remote is unreachable or access was revoked, so `origin/master` cannot be consulted at all.
- TP-1 artifacts exist only on the local branch tip: commit 77dc4aea ("TP-1 ViewModel and 10-port phrases", landed via c15ef9a6) adds `client/PortEmergencyViewModel.cpp/.h` and registers it in `client/CMakeLists.txt`. That is local state, not `origin/master`.

**Condition B — `client/qml/emergency/PortEmergencySheet.qml` (TP-2): FAIL (missing).**
- The `client/qml/emergency/` directory does not exist in the working tree (`ls: cannot access 'client/qml/emergency/': No such file or directory`).
- `git log --all --oneline -- client/qml/emergency/` is empty: the sheet has never existed on any local ref.
- An untracked sibling report `docs/reviews/tp-2-emergency-sheet.md` is present, suggesting a TP-2 job ran, but its output never landed in this tree (and could not have been pushed, given the remote is gone).

Either condition alone triggers the block; both are failed.

## What is needed to unblock

1. Restore or repoint the git remote (the configured `origin` URL returns "Repository not found") so `origin/master` can be fetched and TP-1's landing verified there.
2. Land TP-2: `client/qml/emergency/PortEmergencySheet.qml` must exist in this tree (per the TP-2 report in `docs/reviews/`, it was apparently produced but not landed here).
3. Re-run TP-3 once both hold; the implementation plan above is unchanged and tests-first still applies.
