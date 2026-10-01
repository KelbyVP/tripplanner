# Wave: wave-leave-by-ashore — 01 Spec (Finish / Verify / Reconcile Plan)

This wave does not re-spec the product. Per the survey recommendation, we continue from existing Briefs 12/13/14 and treat wave-leave-by-ashore as a finish-and-verify wave: reconcile the walk/taxi timing authority, re-pin live group status end-to-end on the AppFrame / post-021 schema, re-pin the all-aboard/ashore display and CHROME counts under the current Chartroom skin, and confirm the walk-pack provenance gates in the verify scripts still match the pipeline flow. This document is the plan for that work — touch points, done-when criteria, risks, and the test/pin list — not an implementation.

## Source Briefs

- Brief 12 — ashore window (`docs/design-brief-12-ashore-window.md`): seven `days` call-time columns, `assertDayAshore`, `AshoreWindow::format`.
- Brief 13 — leave-by engine (`docs/design-brief-13-leave-by.md`): pure `computeLeaveBy`, walk pack, cache, notifier, ViewModel tick.
- Brief 14 — group positions (`docs/design-brief-14-group-positions.md`): opt-in `checkins`, `GroupLine` staleness, four share slots, refusal lines, first-paint-empty.

## Work Item 1 — Reconcile the walk/taxi-minute authority

**State found:** Brief 13 K2/K15 make `LeaveByEngine` the one authority on walk/taxi minutes and QML a non-computer. `RouteMetricsService.{h,cpp}` (features/leave-by/) is a second consumer of `walk_manifest.json` with its own speed constants (4.5 km/h walk, 25 km/h + 4 min rank) and its own Haversine. Verification found it is **shipped-but-unwired**: nothing constructs it and no QML references it (grep over `*.qml` is empty). Two prior reviews already filed it — `docs/reviews/solid-modular-dsk-high.md` finding 7 ("shipped-but-unwired and duplicates the engine, DRY, medium") and `docs/reviews/magic-number-hunter.md` row C1.

**Plan:** delete, don't wire. Remove `RouteMetricsService.{h,cpp}`, `features/leave-by/tests/tst_route_metrics.cpp`, the `RouteMetricsService.cpp` line in `features/leave-by/CMakeLists.txt`, the `tst_route_metrics` registration in `features/leave-by/tests/CMakeLists.txt` (`tp_add_cpp_test(tst_route_metrics tst_route_metrics.cpp LIBRARIES TripPlannerLeaveBy)`, tests/CMakeLists.txt:21-22 — the test binary is registered there as its own target, so leaving it behind breaks CMake configure on a missing source file), and update the `TASK-CORE-06` row on `docs/tasks-board.md` to record removal. Deleting dead code is the smallest reconciliation: it removes the second authority instead of legislating a boundary around code nobody calls.

**Fallback (only if verification during this wave finds a real QML consumer):** keep the service, delete its private speed/rank defaults, and add a structural pin asserting the constants live only in `LeaveByEngine` — the boundary would then be pinned, not assumed. Also out of scope here: the `VoyageStatsService` Haversine clone (`client/memories/`) is a separate duplication finding from another wave's territory; note it on the board, do not fix in this wave.

**Touch points:** `features/leave-by/RouteMetricsService.{h,cpp}`, `features/leave-by/tests/tst_route_metrics.cpp`, `features/leave-by/CMakeLists.txt`, `features/leave-by/tests/CMakeLists.txt`, `docs/tasks-board.md`.

**Done-when:** no second walk/taxi speed table exists in `features/leave-by/`; `tools/verify-ui.ps1` and the leave-by test suite pass without it; a grep for `estimateWalkDuration|estimateTaxiDuration|haversineDistance` in `features/leave-by/` returns only engine-owned code.

## Work Item 2 — End-to-end verify + re-pin live group status (AppFrame / post-021)

**State found:** the Brief 14 chain exists — `kCheckinDescriptor` (`host/CheckinDescriptor.{h,cpp}`) → `DayTripRepository::shareCheckin` (host/DayTripRepository.h:114) → `LeaveByViewModel::setGroupFeed` — but the AppFrame shell, `021_trip_generalization.js`, and the sync pull channel (`cbfb6ef3`) postdate the brief's pins. Confirmed constants in tree: polling `kDefaultGroupRefreshMs = 15000` (host/DayTripRepository.cpp:23), staleness `kStaleFromMin = 45` / `kDropFromMin = 240` (features/leave-by/GroupLine.h:25,27), refusal table `LeaveByViewModel::shareRefusalLines()` (K25's five wordings), first-paint-empty via `m_hasFeed` rung-1 law (LeaveByViewModel.h:329).

**Plan — verify, then re-pin:**
1. Trace the full live path on the current shell: checkin POST → `checkins` collection (migration `016_checkins.js`) → group channel → `DayTripRepository` 15 s poll → `pullGroupFeed()` → `setGroupFeed` → `refreshGroupRows()`. Confirm `021_trip_generalization.js` did not change day/trip/scope resolution for the checkin descriptors.
2. Re-pin staleness (45 min → stale marker, 4 h → row drop) and the empty-feed law (first paint with `TP_URL` set and no rows shows the empty card naming everyone, not authored fixture names) against the AppFrame-hosted `LeaveByScreen.qml`.
3. Re-pin refusal lines: a repository with no channel refuses out loud; all five K25 wordings still reachable and unchanged.
4. Confirm the fixture path (`escape_day6.json` `groupRows`, `positionLabel: "GPS"`) still paints only as miss/look-lock data and never as last-good (K11/K23, `cacheEligible`).
5. Add the wave's fresh end-to-end pin at its named home: new test functions in `app/tests/qml/tst_shell.qml` — the AppFrame QML test, which already opens `leaveByScreen` through the frame and imports `TripPlanner.LeaveBy` — driving poll → staleness → refusal through the group-feed seam against the AppFrame-hosted screen (the screen-binding seam stays in `app/tests/qml/tst_leave_by_screen.qml`). The pin runs under the `tst_qml_app` ctest target (`app/tests/CMakeLists.txt:57`, `TripPlannerLeaveByplugin` already linked), i.e. inside `verify-ui.ps1`'s fail-closed ctest pass, not as an ad-hoc manual run.

**Touch points:** `host/DayTripRepository.{h,cpp}`, `host/CheckinDescriptor.{h,cpp}`, `host/pb_hooks/checkin_lib.js`, `host/pb_migrations/016_checkins.js`, `021_trip_generalization.js` (read-only for resolution behavior), `features/leave-by/LeaveByViewModel.{h,cpp}`, `features/leave-by/GroupLine.{h,cpp}`, `app/qml/AppFrame.qml`, `features/leave-by/qml/LeaveByScreen.qml`, `app/tests/qml/tst_shell.qml` (fresh end-to-end pin home).

**Done-when:** existing tests green (`tst_group_line`, `tst_leave_by_view_model`, `host/tests/checkin/*`, `host/tests/tst_group_channel.cpp`, `host/tests/tst_sync_pull_channel.cpp`, `host/tests/tst_day_trip_repository.cpp`); a fresh end-to-end pin exists unconditionally — new cases in `app/tests/qml/tst_shell.qml` covering poll-interval + staleness + refusal on the AppFrame path, run by the `tst_qml_app` ctest target under `verify-ui.ps1` — whether or not drift is found; no behavior drift found, or drift fixed and pinned.

## Work Item 3 — Re-pin all-aboard / ashore display and CHROME under Chartroom

**State found:** the Chartroom skin is `kit/SkinCatalogue.cpp` (`id = "chartroom"`); `AppFrame.qml` hosts `LeaveByScreen` via `leaveByOpen` with `onDarkPage` dark-page handling. Diary calendar got its own all-aboard treatment in `6881778a`; the Leave-by page was re-themed after Brief 13. The CHROME gate is `client/tools/word_budget_check.py` with `CHROME_BUDGET = 24` (line 25); note two stale "23 of 23" comment sites — `LeaveByViewModel.h:256` and `tst_leave_by_view_model.cpp:782` — comment drift to confirm or fix as part of the re-pin.

**Plan — re-pin, don't redesign:**
1. Paint-check the Leave-by page under Chartroom: ladder colors via `SemanticPalette`/`Skin` tokens, `borderColor` ladder, dark-page ground, and the blocked-state ladder (`ship clock unknown`, `walk time unknown`) still painted rather than blank.
2. Re-pin the diary calendar all-aboard column / `DayIdentityRow` + last-good extension and the Today diary-head `ashore 8:00 – 4:30` paint order (Brief 12 surface) under the same skin.
3. Confirm the CHROME count: `word_budget_check.py` at 24, `LeaveBy.*` constants (share labels, `subtractionLabel`) still name-known to the gate; fix both stale 23-of-23 comments — `LeaveByViewModel.h:256` and `tst_leave_by_view_model.cpp:782` — if the count confirms 24. The gate fires only on `total > CHROME_BUDGET` (`word_budget_check.py:276`), so a total of exactly 24 passes and the comments' "fails before the gate does" arithmetic is stale in the same direction; correct the counts and drop that rationale, keeping the structural no-literal assertions (`tst_leave_by_view_model.cpp:788-790`).

**Touch points:** `kit/SkinCatalogue.{h,cpp}`, `kit/SemanticPalette.cpp`, `kit/AshoreWindow.{h,cpp}`, `features/leave-by/qml/LeaveByScreen.qml`, `app/qml/AppFrame.qml`, Today diary surface (`features/today/`), `client/tools/word_budget_check.py`, `features/today/tests/tst_hero_chrome.cpp` (bound-chrome pin, registered in `features/today/tests/CMakeLists.txt:11`; `kit/tests/` holds `tst_frame_chrome.cpp`, a different pin).

**Done-when:** skin-related leave-by/ashore pins pass on Chartroom; CHROME gate passes; any comment drift corrected; no new chrome words introduced.

## Work Item 4 — Walk-pack provenance gates vs pipeline flow

**State found (both gates confirmed in tree):**
- `tools/verify-ui.ps1` §2d (lines 663-681) runs `client/tools/walk_pack_check.ps1` — `-SelfTest`, then `-Dir client/assets/leaveby -CMakePath ... -TripPath client/fixtures/escape_day6.json`. It requires `source` to be exactly `placeholder` or `pipeline`, recomputes per-port `sha256` on pipeline rows, and adds the TripPath coverage pass (every itinerary port call needs a manifest row with non-empty basis).
- `tools/verify.ps1` gates `host/tools/sync-walk-methods.mjs` (JSON/JS twin drift, line 153) and runs 15 `host/tests/walk/*` tests (contract, catalog, method_pack, lib, preview, enqueue, after_write, request, worker queue/lease, review, provider ×2, geodesic, export) — lines 426-440.

**Plan:** confirm the gated flow still matches the pipeline: `walks` T2 collection (migration `015_walks.js`, lease/review states) → `walk-worker.mjs` / `walk-request.mjs` / `walk-providers/` → `export-walk-bundle.mjs` (`source: "pipeline"`, `bundle_version 2026.08.25.1`, per-port basis sentences) → qrc `client/assets/leaveby/walk_manifest.json`. Verify no migration-era change (`021`–`023`) moved the export shape or the qrc asset path the gates read. Confirm the shipped fixture (`escape_day6.json` `travelMeta`, Halifax 17 min) still matches the pipeline manifest.

**Touch points:** `client/tools/walk_pack_check.ps1`, `tools/verify-ui.ps1`, `tools/verify.ps1`, `host/tools/walk-*.mjs`, `host/tools/export-walk-bundle.mjs`, `client/assets/leaveby/walk_manifest.json`, `client/fixtures/escape_day6.json`.

**Done-when:** both verify scripts pass unmodified or are amended only where the pipeline flow provably moved (with the gate's own rejection cases re-run via `-SelfTest`); provenance of every shipped port row is pipeline + sha256-verified.

## Non-goals (locked by the briefs)

This wave adds no features. Locked out by prior K-tables and the survey:

- **Live GPS positions** — Brief 14 K1/K24; `checkins` carries statuses and optional slack, never coordinates; `decideCheckinBody` rejects `lat`/`lon`/`coords` at the request hook.
- **Auto-publish** — Brief 14; sharing stays an explicit per-tap action through `shareStatus`.
- **Checkin coordinates** — same K1/K24 lock as live GPS; the two-half server check (`assertCheckinRefs` + hook) stays as-is.
- **Offline tiles/routing** — Brief 13 K1.
- **The §6.2 map pane** — not built, not specced here.
- Any item verification uncovers that is genuinely new (not covered by the Brief 12/13/14 K-tables) is split into a small addendum brief, not folded into this wave.

## Risks

1. **Dirty working tree.** `tp-2-emergency-sheet` carries unrelated uncommitted work (PortEmergencyViewModel, `020`/`022` migrations, untracked `023_trip_items.js`, untracked `docs/reviews/wave-*`). This wave's edits must not sweep those in; any commits are staged file-by-file.
2. **No remote access from this machine.** `gh` is not installed and `git ls-remote` fails (survey §Branches and PRs). Nothing in this wave merges or publishes; PR bookkeeping is out of reach and out of scope.
3. **Deletion risk (Work Item 1).** `RouteMetricsService` is on the tasks board as DONE (TASK-CORE-06); deleting it must be recorded on the board, and the fallback (pin-the-boundary) applies only if a consumer surfaces mid-wave.
4. **Comment/budget drift.** `LeaveByViewModel.h:256` and `tst_leave_by_view_model.cpp:782` cite a 23-of-23 chrome budget while the gate says 24. The re-pin must confirm the measured number and fix both comments, not silently trust either.
5. **Post-021 behavior drift.** `021_trip_generalization.js` moved day/trip/scope resolution after Brief 14's pins; the end-to-end trace (Work Item 2) is the check that the group feed did not silently re-route.
6. **PowerShell gates are Windows-run.** `verify.ps1` / `verify-ui.ps1` and `walk_pack_check.ps1 -SelfTest` must be executed in the normal Windows verify environment; results recorded here, not assumed.

## Test / pin list

| # | What | Where it lives |
|---|---|---|
| T1 | Engine is sole walk/taxi authority (structural: no second speed table after deletion) | grep pin + `features/leave-by/CMakeLists.txt` + `features/leave-by/tests/CMakeLists.txt` |
| T2 | Live group status end-to-end: poll 15 s → `setGroupFeed` → rows | `host/tests/tst_group_channel.cpp`, `host/tests/tst_sync_pull_channel.cpp`, `host/tests/tst_day_trip_repository.cpp`, `tst_leave_by_view_model` |
| T3 | Staleness 45 min / drop 4 h | `tst_group_line` (GroupLine.h:25,27), ViewModel re-pin |
| T4 | Refusal lines: five K25 wordings, repository-owned outcomes | `tst_leave_by_view_model::shareRefusalLines` |
| T5 | First-paint-empty: `TP_URL` set + empty feed = empty card, not fixture names | `tst_leave_by_view_model` re-pin |
| T6 | Fixture rows / GPS label only on miss/look-lock path | `tst_look_lock_plates`, `tst_leave_by_view_model` |
| T7 | Ashore window validation + display | `host/tests/ashore/*`, `AshoreWindow` tests, Today diary-head pin |
| T8 | CHROME budget at gate value, bound chrome by name | `client/tools/word_budget_check.py`, `tst_hero_chrome` |
| T9 | Walk pack: source ∈ {placeholder, pipeline}, sha256, itinerary coverage | `walk_pack_check.ps1 -SelfTest` + `-Dir/-TripPath` via `verify-ui.ps1` §2d |
| T10 | Walk pipeline: twin sync + 15 host walk tests | `tools/verify.ps1` lines 153, 426-440 |
| T11 | Checkin server gates: two-half check, coordinate rejection | `host/tests/checkin/*` |
| T12 | Fresh AppFrame end-to-end pin: poll 15 s → staleness 45/240 → refusal lines on the AppFrame-hosted `LeaveByScreen` | `app/tests/qml/tst_shell.qml` (new cases) via the `tst_qml_app` ctest target, executed by `verify-ui.ps1`'s fail-closed ctest pass |

## Wave done-when

1. `RouteMetricsService` deleted (or boundary pinned per the fallback), board updated, verify green.
2. Live group status traced end-to-end on AppFrame / post-`021` schema with the fresh `app/tests/qml/tst_shell.qml` pin present and green unconditionally (not contingent on drift being found); any drift fixed and pinned.
3. All-aboard/ashore display and CHROME counts re-pinned under Chartroom; stale comments reconciled.
4. Walk-pack provenance gates confirmed to match pipeline flow; `-SelfTest` and both verify scripts green.
5. Non-goals untouched; no new feature specced; nothing merged or published.
