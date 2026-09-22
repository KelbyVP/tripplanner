# TP-5 Voyage stats ViewModel wiring — Report

Started work on TP-5 (Brief 27 PR 1): wiring `VoyageStatsService` into `MemoriesViewModel` so the Memories chrome can show voyage distance/duration/position stats without touching QML (that's TP-6/TP-7). The plan is TDD-first: add failing tests to `client/tests/tst_memories_chrome.cpp`, then implement voyage properties on `client/memories/MemoriesViewModel.h/.cpp` and attach them to a real trip via `app/SessionAttach.cpp` (`pointMemoriesAt` / `ITripRepository`). Formatting contract: an em-dash `—` is shown when distance is 0. Scope guards honored: no `VoyageStatsCard.qml`, no `MemoriesScreen.qml` edits, nothing under `PortEmergency*` or `client/qml/emergency`. This file is the running report and will be updated as the work progresses.

## Status

**Done, committed locally — push/PR blocked by the environment.**

- Committed on branch `tp-5-voyage-stats-vm` (commit message "TP-5 wire voyage stats into MemoriesViewModel"), stacked on `tp-1-viewmodel-phrases` (`77dc4aea`). Five files: the four contract files plus this report. The working tree holds no other change from this task; `docs/reviews/tp-4-sync-pull.md` is TP-4's untracked report and was left alone.
- `tst_memories_chrome` 12/12 green; full Linux ctest 127/130 with only the three pre-existing Windows-only failures recorded in `docs/reviews/magic-number-hunter.md:131`; word budget and contrast PASS; no QML touched.

## Changes

- `client/memories/MemoriesViewModel.h` — includes `memories/VoyageStatsService.h`; adds the six content properties + five CONSTANT label properties from the contract (all content properties NOTIFY `voyageStatsChanged`); public `setTripRepository(ITripRepository*)`; private `updateVoyageStats()`; members `m_repo`, `m_statsService`, `m_voyageStatsAvailable` and the five line strings. No QML changes; no new QML file.
- `client/memories/MemoriesViewModel.cpp` — `setTripRepository` follows the Today/Leave-by seam: disconnect the previous repo's `TripRepositorySignals::changed`, connect the new one to `updateVoyageStats`, recalculate immediately. `updateVoyageStats` implements the contract: no repo or empty days → available false and every line cleared (K3); otherwise `VoyageStatsService::calculateStats` fills the lines — distance `—` when `<= 0` else `QLocale().toString(nm) + " nm"` (K6), countries count, `"%1 days"`, `"%1 ports · %2 sea"`, span `"%1 → %2"` only when both extremes exist and differ, else empty (K7). Single `voyageStatsChanged` emit per recalculation.
- `app/SessionAttach.cpp` (`pointMemoriesAt`) — now hands the memories singleton the repository: `session->tripRepository()` while a session lives, `FixtureRepository::instance()` when none does. Reasoning recorded inline: the voyage retrospective names the trip the screens paint, so it resolves like `pointFrameAt`/`pointLeaveByAt`, not like Ports/Pack whose briefs demand the empty plate (their K8). Capture-index behavior of the null-session path is unchanged (disconnect channel, `setIndex(nullptr)`, `setCapture(nullptr)`).
- `client/tests/tst_memories_chrome.cpp` — the 8 new tests listed above.

### Tests written (tst_memories_chrome.cpp)

- `voyageStatsHiddenWithoutRepository` — K3: no repo → available false, all lines empty.
- `voyageStatsHiddenWithEmptyDays` — repo with no days → available false, lines empty.
- `voyageStatsLinesPaintTheSeventeenDayVoyage` — FakeTripRepository `setDayRows(escapeDays)` → available true; distance line equals `"%1 nm".arg(QLocale().toString(serviceStats.totalDistanceNauticalMiles))` (locale grouping, not pinned to one grouping char), countries `5`, duration `17 days`, port/sea `9 ports · 6 sea`, span `New York → Palma de Mallorca`.
- `voyageDistanceLineIsDashWhenDistanceIsZero` — one Halifax port day: card still available, distance `—` (K6), span empty.
- `voyageSpanLineClearsForASinglePort` — two Madeira days: western == eastern extreme → span cleared (K7).
- `voyageStatsRecomputeWhenTheRepositoryChanges` — `fake.setDayRows(...)` + `emitChanged()` recomputes and emits `voyageStatsChanged` (K4).
- `voyageStatsVanishWhenTheRepositoryLeaves` — `setTripRepository(nullptr)` → hidden and cleared.
- `voyageHeaderAndMetricLabels` — exact CONSTANT strings from K5: `Voyage Retrospective`, `Sailed`, `Countries`, `Transatlantic`, `Calls & Sea`.

Notes:
- Non-ASCII glyphs (`·`, `→`, `—`) are written as `\u00B7` / `\u2192` / `\u2014` escapes in C++ source so the file stays ASCII-safe under MSVC codepages; the strings are identical to the brief's literals. The client tree had no non-ASCII C++ string literals before this change.
- The brief's `updateVoyageStats` pseudo-code carries a `voyageDurationDays == 0` guard after the empty-days return; with this service `voyageDurationDays == days.size()`, so that branch is unreachable dead code and would sit at 0% line coverage under the 99% floor. Omitted deliberately; the empty-days gate answers the same question.

## Contract

Read `docs/design-brief-27-voyage-stats-memories.md`. PR 1 scope from its PR Plan:
- **Files:** `client/memories/MemoriesViewModel.h`, `client/memories/MemoriesViewModel.cpp`, `app/SessionAttach.cpp`, `client/tests/tst_memories_chrome.cpp`.
- Wire `ITripRepository` into `MemoriesViewModel` via `pointMemoriesAt` (Brief 14 K26 cross-attach seam), integrate `VoyageStatsService`, expose reactive properties, distance line formatted with locale grouping and the unit `nm`, an em-dash `—` when `totalDistanceNauticalMiles <= 0`, span line `West → East` when both extremes exist and differ, empty span otherwise.
- Properties: `voyageStatsAvailable` (NOTIFY `voyageStatsChanged`), `voyageDistanceLine`, `voyageCountriesLine`, `voyageDurationLine`, `voyagePortSeaLine`, `voyageSpanLine` (all NOTIFY `voyageStatsChanged`), plus CONSTANT `voyageHeaderTitle` (`Voyage Retrospective`) and metric captions `Sailed` / `Countries` / `Transatlantic` / `Calls & Sea`.
- K3 honesty: no repo, or empty days, or `voyageDurationDays == 0` → `voyageStatsAvailable == false` and every line empty. No invented stats.
- When repository data refreshes (`TripRepositorySignals::changed`), stats recalculate (K4) — same seam Today and Leave-by use: connect in `setTripRepository`, disconnect the old repo first.

Codebase patterns this follows:
- `features/today/TodayViewModel.cpp:186` — `setTripRepository` disconnects the old repo's notifier, connects the new one to a recalculate slot.
- `client/tests/fake/FakeTripRepository.h` — `setDayRows()` drives the calendar the way `tst_ports_view_model.cpp` does.
- `app/SessionAttach.cpp` — `pointLeaveByAt`/`pointFrameAt` pass the session's repository and fall back to `FixtureRepository::instance()` when no session exists ("the trip the screens are painting" — the frame's stated reason). Ports/Pack use nullptr because their briefs demand an empty plate (K8); the voyage retrospective describes the same authored trip the frame names, so memories follows the frame/leave-by pattern.
- `client/memories/VoyageStatsService.h/.cpp` — `calculateStats(QVector<DayRow>)` already exists and is tested by `tst_voyage_stats.cpp` (17 days, 9 port days, 6 sea days, 5 countries, >3000 nm, New York → Palma de Mallorca).

## Verification

- TDD red, recorded before implementation: `ninja tst_memories_chrome` failed to compile — `'class MemoriesViewModel' has no member named 'voyageSpanLine'` (and the other new members) — the tests demanded the feature before it existed.
- TDD green: `tst_memories_chrome` **12/12 passed** (2 pre-existing tests + 8 new tests + init/cleanup; Qt 6.11.1, Linux arm64, Debug).
- Full ctest on the Linux test tree: **127/130 passed**. The 3 failures — `tst_artwork_pipeline_log::defaultPathIsRoamingTripPlannerLogs`, `tst_qml_today::test_injected_cache_file_is_the_image_source`, `tst_qml_app` — are the pre-existing Windows-only environment failures already recorded in `docs/reviews/magic-number-hunter.md:131` (hard-pinned `AppData/Roaming` / `D:\` paths); they touch nothing this task edits.
- `python3 client/tools/word_budget_check.py` → `PASS word-budget` (at-rest chrome words: 24 — unchanged; PR 1 adds no QML text and no binds).
- `python3 client/tools/contrast_check.py` → `PASS contrast`.
- No-network invariant: `tp_forbid_network(TripPlannerMemories)` unchanged and satisfied — the stats read `ITripRepository` in-process; no QNetwork, no channel code added.
- `tools/verify-ui.ps1` itself is the Windows gate (MSVC + VsDevCmd + OpenCppCoverage); this environment is Linux, so its runnable steps were executed individually here (word budget, contrast, build, ctest) and the Windows-only steps (qmllint, OpenCppCoverage line-coverage floor, runtime pin) remain for Kelby's Windows gate run. Coverage outlook for the 99% floor: every production line added is exercised — the five CONSTANT label getters by `voyageHeaderAndMetricLabels`, everything else by the seven behavioral tests — and no dead branches were introduced; the one dead branch in the brief's pseudo-code was deliberately omitted (see Notes).

## Scope guards

- `VoyageStatsCard.qml` not created (TP-6). `MemoriesScreen.qml` untouched (TP-7). No `PortEmergency*` or `client/qml/emergency` file touched. No QML file changed at all — `git diff --name-only` shows the four contract files plus this report.

## PR status

- Committed locally on branch `tp-5-voyage-stats-vm` (stacked on `tp-1-viewmodel-phrases` at `77dc4aea`).
- **Push and PR-open are blocked in this environment**: `git fetch/push origin` answers `Repository not found` (no SSH access to `github.com:KelbyVP/tripplanner.git` from this sandbox) and `gh` is not installed. When green on Kelby's Windows gate, push the branch and open the PR titled `TP-5 Voyage stats ViewModel wiring`, filed `Travel, Cursor Cloud`.
