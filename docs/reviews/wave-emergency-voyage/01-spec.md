# Wave spec — Port emergency sheet + Voyage stats card (01-spec)

| Field | Value |
|---|---|
| **Wave** | `wave-emergency-voyage` — four later pull requests, named in §4 |
| **Status** | Spec only. No product code was edited, nothing committed, merged, pushed, or opened as a PR. |
| **Measured on** | Laptop tree `~/.fleet/wt/j_01M4F72QRBWGCBY4HP6VK3FK4Y/TripPlanner`, detached HEAD `c77abf5`, which **equals `origin/master`** (`git merge-base --is-ancestor HEAD origin/master` passes; `git log -1 origin/master` = `c77abf5`). |
| **House tree** | `D:\projects\TripPlanner` is the house checkout and is **not reachable from this Linux box** (no `/mnt/d`, no `D:\`). Every claim below was re-measured here with git and the files, per instruction; the house re-measure is owed at implement time and each fact carries the exact command to repeat. |
| **Report home** | This file: `/home/kelby/projects/TripPlanner/docs/reviews/wave-emergency-voyage/01-spec.md` (the main checkout there sits at `ec62bc0`, behind `c77abf5`; implementers branch from `origin/master`). |
| **Read** | `docs/design-brief-23-port-emergency-phrasebook.md`, `docs/design-brief-27-voyage-stats-memories.md`, `docs/reviews/tp-1-viewmodel-phrases-land.md`, `docs/reviews/tp-2-emergency-sheet.md`, `docs/reviews/tp-3-emergency-entry.md`, `docs/reviews/tp-5-voyage-stats-vm.md`, `docs/reviews/tp-6-voyage-stats-card.md`, `docs/reviews/tp-7-memories-voyage-stats.md`, plus every file cited below. |
| **Rules honored here** | No product-code edits in this research/review job. No commit, merge, push, publish, or `gh pr create`. No `tools/verify.ps1` run. Production `http://100.102.12.105:8091` and `Z:\Dad\Coding\TripPlanner\pb` untouched. No adb. The Qt app was never launched. |

---

## 1. What was measured (prompt facts, re-checked on this tree)

| # | Claim | Measured | Evidence |
|---|---|---|---|
| 1 | `client/CMakeLists.txt` already compiles `PortEmergencyViewModel.cpp` | **True** — line 25, inside `qt_add_library(TripPlannerClient ...)` | `grep -n PortEmergencyViewModel client/CMakeLists.txt` |
| 2 | `client/PortEmergencyViewModel.h` exists | **True** — 65 lines; wraps `PortAgentDirectory` + `PortPhrasebookService`; has `selectPort`, `dialNumber`, `copyNumber`, `copyAddress`. It is **not** yet exposed to QML (no `QML_NAMED_ELEMENT`); that is PR 1's one C++ change. | file read |
| 3 | `features/today/TodayViewModel.h` has `isLandDay` and `portName` | **True** — `isLandDay` line 76, `portName` line 81, both `NOTIFY journalChanged` | file read |
| 4 | `client/memories/MemoriesViewModel.h` has `voyageStatsAvailable` and the voyage stats properties | **True** — `voyageStatsAvailable` line 184; `voyageDistanceLine`/`voyageCountriesLine`/`voyageDurationLine`/`voyagePortSeaLine`/`voyageSpanLine` lines 185–189; CONSTANT labels `voyageHeaderTitle`, `metricSailedLabel`, `metricCountriesLabel`, `metricDaysLabel`, `metricPortsLabel` lines 190–194; backing members and `updateVoyageStats()` lines 466–476, 412 | file read |
| 5 | `client/qml/emergency/PortEmergencySheet.qml` and `client/qml/VoyageStatsCard.qml` were absent | **True** on this tree — glob finds neither; `git log --all --oneline -- client/qml/VoyageStatsCard.qml` is empty; `client/qml/emergency/` exists on no ref except `origin/wip/spark-emergency-pb` (`adfe0555`), which holds **`PhraseCardDelegate.qml` + `client/tests/qml/tst_port_emergency_sheet.qml` + the CMake/singleton edits but no `PortEmergencySheet.qml`** (see §2) | glob + git |
| 6 | `CHROME_BUDGET` is 24 | **True** — `client/tools/word_budget_check.py:25` (`CHROME_BUDGET = 24`, comment: "incremented to 24 with Money tab (Brief 21 K8)"). Live run on this tree: `at-rest chrome words: 24 (qml 19 + nav 5 + stub 0)` → `PASS word-budget`. **The budget is exactly at its ceiling: zero spare words.** Note: Brief 23 §Current state and Brief 27 both still say 23 — stale; 24 is the measured number and must not be raised. | `python3 client/tools/word_budget_check.py` (static file scan only — no app) |
| 7 | The Memories Drive row hides when `Memories.driveConnected` | **True** — `visible: !Memories.driveConnected` on the `memoriesNoOffPhoneCopy`, `memoriesDriveActions`, and `memoriesNotNow` rows inside the `memoriesDriveOffer` block of `client/qml/MemoriesScreen.qml` (anchored by `objectName`, not line numbers — the file has shifted since this spec was measured) | file read |
| 8 | `memories-layout-1002` screen — do not restyle | **True** — layout pins live in `client/qml/MemoriesScreen.qml` (take row `memoriesTakeRow`, Add photos `memoriesAddRow`/`memoriesEmptyAdd`, filter columns `memoriesFilterRow`, empty-line can `memoriesEmptyCan`, 32 px day lines `memoriesDayTitle`, 44 px can `memoriesCan`, in-flow Drive offer `memoriesDriveOffer` — pinned by `objectName`/role, not line numbers, which have shifted since measurement) and in `client/tests/qml/tst_memories_screen.qml` + `tst_memories_chrome.cpp` (`theCanIsReachableOnAnEmptyLibraryWithANonEmptyTrash`). None of the four PRs below restyles any of it. | file read |
| 9 | — (new this run) | `ScreeningHost.qml`, `PortsScreen.qml`, `PlanScreen.qml` all exist; `app/qml/AppFrame.qml:300-302` loads the ports destination as `TripPlanner/Plan/qml/PortsTab.qml`, and `client/qml/PlanScreen.qml:169` embeds `PortsScreen` — so **the Ports entry point lands in `client/qml/PortsScreen.qml`** and is reached through the Plan/PortsTab host. | git grep |
| 10 | — (new this run) | The superseded gates: tp-2/tp-3/tp-6/tp-7 all blocked on "`PortEmergencyViewModel` / voyage properties on `origin/master`". On this tree **`origin/master` is readable and already carries TP-1 and TP-5** (facts 1–4). Those four blocked reports are now historically accurate but no longer operative; their unblock conditions hold. | `git log -1 origin/master` + file reads |

---

## 2. Prior state and prior art

Landed (on `c77abf5` = `origin/master`, verified by the §1 table):

- **TP-1** — `PortPhrasebookService` all-10-port language mapping; `PortEmergencyViewModel.{h,cpp}` compiled into `TripPlannerClient`; `TodayViewModel.isLandDay`/`portName`. Headless tests: `client/tests/tst_port_agent_directory.cpp`, `tst_port_phrasebook.cpp`, `tst_port_emergency_vm.cpp` (6 tests), `features/today/tests/tst_today_view_model.cpp` (8 land-day/port-name tests).
- **TP-5** — `VoyageStatsService` wired into `MemoriesViewModel` via `setTripRepository` (Brief 14 K26 cross-attach `pointMemoriesAt` in `app/SessionAttach.cpp`); all six content properties + five CONSTANT labels; `client/tests/tst_voyage_stats.cpp` and 8 new pins in `client/tests/tst_memories_chrome.cpp`.

Prior art for the sheet (unlanded WIP): `origin/wip/spark-emergency-pb`, commit `adfe0555` ("Save the emergency sheet and PocketBase edits left unstaged on the amend checkout"). Client-side it contains exactly:

- `client/qml/emergency/PhraseCardDelegate.qml` — complete Brief 23 K8 three-line card (English muted 13, translated 18 bold `Skin.ink`, phonetic italic `Skin.muted`).
- `client/tests/qml/tst_port_emergency_sheet.qml` — pins `EmergencyPort.selectPort`, `emergencyCallButton` (height 56), `categoryPillDining` → `selectedCategory "Dining"` → one "Check, please" phrase, Madeira ≥ 4 phrases. Runs under `tst_qml_client`.
- `client/CMakeLists.txt` — registers **both** `qml/emergency/PortEmergencySheet.qml` and `qml/emergency/PhraseCardDelegate.qml` under `TripPlannerPorts` QML_FILES (descriptive only — the WIP's CMakeLists file itself is never taken; see the warning below).
- `client/PortEmergencyViewModel.{h,cpp}` — `QML_NAMED_ELEMENT(EmergencyPort)` + `QML_SINGLETON` + a static `create()` (CppOwnership).

**The sheet itself was never saved.** PR 1 is exactly the missing piece; the WIP branch is the reference for the delegate, the test, the registration shape, and the singleton exposure. **Warning:** that same commit carries unrelated PocketBase/host work (`host/pb_hooks/*`, `host/pb_migrations/020_phase1_schema.js`, `022_intown.js`, `023_trip_items.js`, `host/tests/*`, `docs/access-control-contract.md`, a sync pack, `tools/verify.ps1` edits) — and its `client/CMakeLists.txt` delta is written against a stale tree. **File-level extraction only.** The commit carries five client-side files; four of them are taken as-is — retype each, or extract by path: `git checkout adfe0555 -- client/qml/emergency/PhraseCardDelegate.qml client/tests/qml/tst_port_emergency_sheet.qml client/PortEmergencyViewModel.h client/PortEmergencyViewModel.cpp` (the one sanctioned path checkout in this wave — §3.6). The fifth, `client/CMakeLists.txt`, is **never** taken from the WIP: on this tree the change is the two-line `QML_FILES` add under `TripPlannerPorts` — `qml/emergency/PortEmergencySheet.qml` and `qml/emergency/PhraseCardDelegate.qml` — not the WIP CMakeLists. **Do not `git cherry-pick adfe0555`**: a cherry-pick imports every host hook, all three migrations, the host tests, `docs/access-control-contract.md`, and the stale `client/CMakeLists.txt` in one step, violating §3.6's host/migration isolation.

Known test baseline on this tree (pre-existing, Windows-pinned, recorded in `docs/reviews/magic-number-hunter.md:131`): `tst_artwork_pipeline_log::defaultPathIsRoamingTripPlannerLogs`, `tst_qml_today::test_injected_cache_file_is_the_image_source`, `tst_qml_app` (2 subtests). PR 2 touches `tst_qml_today`'s directory, so this baseline must be stated in its report so the known failure is not mistaken for a regression.

---

## 3. Standing constraints for all four implement tickets

1. **Tests first.** Every PR writes its failing pins (QML under `client/tests/qml/` or `features/today/tests/qml/`; C++ under the existing `tst_*` files) and shows them red before the production edit; green after. TDD red/green goes in the PR report.
2. **Headless only.** Build + `ctest` (and the two python gates). Never launch the Qt app, never drive UI Automation, no adb, no phone theorizing. Dialing is proven through the VM's clipboard fallback (`numberCopied()`), which `tst_port_emergency_vm.cpp` already pins — no device run exists in this wave. The assigning agent screenshots after code review; the implementer does not.
3. **Word budget.** `CHROME_BUDGET` stays **24**; it is at `24 (qml 19 + nav 5 + stub 0)` today — **zero headroom**. Therefore: no new `text: "literal"` on any scanned screen (`app/qml/`, `features/today/qml/`, `features/leave-by/qml/`, `client/qml/*.qml` top-level — subdirectories like `client/qml/emergency/` are not scanned). Every new painted string **on a scanned screen** is a ViewModel bind, and every new bind name must be registered in `CHROME` or `CONTENT` in `client/tools/word_budget_check.py` in the same PR or the gate fails with `unknown bind names`. The one carve-out: chrome literals inside `client/qml/emergency/` — the pill labels `All / Emergency / Directions / Dining / Numbers`, `Call`, `Copy`, the section titles — are **exempt**, same as `client/qml/capture/`: the gate scans `client/qml/*.qml` top-level only, the sheet exists only while it is open so its words are not at-rest chrome, and the gate neither sees nor counts them. Do not refactor the sheet into a bind-per-string shape to satisfy a gate that cannot see it. An icon is drawn (Canvas/Image), never a `text:` emoji. Never raise `CHROME_BUDGET`.
4. **Colors.** No new colors are planned. The sheet's local-emergency call button uses the existing `Skin.penRed` (Brief 23 K5); the card uses `Skin.card/rule/ink/muted/kraft` (Brief 27 K9). If review demands a genuinely new accent, it is a color-blind-safe **blue and orange pair** added as Skin/Theme tokens, never raw hex in QML.
5. **Gate hygiene.** `tools/verify.ps1` and `tools/verify-ui.ps1` are never run in the same step. `verify.ps1` is ASCII only. None of the four PRs adds a node host test; **if** any ticket ever adds one under `host/tests/`, it must be appended to the explicit `$testFiles` list in `tools/verify.ps1` — no globs.
6. **Git and environment.** No `git restore`, no path checkout, no `git clean`, no `git reset --hard`, no `git stash` — the single exception is §2's named file-level extraction from `adfe0555` (`git checkout adfe0555 -- <the four named client paths>`); every other path-scoped checkout or restore stays forbidden. No merges, pushes, publishes, or PRs unless the implementing ticket explicitly owns that step. Production `http://100.102.12.105:8091` and `Z:\Dad\Coding\TripPlanner\pb` are never touched and no migration is applied there. Nothing under `host/` or `app/` is edited by any PR in this wave.
7. **Scope walls.** No restyle of the `memories-layout-1002` geometry. No `PhraseEntry`/`PortAgentContact` struct changes. No network code anywhere (`tp_forbid_network` stays). `VoyageStatsService` and `MemoriesViewModel` are not edited again — TP-5 landed their contract and its tests.

---

## 4. The four pull requests

The PRs, by name (drafts are **not** written here — each later implement ticket gets its own file):

1. **PR 1 — Port emergency sheet QML** (Brief 23 PR Plan PR 2; K1, K5, K8, K9; the missing piece of `adfe0555`)
2. **PR 2 — Ports and Today entry points to that sheet** (Brief 23 PR Plan PR 3; K3, K4; unblocks tp-3)
3. **PR 3 — Voyage stats card** (Brief 27 PR Plan PR 2 + the bind registration tp-6 assigned to the card PR)
4. **PR 4 — Place that card on Memories** (Brief 27 PR Plan PR 3; unblocks tp-7)

### 4.1 PR 1 — Port emergency sheet QML

**Problem.** `PortAgentDirectory`, `PortPhrasebookService`, and `PortEmergencyViewModel` are compiled and headless-tested, but no QML exists: a traveler ashore cannot reach a port agent, the 112/999/911 number, or a phrase. `client/qml/emergency/PortEmergencySheet.qml` is absent everywhere, including the WIP branch that saved everything around it.

**Tests first** — `client/tests/qml/tst_port_emergency_sheet.qml` (runs under `tst_qml_client`; `TripPlannerPortsplugin` is already in its LIBRARIES, so `client/tests/CMakeLists.txt` needs no edit). Start from the WIP test and extend:

- `selectPort("Barcelona")` paints agency `BCN Port Agency` and local emergency `112`; Motril → 112; Halifax → 911.
- `emergencyCallButton` exists, visible, height 56, width ≥ 48 (K9).
- Category pills `All / Emergency / Directions / Dining / Numbers`; `categoryPillDining` clicked → `EmergencyPort.selectedCategory == "Dining"` and one phrase `Check, please` (BCN) — and the filter resets to All when a different port is selected.
- `PhraseCardDelegate` renders three lines: English small muted, translated 18 bold `Skin.ink`, phonetic italic `Skin.muted` (K8).
- Copy: `copyNumber`/`copyAddress` emit `numberCopied()`/`addressCopied()` with an ~800 ms visible feedback indicator (K7); `dialNumber` on a non-Android build falls back to clipboard (K6) — asserted through the VM signals, never a real dialer.
- Unknown port: `selectPort("Sea Day")` shows the Ship Guest Services fallback and an empty phrasebook without crashing (matches `testUnknownPortFallback`).
- Dismiss: scrim tap and drag handle close the sheet (app-spec §2.5; 16 dp scrim at 60 % opacity).

**Touch points.**

- `client/qml/emergency/PortEmergencySheet.qml` (new — the one file `adfe0555` is missing)
- `client/qml/emergency/PhraseCardDelegate.qml` (new — the WIP file, taken verbatim per the §2 file-level extraction)
- `client/PortEmergencyViewModel.h` / `.cpp` — add `QML_NAMED_ELEMENT(EmergencyPort)`, `QML_SINGLETON`, static `create()` exactly as the WIP does; the WIP's two files are exactly master's plus those lines, so they can equally be taken verbatim in the §2 extraction. No behavior change; `tst_port_emergency_vm` (6 tests) stays green untouched.
- `client/CMakeLists.txt` — register both QML files under `TripPlannerPorts` QML_FILES. **This is a two-line edit on master's file** — add `qml/emergency/PortEmergencySheet.qml` and `qml/emergency/PhraseCardDelegate.qml` — keeping the sheet out of Skin's cold-open set per the module comment. It is **not** the WIP's `client/CMakeLists.txt`, which is never taken (its `-` side deletes modules that exist on master).
- `client/tests/qml/tst_port_emergency_sheet.qml` (new)

**Non-goals.** No Ports/Today edits (PR 2). No network, no TTS/audio, no phrase-pack downloads, no GPS auto-open. No new scanned-screen strings. No host/ or app/ edits.

**Done-when.** All pins red→green; `python3 client/tools/word_budget_check.py` still `PASS ... 24 (qml 19 + nav 5 + stub 0)`; `python3 client/tools/contrast_check.py` PASS; full headless `ctest` green (known baseline §2 unchanged); `git status` shows only the five files above; no PocketBase or host file staged.

**Risks.** The `EmergencyPort` singleton compiles into `TripPlannerClient`, so its type registers under `TripPlanner.Skin` while the sheet document lives in `TripPlanner.Ports` — the WIP test imports both; confirm the resolution (or import `TripPlanner.Skin` inside the sheet) before trusting green. `when: windowShown` QML tests must run under the same harness the tree already uses for `tst_qml_client` — do not invent a new runner. `phrases` is a `QVariantList` recomputed per access — keep delegates keyed so pill taps do not rebuild the whole list visibly.

### 4.2 PR 2 — Ports and Today entry points to that sheet

**Problem.** The sheet (PR 1) has no way to open. Brief 23 PR 3: every `PortsScreen.qml` row gets a trailing emergency accessory that opens the sheet for that row's port **without** firing `Ports.activateRow()` (hit-test isolation, Brief 16 K15 preserved), and `TodayScreen.qml` gets an ashore emergency chip in the diary header, `visible: Today.isLandDay`, opening the sheet pre-targeted to `Today.portName` (K4). This is exactly tp-3, whose two gate conditions are now satisfied (TP-1 on `origin/master`; the sheet exists after PR 1).

**Tests first.**

- `client/tests/qml/tst_ports_screen.qml` (extend, red first): each row has a 48×48 trailing accessory at `z: 2`; the row `MouseArea` no longer spans the full width (reserved trailing 56); tapping the accessory opens the sheet targeted at that row's port; tapping the row body still calls `Ports.activateRow(index)`. The existing full-width row-tap pin is **deliberately re-scoped** to the row body (everything left of the reserved trailing 56) — record that re-scope in the PR report, so the narrowed hit target is read as the intended Brief 16 K15-preserving design, not a regression.
- `features/today/tests/tst_today_view_model.cpp` (extend, red first): `portInfoLabel` getter — exact string and word count.
- `features/today/tests/qml` (the `tst_qml_today` suite, red first): chip visible on a land day carrying `Today.portName`, absent on a sea day; tapping opens the sheet pre-targeted to `Today.portName`. Add `TripPlannerPortsplugin` to `tst_qml_today` LIBRARIES in `features/today/tests/CMakeLists.txt`.
- `features/today/tests/tst_hero_chrome.cpp` (extend): a `wordBudgetAllowListNamesThePortInfoLabel` pin mirroring the `Today.syncChip` one, and — if the fixture land day paints the chip at rest — update the per-screen at-rest word pin deliberately and say so in the report.

**Touch points.**

- `client/qml/PortsScreen.qml` — row accessory + sheet instance. **Icon-only** (Canvas/Image, like the 44 px `memoriesCan` Canvas on the day-line header row of `MemoriesScreen.qml`): a `text:` emoji or literal here is scanned and the budget has zero headroom.
- `features/today/qml/TodayScreen.qml` — diary-header chip + sheet instance; the label is the bind `Today.portInfoLabel`.
- `features/today/TodayViewModel.h` / `.cpp` — `portInfoLabel` CONSTANT.
- `features/today/CMakeLists.txt` — `TripPlannerToday` links/depends on the sheet's module so TodayScreen can instantiate it; `tst_qml_today` LIBRARIES.
- `features/today/tests/tst_today_view_model.cpp`, `tst_hero_chrome.cpp`, `features/today/tests/CMakeLists.txt`
- `client/tests/qml/tst_ports_screen.qml`
- `client/tools/word_budget_check.py` — add `"Today.portInfoLabel"` to `CHROME`. (`isLandDay`/`portName` are read as a visibility condition and a function argument, not painted via `text:`/`label:`, so BIND_RE never sees them; tp-3's defensive registration of all three is optional and harmless.)

**Non-goals.** No `PlanScreen.qml`/`PortsTab.qml` restyle — the entry lives in `PortsScreen.qml`, which both hosts embed. No new destination, nav label, or `DestinationCatalogue` change (nav words are counted from `tabs()` — untouched). No device verification.

**Done-when.** All pins red→green; row activation and the emergency tap are provably disjoint; chip only on land days; word budget `PASS` at 24 with no new literal words; contrast PASS; full `ctest` green with the §2 baseline unchanged and explicitly called out for `tst_qml_today`.

**Risks.** `diaryHead` has fixed heights (`Theme.diaryHeadWithAshore` / `diaryHeadDateOnly`) — the chip must fit inside the existing rows, never grow a layout band, or the today chrome pins move. The `TripPlanner.Today` → `TripPlanner.Ports` dependency must stay one-way. Two screens instantiating the sheet both bind the one `EmergencyPort` singleton — fine by construction (`create()` is static), but a test must pin that opening from Today does not clobber a concurrently open Ports sheet (or document that only one sheet instance can be open at a time, which is the phone reality).

### 4.3 PR 3 — Voyage stats card

**Problem.** The voyage retrospective is fully computed and tested (`tst_voyage_stats`, `tst_memories_chrome`) but paints nowhere: `client/qml/VoyageStatsCard.qml` does not exist on any ref. Brief 27 PR 2. The card file sits at `client/qml/` top level, which the word-budget gate **does** scan, so the PR that creates the card must also register its binds — the split Brief 27 proposed (registration in its PR 3) would leave a red gate between the two PRs; tp-6 already assigned registration to the card PR.

**Tests first** — `client/tests/qml/tst_voyage_stats_card.qml` (new; runs under `tst_qml_client`; `TripPlannerMemoriesplugin` already linked, no CMakeLists edit):

- The card paints only binds: header `Voyage Retrospective`, metrics `voyageDistanceLine` / `voyageCountriesLine` / `voyageDurationLine` / `voyagePortSeaLine` / `voyageSpanLine` with captions `Sailed` / `Countries` / `Transatlantic` / `Calls & Sea` (exact strings per Brief 27 K5). The four captions are the complete caption set — they are the `metricSailedLabel` / `metricCountriesLabel` / `metricDaysLabel` / `metricPortsLabel` CONSTANTs, rendering against the first four value lines of the 2×2 grid. **`voyageSpanLine` renders against nothing**: it is the bottom summary strip under the grid, bound to `Memories.voyageSpanLine` alone with no caption (the VM ships no span-label CONSTANT and §3.7 walls ViewModel edits), and the strip is absent when the VM clears the line (no coordinates). Pin the span as the uncaptioned fifth line, not as a fifth caption.
- Self-gating visibility inside the component: `visible: Memories.voyageStatsAvailable && !Memories.trashOpen` (tp-6's phrasing of K1), so placement in PR 4 adds no logic.
- Zero business logic in QML (K2): no arithmetic, no formatting, no pluralization — values arrive finished.
- Styling only via tokens: `Skin.card`, `Skin.rule`, `Skin.ink`, `Skin.muted` on `Skin.kraft` ground (K9); 2×2 metric grid on narrow width, one row on wide (K8) — pin both geometries.

**Touch points.**

- `client/qml/VoyageStatsCard.qml` (new)
- `client/CMakeLists.txt` — add `qml/VoyageStatsCard.qml` to the `TripPlannerMemories` `qt_add_qml_module` QML_FILES (that module currently declares none — first QML document in it).
- `client/tools/word_budget_check.py` — register: `CHROME` ← `Memories.voyageHeaderTitle`, `Memories.metricSailedLabel`, `Memories.metricCountriesLabel`, `Memories.metricDaysLabel`, `Memories.metricPortsLabel`; `CONTENT` ← `Memories.voyageDistanceLine`, `Memories.voyageCountriesLine`, `Memories.voyageDurationLine`, `Memories.voyagePortSeaLine`, `Memories.voyageSpanLine`.
- `client/tests/qml/tst_voyage_stats_card.qml` (new)

**Non-goals.** No `MemoriesScreen.qml` edit (PR 4). No ViewModel/service edits (TP-5 landed). No look-lock/`--page memories` work (Brief 27's PR 4 is not in this wave). No tap-to-Ports navigation (K10 — deferred, see 4.4). No new colors.

**Done-when.** Pins red→green; gate `PASS` with the ten names registered and the total still 24 (binds cost 0); contrast PASS across skins; full `ctest` green.

**Risks.** First QML document in `TripPlanner.Memories` — verify the plugin target still builds and that `MemoriesScreen` (module `TripPlanner.MemoriesUi`, which already `import TripPlanner.Memories`) resolves the type. `·`, `→`, `—` arrive from C++ as `\u00B7`/`\u2192`/`\u2014` (tp-5's ASCII-safe escapes); never retype them as QML literals. Any literal that slips into the card counts against a budget with zero headroom and fails the gate — that failure is the intended guard, not a nuisance.

### 4.4 PR 4 — Place that card on Memories

**Problem.** The card exists (PR 3) but is not embedded. Brief 27 PR 3 / tp-7: place it at the top of the Memories content, decoupled from `showingEmpty`, without disturbing a single `memories-layout-1002` pin.

**Tests first** — `client/tests/qml/tst_memories_screen.qml` (extend, red first):

- The card instance sits in the content column above the capture list and above "Nothing captured.".
- Visible whenever `Memories.voyageStatsAvailable && !Memories.trashOpen`, **including on an empty library** (`capturedCount === 0`) — decoupled from `showingEmpty` (K1's Day-1 visibility).
- Absent — not merely transparent — when `voyageStatsAvailable` is false, and while the trash is open.
- Existing pins stay green: empty-line can reachable with a non-empty trash, Drive rows hidden when `Memories.driveConnected`, take/add/filter rows and 32 px day lines unchanged.

**Touch points.**

- `client/qml/MemoriesScreen.qml` — insert the card as the first child of the content `Column` (the block holding `memoriesEmptyLine`, the `memoriesList` Flickable, and `memoriesDriveOffer`); nothing else moves.
- `client/tests/qml/tst_memories_screen.qml`

**Non-goals.** No restyle of any `memories-layout-1002` geometry (take row, Add photos row, filter columns, day lines, in-flow Drive offer). No Drive-offer changes — its rows already hide on `Memories.driveConnected` (`memoriesNoOffPhoneCopy`, `memoriesDriveActions`, `memoriesNotNow`). No `word_budget_check.py` or `client/CMakeLists.txt` edits (binds registered in PR 3). No new strings. **Brief 27 K10 (tap the card → Ports tab) is deliberately deferred**: `MemoriesScreen` has no `shell`, and plumbing one through `app/qml/MemoriesHost.qml` is a separate ticket; v1 the card is display-only. Say this in the PR body so K10 is a recorded deviation, not an omission.

**Done-when.** Pins red→green; all memories-layout pins and drive-offer pins green; budget `PASS` 24/24; contrast PASS; full `ctest` green; `git status` shows exactly the two files.

**Risks.** The library `Flickable` (`memoriesList`) computes its height from `parent.height - y - (driveOffer.visible ? driveOffer.height + parent.spacing : 0)` — inserting the card shifts `y`; verify on a short library that the Drive offer still lands under "Nothing captured." and never paints over the grid. The `findNamed`-style helpers in the QML tests must not trip over the card when it is absent — assert absence, not zero height.

---

## 5. File-collision note — which PRs share the gate files, and the serialization

`client/CMakeLists.txt` and `client/tools/word_budget_check.py` are the two shared files:

| PR | `client/CMakeLists.txt` | `client/tools/word_budget_check.py` | Other files |
|---|---|---|---|
| PR 1 — sheet QML | **yes** (register `emergency/` QML_FILES) | no (sheet dir unscanned; binds are to `EmergencyPort` in an unscanned file) | `client/qml/emergency/*`, `client/PortEmergencyViewModel.{h,cpp}`, `client/tests/qml/tst_port_emergency_sheet.qml` |
| PR 2 — entry points | no (`PortsScreen.qml` already registered; Today's registration is `features/today/CMakeLists.txt` — a different file) | **yes** (`Today.portInfoLabel`) | `client/qml/PortsScreen.qml`, `features/today/*`, `client/tests/qml/tst_ports_screen.qml` |
| PR 3 — voyage card | **yes** (`TripPlannerMemories` QML_FILES) | **yes** (10 `Memories.voyage*` names) | `client/qml/VoyageStatsCard.qml`, `client/tests/qml/tst_voyage_stats_card.qml` |
| PR 4 — place card | no | no | `client/qml/MemoriesScreen.qml`, `client/tests/qml/tst_memories_screen.qml` |

Therefore:

- **PR 1, PR 2, and PR 3 form one serialized implement chain** — they share `client/CMakeLists.txt` (1 & 3) and `client/tools/word_budget_check.py` (2 & 3), so they never run concurrently and land in the order **PR 1 → PR 2 → PR 3**. PR 2 additionally depends on PR 1 content-wise (entry points open the sheet; tp-3's Condition B).
- **PR 4 is file-disjoint** from all three (it touches neither gate file) and may be implemented in parallel with PR 1/PR 2 — but it embeds the component PR 3 creates, so it merges only after PR 3.
- No PR in this wave touches `tools/verify.ps1`, `tools/verify-ui.ps1`, `host/`, `app/`, or `kit/`. Two different `CMakeLists.txt` files are in play (`client/` and `features/today/`); only the `client/` one is a collision file.

---

## 6. Verification per implement ticket (headless, in this order)

1. `python3 client/tools/word_budget_check.py` → `PASS word-budget`, total `24 (qml 19 + nav 5 + stub 0)` — never above 24, `CHROME_BUDGET` never edited upward.
2. `python3 client/tools/contrast_check.py` → `PASS contrast`.
3. Build the Linux test tree and run `ctest` (targeted test first for the red→green proof, then full). Known baseline: the three Windows-pinned failures in §2; anything else is a regression.
4. `tools/verify-ui.ps1` runs only on the Windows house box, before merge, as its **own step** — never in the same step as `tools/verify.ps1`. The assigning agent screenshots after code review; no implementer launches the app for proofs.

---

## 7. Sources

- `docs/design-brief-23-port-emergency-phrasebook.md` (PR Plan PRs 2–3; K1–K11; stale `CHROME_BUDGET = 23` noted)
- `docs/design-brief-27-voyage-stats-memories.md` (K1–K10; PR Plan; stale 23 noted)
- `docs/reviews/tp-1-viewmodel-phrases-land.md`, `tp-2-emergency-sheet.md`, `tp-3-emergency-entry.md`, `tp-5-voyage-stats-vm.md`, `tp-6-voyage-stats-card.md`, `tp-7-memories-voyage-stats.md`, `tp-land-github.md`
- `origin/wip/spark-emergency-pb` @ `adfe0555` (delegate, sheet test, singleton exposure, CMake shape — sheet file missing)
- Measured files: `client/CMakeLists.txt`, `client/PortEmergencyViewModel.{h,cpp}`, `features/today/TodayViewModel.h`, `features/today/CMakeLists.txt`, `features/today/tests/*`, `client/memories/MemoriesViewModel.h`, `client/memories/VoyageStatsService.h`, `client/qml/{PortsScreen,PlanScreen,MemoriesScreen}.qml`, `features/today/qml/TodayScreen.qml`, `app/qml/AppFrame.qml`, `app/qml/MemoriesHost.qml`, `client/tools/word_budget_check.py`, `client/tests/CMakeLists.txt`, `client/tests/qml/*`, `kit/DestinationCatalogue.cpp`, `tools/verify.ps1`

FLEET_DONE
