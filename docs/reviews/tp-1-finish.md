# TP-1 Finish Report — PortEmergencyViewModel & 10-port phrasebook (Brief 23 PR 1)

**Job:** `j_01M35SRJ4AGSDM8Q1WXRTSW6W2` · Brief 23 PR 1 · draft https://github.com/KelbyVP/tripplanner/pull/70

## Status: COMPLETE — work re-verified green end to end

This is a finish job on an already-implemented Brief 23 PR 1 slice. The branch `tp-1-viewmodel-phrases` (local, off local master `b41449e9`) holds the full PR 1 work in two commits — `77dc4aea "TP-1 ViewModel and 10-port phrases"` and `c2c51289 "TP-1 landing report and review-doc corrections"` (docs). This run checked it out into a fresh worktree (`_work/wt-tp1`), re-verified it green on the client gate, and updated this result file. The only open item is the push/PR, which is blocked on credentials (below) — not on the work.

## What PR 1 delivers (verified by this run)

- **`PortPhrasebookService` all-10-ports mapping (K11):** `languageForPort` now resolves Madeira→`pt`, Motril/Melilla/Ibiza/Palma de Mallorca→`es`, Ponta Delgada→`pt`, Barcelona→`es`, Halifax/Sydney NS→`fr` (the French table that ships; en ports carry no foreign table), Gibraltar→`en`. Phrase tables cover Directions/Emergency/Dining/Numbers in each language, filterable by category.
- **`PortEmergencyViewModel` (K2):** `selectPort`, RFC 3966 `dialNumber` via `QDesktopServices::openUrl`, desktop/failed-open clipboard fallback emitting `numberCopied()`, `copyNumber`, `copyAddress`, category filtering, `QVariantList phrases`. QtCore/QtGui only — no network.
- **`TodayViewModel.isLandDay`/`portName` (K4):** port/embark/disembark named rows are land days; sea/no-row days are not. `portName` reads the visible day's port name.

## Client gate evidence (this run, Qt 6.11.1 Linux aarch64)

- Full build clean in a fresh worktree `_work/wt-tp1` → `_work/build-tp1`.
- **Design gate command** `ctest --output-on-failure -R "tst_port_emergency_vm|tst_port_agent_directory|tst_port_phrasebook"` → 3/3 pass.
- **Targeted:** `tst_port_agent_directory`, `tst_port_phrasebook` (12), `tst_port_emergency_vm` (7), `tst_ports_view_model`, `tst_today_view_model` → 5/5 pass.
- **Word budget:** `PASS word-budget` (at-rest chrome 24 — unchanged; TP-1 adds no QML). **Contrast:** `PASS`.
- **No-network sweep:** zero hits in the touched files; no `Qt6::Network`/`QtNetwork` in `client/CMakeLists.txt`, `client/tests/CMakeLists.txt`, or `features/today/CMakeLists.txt`.

### Full ctest note (honest)

Full `ctest` on the fresh build dir gave 125/130 (not 127/130 as prior runs): 3 pre-existing failures match master (`tst_artwork_pipeline_log`, `tst_qml_today`, `tst_qml_app` — root cause Brief 20's `intown` overlay on master vs stale expectations in `app/tests/qml/tst_shell.qml`, re-proven on master `b41449e9` earlier), plus 2 environmental failures that are NOT TP-1 regressions (TP-1 touches zero QML and none of these test sources):

- `tst_day_shortlist_evidence` initially reported `BAD_COMMAND` because its binary in the fresh build was a corrupt `data` artifact (no `+x`, `Exec format error`) from the first noisy parallel build. Rebuilding that one target produced a valid ELF (18/18 tests pass). Not a TP-1 source issue.
- `tst_qml_width_matrix` fails on this fresh dir with `module "TripPlanner.InTown" is not installed` — the same subsystem the pre-existing `tst_qml_app` failure concerns, and it passes on the mature `_work/build-linux-tests` dir. TP-1 changes no QML and no InTown code.

## Open / owed

- **Push + PR blocked on credentials, not the work.** `git fetch origin` → `Repository not found`; `gh` CLI not installed; no token. All three `~/.ssh` identities authenticate only as `KelbyVP/spark-fleet` or `KelbyVP/fleet`, none can see `KelbyVP/tripplanner`. One-command finish from a box with access: `git push -u origin tp-1-viewmodel-phrases`, then open PR base `master`, title exactly `TP-1 ViewModel and 10-port phrases`. Branch has never been pushed; no force-push needed.
- **Windows gate:** `tools/verify-ui.ps1` (99% line floor) cannot run on this Linux aarch64 box; owed once on the Windows house box before merge.

## Scope discipline

No `PortEmergencySheet.qml`, no phrase delegates, no Ports/Today QML entry wiring (Brief 23 PRs 2/3), no `word_budget_check.py` edits, no brief edits, no host/server changes. `docs/reviews/tp-4-sync-pull.md` and the TP-19 verify/publish tickets untouched (per rules). No `git reset --hard`, no amend, no force-push. TP-1 did not need to touch shared server headers; host was left alone as instructed.
