# Survey: wave-leave-by-ashore

Goal (later wave): Leave-by ashore — all-aboard, walk minutes, live group status.

This survey documents what exists today (design briefs 12/13/14, the client and server code they produced, and the post-brief work that touched the same surfaces), identifies the gap against the wave goal, and recommends continue-from-existing vs a new 01-spec. Survey complete.

## What exists

### Locked and built design briefs

| Brief | Scope | Status as built |
|---|---|---|
| **Brief 12 — ashore window** (`docs/design-brief-12-ashore-window.md`) | Seven `days` call-time columns (`arrival`, `gangway_open`, `all_aboard`, `tender`, `tender_out_min`, `tender_back_min`, `gangway_queue_min`; `ship_time_offset_min` pre-existing), server validation (`ashore_lib.js`, `assertDayAshore` in `dispatch/after_write.js`), client `AshoreWindow::format` over `TimeDomain`, `DayIdentityRow`/last-good extension, Today diary-head `ashore 8:00 – 4:30` paint order with fixture miss path. | Locked, Built — merged as PR #62 (`60ce0437`, branch `brief-12/ashore-window`). |
| **Brief 13 — leave-by engine** (`docs/design-brief-13-leave-by.md`) | Pure engine `computeLeaveBy` (rules R0–R6: mode/contingency, ship-clock offset blocking per K7, `hasLeaveBy` = port && canonical all-aboard && pack hit, subtraction formula `all_aboard − tender_back − queue − walk/taxi − buffer − contingency`, ok/warn/alert ladder 30/0, primaryAction, journeyProgress), `LeaveByWalkPack` qrc pack, `LeaveByCache` last-good, `LeaveByNotifier` (Android-only time alarms, `alarmState`), ViewModel 1 s tick + subtraction sheet + unavailableReason + syncChip, look-lock freeze. | Locked, Built — merged as PR #61 (`1a6431e2`, branch `brief-13/leave-by`). |
| **Brief 14 — group positions** (`docs/design-brief-14-group-positions.md`) | Opt-in `checkins` T2 collection (append-only POST; statuses `still_out`/`heading_back`/`at_pier`/`stopped`; optional tap-time `slack_minutes`; no coordinates), two-half server check (`assertCheckinRefs` model-level via `checkin_lib.js`, request-hook `decideCheckinBody` rejecting `lat`/`lon`/`coords`), client `checkins` descriptor on the one `AssetChannel` (deliberately no `GroupChannel` class), `GroupLine` compose with 45 min / 4 h staleness, four share slots + `shareRefusalLine` on the ViewModel, cache `AppData/group/<userId>.json`, first-paint-empty law, fixture rows only with empty `TP_URL`. | Locked, Built — merged as PR #64 (`a37f8a5a`, branch `brief-14/pr1-checkins`). Status line in the brief ("not merged to master") is stale; the merge is in history. |

### Client code in tree (`features/leave-by/`, `kit/`, `app/`)

- `LeaveByEngine.{h,cpp}` — the one leave-by authority; pure; h12 via `TimeDomain`; snapshot types and `kEngineVersion` live in `kit/` (LeaveByTypes.h, SlackLadder.h).
- `LeaveByWalkPack.{h,cpp}` — pack with the `hit` contract plus pipeline `basis` provenance; shipped qrc `client/assets/leaveby/walk_manifest.json`.
- `LeaveByViewModel.{h,cpp}` — painter over `ITripRepository` + shipped pack; owns tick, `LeaveByCache`, `LeaveByNotifier`; Brief 14 share surface (`shareStatus`, `setGroupFeed`, `setSelfUserId`, `shareRefusalLines`), `pullGroupFeed()` off the repository seam.
- `GroupLine.{h,cpp}`, `LeaveByCache`, `LeaveByNotifier` (notified by includes), plus tests: `tst_leave_by_engine`, `tst_leave_by_view_model`, `tst_leave_by_walk_pack`, `tst_group_line`, `tst_look_lock_plates`, `tst_route_metrics`.
- `RouteMetricsService.{h,cpp}` — QML-invokable Haversine + walk/taxi duration estimates + `getPortMetrics` reading the same walk manifest. Landed 2026-09-10 in commit `500f6a63`, tracked as TASK-CORE-06 (DONE) on `docs/tasks-board.md`. It computes travel comparisons **outside** the Brief 13 engine — a second consumer of the manifest minutes and a candidate second authority (see Gap).
- `LeaveByScreen.qml` is hosted by the new `app/qml/AppFrame.qml` shell (`leaveByOpen` page, dark-page handling); commits `6881778a` (2026-09-09, "Make Leave By and All Aboard self-explanatory on diary calendar and overhaul LeaveByScreen theme") and `cbfb6ef3` (port-resolution fallbacks + sync pull channel) postdate the briefs.

### Server code in tree (`host/`)

- Migrations: `013_day_ashore_window.js` (seven columns), `015_walks.js` (`walks` T1 pipeline queue with `walk_min`/`taxi_min`/`port_agent`/`basis`, lease + review states, unique pending index), `016_checkins.js` (Brief 14 T2).
- Hooks: `ashore_lib.js` + `assertDayAshore` (`after_write_lib.js`, `catalog.js`, `dispatch/after_write.js`); `checkin_lib.js` + `assertCheckinRefs` + `decideCheckinBody` for checkins.
- `CheckinDescriptor.{h,cpp}` — the `kCheckinDescriptor` on `AssetDescriptor`/`AssetChannel`; `DayTripRepository` implements `shareCheckin(status, optional<int> slackMinutes)` (host/DayTripRepository.h:114), so the live group feed reaches `LeaveByViewModel::setGroupFeed` through the one seam.
- Walk pipeline: `walk-worker.mjs`, `walk-request.mjs`, `walk-providers/`, `walk-method_pack` hook twin, `export-walk-bundle.mjs`, `sync-walk-methods.mjs` — output is the **pipeline-produced** `walk_manifest.json` (`source: "pipeline"`, `bundle_version 2026.08.25.1`, per-port basis sentences with `walk_id`/`sha256`), which replaced Brief 13's 8-of-9-estimate placeholder for the Escape ports (Halifax basis now 17 min walk; fixture `travelMeta` updated to match).

### Fixture state

`client/fixtures/escape_day6.json` (Halifax) carries both generations of keys: Brief 12 structured keys (`gangwayOpen: "08:00"`, `allAboardHhmm: "16:30"`, `ashoreRange`) and the Brief 13 miss-path display keys (`leaveBy: "3:05"`, `allAboard: "4:30"`, `clockLabel: "2:47"`, `slackMinutes: 80`, `groupRows` with `Kelby · near you`). The fixture group rows and `positionLabel: "GPS"` remain the miss/look-lock path only.

## Gap (what the wave would actually close)

1. **Two authorities on walk/taxi minutes.** `RouteMetricsService` recomputes walk/taxi estimates (its own speeds: 4.5 km/h walk, 25 km/h + 4 min rank) from the same manifest the engine consumes, exposed straight to QML. Brief 13 K2/K15 make the engine the one authority and QML a non-computer. The wave needs to reconcile: either fold RouteMetrics' display comparison into engine/formatter output or scope it explicitly and pin the boundary with a structural test.
2. **Live group status is wired but unverified on the new shell.** Descriptor → `DayTripRepository::shareCheckin` → `setGroupFeed` all exist, but the post-brief refactor (AppFrame, `021_trip_generalization.js`, sync pull channel `cbfb6ef3`) moved the ground under it. Polling (15 s), staleness (45 min / 4 h), refusal lines, first-paint-empty, and the `021` generalization's effect on day/trip/scope resolution need end-to-end verification and fresh pins.
3. **All-aboard / ashore window display parity.** Diary calendar got its own all-aboard treatment in `6881778a`; the Leave-by page was re-themed. Both need re-pinning against the current skin (Chartroom) and CHROME budget; the engine's `hasLeaveBy`/blocked-state ladder (`ship clock unknown`, `walk time unknown`) should be confirmed still painted in the new shell.
4. **Walk pack provenance gate.** The pack is now pipeline-sourced; `verify-ui.ps1` gates on `source` being `placeholder` or `pipeline`. Confirm the twin/hash gates in `verify.ps1` still match the pipeline flow (`walks` collection → export → qrc asset) after the `021`–`023` migration era.
5. **Out of scope, per locked decisions:** live GPS positions, auto-publish, coordinates on `checkins` (Brief 14 K1/K24), offline tiles/routing (Brief 13 K1), and the §6.2 map pane. A wave that adds any of those needs a new brief, not this one.

## Recommendation

**Continue from existing — do not open a new 01-spec.** Briefs 12, 13, and 14 are locked, built, and merged; the wave goal names their territory almost verbatim. The right shape is a finish/verify/reconcile wave: (1) reconcile `RouteMetricsService` with the engine as single authority, (2) end-to-end verify + re-pin live group status on the AppFrame shell and post-`021` schema, (3) re-pin all-aboard/ashore display and CHROME counts under the current skin, (4) confirm the walk-pack provenance gates. If verification uncovers a genuinely new feature (not covered by the three K-tables), that item should be split into a small addendum brief rather than a new 01-spec.

## Branches and PRs

- **Local branches:** `master`, `tp-1-viewmodel-phrases`, `tp-2-emergency-sheet` (current), `tp-4-sync-pull`, `tp-5-voyage-stats-vm`, `tp-8-prepare-readiness-cards`, `tp-9-intown-interview`.
- **Merged PRs from git history:** #61 (`brief-13/leave-by`), #62 (`brief-12/ashore-window`), #64 (`brief-14/pr1-checkins`).
- **Open PRs:** cannot be listed from this machine — `gh` is not installed and `git ls-remote` against `git@github.com:KelbyVP/tripplanner.git` returns "Repository not found" (no access from here). Nothing should be merged or published by this survey.
- **Working tree note:** `tp-2-emergency-sheet` carries uncommitted emergency-sheet work (PortEmergencyViewModel, `020`/`022` migrations, untracked `023_trip_items.js`) and untracked `docs/reviews/tp-*` and `wave-*` folders, including this one — unrelated to leave-by, left untouched.

## Sources read

`docs/design-brief-12-ashore-window.md`, `docs/design-brief-13-leave-by.md`, `docs/design-brief-14-group-positions.md`, `docs/tasks-board.md`; `features/leave-by/` (engine, pack, ViewModel, RouteMetricsService, tests), `client/assets/leaveby/walk_manifest.json`, `client/fixtures/escape_day6.json`, `app/qml/AppFrame.qml`; `host/pb_migrations/013–023`, `host/pb_hooks/` (ashore/checkin paths, catalog), `host/CheckinDescriptor.h`, `host/DayTripRepository.h`, `host/tools/walk-*`; git log/branches for merge state and post-brief commits.
