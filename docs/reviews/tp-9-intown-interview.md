# TP-9 In Town interview and shortlist — Working Report

Status: COMPLETE (local gates green; verify-ui.ps1 pending on the Windows toolchain)

Landed: branch `tp-9-intown-interview`, commit `1db9cc50` "TP-9 In Town interview and shortlist" (20 files). Not pushed and no PR opened: origin is unreachable from this sandbox and push/PR wait for Kelby. PR title per the filer: `TP-9 In Town interview and shortlist`.

## Starting state

TP-9 asks for the remaining Brief 20 product: the In Town flow must move from an empty plate (`InTown.isEmpty` / "No plan for this place yet.") to a working interview plus shortlist/vote surface, per `docs/design-brief-20-in-town.md`. The constraints are explicit: no schema operations against the `:8091` production store, `022_intown.js` stays tree-only (never applied to production), the interview must be useful with no AI, and any new `client/CMakeLists.txt` sources are blocked unless TP-1's `PortEmergencyViewModel` is already on origin/master. Work proceeds test-first (TDD), verified with `verify-ui.ps1`, reusing existing `client/intown/*`, `client/qml/InTownScreen.qml`, and `kit/data/intown/packs/`. Next step: survey the contract document, the existing InTown domain model (`TasteProfile`, `InTownFit`), the QML screen, and the test layout before writing the first failing tests.

## Survey results

- **What already exists** (this branch `tp-1-viewmodel-phrases` carries brief-20 host PRs 1–9 plus TP-1): the pack `kit/data/intown/packs/2026.08.1.json` is complete — 14 questions with `target`/`options` per answer, `interest_tags` / `cuisine_tags` / `activity_tags` closed lists, and `veto_on_cant` (K8/K44). Two places (Halifax, Barcelona) with catalog rows carrying coords, hours, tags, `independence`. Client services exist and are tested: `TasteProfile` (T4 struct, `toTripInterestsJson` for T2, `hasHardConflict` for K41), `TasteProfileService` (JsonFileStore-backed load/save, `exportTripInterests`, `hasHardConflict`), `InTownVoteService` (K24 unique-rank cycling, `setMark`, K41 `projectHardConstraints`, JSON roundtrip — covered by `client/tests/tst_intown_vote.cpp`). Kit ships `InTownFit.h` with `InTownOption`/`assembleInTown` and its tests. `InTownViewModel` is the empty plate plus PR-9 look-lock only. `InTownScreen.qml` paints exactly one at-rest line.
- **What TP-9 adds**: nothing in C++ loads the interview pack yet, so PR 2's on-device interview (one question per plate, answers projected to `TasteProfile` per the pack's `tags_from_answer` targets, saved through `TasteProfileService`) is the first deliverable. Then the ballot/shortlist surface: pack-backed shortlist cards for a place window, rank/Can't/Skip through `InTownVoteService`, K41 projection on paint, and the K25 status copy ("Tell us about you." / "Your picks." / "Waiting on …" / offline). All QML binds stay `InTown.*` (K26); new at-rest binds get registered in `word_budget_check.py` and pinned in `tst_intown_chrome.cpp`.
- **Constraints cleared**: `client/CMakeLists.txt:22` already carries TP-1's `PortEmergencyViewModel.cpp`, so the BLOCK on new CMake sources does not fire. `022_intown.js` is treated as tree-only — this PR touches no schema, no `:8091` operations, no descriptor, and no `Qt6::Network` link for the client (`tp_forbid_network` on `TripPlannerInTown`).
- **Gate reality**: `verify-ui.ps1` is a Windows PowerShell/MSVC/Qt-6.11.1 gate and cannot run on this Linux sandbox; the plan is to make every new test runnable locally (Qt6 build with Ninja) and to run `verify-ui.ps1` where the gate's toolchain exists, reporting honestly which runs happened where.

## Plan (locked for this PR)

TDD, tests first. Scope = Brief 20 PR 2 (interview on device) plus the client half of PR 5 (ballot/shortlist), one PR, zero schema/`022`/server work, client still links no `Qt6::Network`.

- **`client/intown/InTownPack.{h,cpp}`** — pure reader for `kit/data/intown/packs/2026.08.1.json`: closed vocabularies + `veto_on_cant` (K8/K44), the 14 questions with their `tags_from_answer` targets (K34), and place rows (town pair + option rows mapped to kit `InTownOption`). Miss/parse failure yields an empty pack; never invents.
- **`client/intown/InTownInterviewSession.{h,cpp}`** — non-QObject session: one question per plate, raw answers keyed by question id, and `buildProfile()` projecting once onto T4 — Q6+Q7 route `hard_food` vs `soft_food`, Q9 lands `soft_activity` unless Q11 promoted the tag, Q10 clamps 5–40 (default 20), Q12 sets `split_ok`, Q13/Q14 stay T4-only (`pair_with`, `notes`), unknown tags refused (K4/K5/K8/K34).
- **`InTownViewModel` extensions** (all copy via flat binds for K26/BIND_RE): `openPlace(name, country, deadlineMin)` builds pack-backed shortlist cards (drawn plates K35: kind glyph + Skin, name ≤ 3 words, duration, cost, fits/too-far via kit `inTownFitsDeadline` + K19 budgeted duration `max(dur+20, dur×1.2)`); rank tap cycles through `InTownVoteService` (K24); Can't/Skip (K6); K41 hard-tag projection auto-cants on paint; K25 status copy ("Tell us about you." / "Your picks." / "Waiting on …" / " Offline." suffix); `retakeInterview()` keeps the interview refreshable (K3).
- **`InTownScreen.qml`** — three honest states on the existing plate: interview flow, shortlist with rank badges, empties unchanged. QML computes nothing.
- **Gates touched** (client only): `word_budget_check.py` gains the new at-rest `InTown.*` binds in CHROME/CONTENT with comments; `tst_intown_chrome.cpp` pins the chrome words and K25 states (K26: bound chrome is a C++ pin); new `client/tests/tst_intown_interview.cpp` covers pack + session + T4 save/reload. `client/CMakeLists.txt` gains the two sources (BLOCK cleared: `PortEmergencyViewModel.cpp` already on the branch) and embeds the pack as a qrc resource for on-device reads.
- **Local verification**: standalone Ninja+g++ harness (Qt 6.4.2) compiling the intown sources + new tests, since the MSVC gate cannot run here; the full `verify-ui.ps1` run is logged separately when the Windows toolchain is available.

## Red/green log

- **RED 1 (compile)**: the new suite cannot build — `Cannot find source file: client/intown/InTownPack.cpp` (CMake configure, `/tmp/opencode/tp9-build-red.log` path): the tests name an API that does not exist yet.
- **RED 2 (assertions)**, after the sources existed: `saveAndReloadRoundTrip` (test bug — chips toggled on a choice question), `statusLineStatesFollowK25` (test story bug — switching the current traveler to someone with no profile), `openPlaceBuildsThePackShortlist` (Halifax carries **5** pack rows, not 4), and `rankTapCyclesThroughTheViewModel` — the last one exposed a **real product defect**: `InTownVoteService::cycleRank` had no fourth-up refusal, so a fourth card could take rank 1 and four ups could coexist, which K24 forbids.
- **Fix at the cause**: `cycleRank` now refuses a fourth join outright when three distinct cards already hold ranks 1–3 (`client/intown/InTownVoteService.cpp`), with its own service-level test `testFourthUpIsRefusedK24` in `tst_intown_vote.cpp` (the joining card demotes the standing rank-1 only while fewer than three ups stand). Test bugs fixed in place; Halifax count corrected to 5.
- **GREEN**: local harness totals — `tst_intown_interview` 22 passed / 0 failed; `tst_intown_chrome` 15 passed / 0 failed; `tst_intown_vote` 7 passed / 0 failed (Qt 6.4.2, arm64 Linux, offscreen). Kit regressions after the additive `InTownOption` cost fields: kit `tst_intown_fit` 8/0 and `tst_intown_assemble` 10/0 on the same harness. These are the only runs so far; the MSVC `verify-ui.ps1` gate has not run in this sandbox.

## Shipped surface

- `client/intown/InTownPack.{h,cpp}` — pack reader: closed vocabularies, `veto_on_cant`, 14 questions with targets, places → kit `InTownOption` (now carrying `costAmount`/`costCurrency`). A miss loads empty.
- `client/intown/InTownInterviewSession.{h,cpp}` — one-question-per-plate session; `buildProfile()` projects T4 exactly once (Q7 routes Q6 to `hard_food`/`soft_food`, Q5 likes never join hard, Q11 promotes over Q9, Q10 clamps 5–40 default 20, Q12 `split_ok`, Q13/Q14 personal-only); unknown tags refused at tap and at projection.
- `client/intown/InTownViewModel.*` — `openPlace` (pack-backed shortlist, K41 auto-cant on paint, K25 status line), interview controls (`begin/toggle/choice/number/text/next/back/finish/retake`), `tapCard`/`cantCard`/`skipCard`/`rankFor`/`markFor`, pure `cardFits` (K19 budgeted duration through kit, margin 20/30, never a Leave-by call). Pack path: tree under `TP_REPO_ROOT` (test builds), `:/kit/data/intown/packs/2026.08.1.json` in production (app resource alias).
- `client/qml/InTownScreen.qml` — three honest states on the plate: empty copy unchanged, interview plates (chips/rank badges/choice/number stepper/text), shortlist with drawn-plate cards (kind glyph, name, duration, cost, Fits/Too far, rank numeral, Can't/Skip), retake control. Zero `text:` literals; every string is an `InTown.*` bind.
- `client/intown/InTownVoteService.cpp` — root-cause fix: the fourth `up` is refused (K24) once three distinct cards hold ranks 1–3; joining while fewer stand still demotes the standing rank-1. Pinned at both service and ViewModel levels.
- `client/tests/tst_intown_interview.cpp` (22 tests), `tst_intown_chrome.cpp` (+10 tests incl. K25 states, K41 auto-cant, K24 cycle/refusal, chrome word pins, kit-deadline card fits), `tst_intown_vote.cpp` (+1), `client/tests/qml/tst_intown_screen.qml` (screen binds, pack-driven plates, card fields — runs under the gate's QML target, which now links `TripPlannerInTownplugin`).
- `client/CMakeLists.txt` — two new `TripPlannerInTown` sources; `app/CMakeLists.txt` embeds the pack via the house `tp_alias_resource` + app `RESOURCES` shape (the same seam as `walk_manifest.json`/`synced_collections.json`), avoiding the static-library resource-init pitfall.
- `client/tools/word_budget_check.py` — `InTown.statusLine` + fixed control labels in CHROME (with comment), pack-driven interview/hero/heading binds in CONTENT; gate passes at 24/24 words because all new copy is binds (K26).

## Constraints honored

- No schema operations, no `host/` changes, `022_intown.js` untouched and unapplied (K40); no `:8091` contact of any kind.
- No `Qt6::Network` anywhere in the change; `tp_forbid_network(TripPlannerInTown)` unchanged, no QtNetwork include added.
- Interview works with no server and no AI (pack-driven, on-device, T4 via `JsonFileStore`).
- `client/CMakeLists.txt` source additions: BLOCK cleared — `PortEmergencyViewModel.cpp` is on this branch (TP-1).
- K15/K25/K26/K32/K34/K35/K41 pins all covered by the new tests.

## Gate status (honest ledger)

| Run | Result | Where |
|---|---|---|
| New C++ suites (interview/chrome/vote) | 22+15+7 pass, 0 fail | Linux harness (Qt 6.4.2 arm64, Ninja, offscreen) |
| Kit regression (fit/assemble) | 8+10 pass, 0 fail | same harness |
| `word_budget_check.py` | PASS 24/24 | repo tool, run locally |
| `qmllint` | parses clean; module-resolution warnings expected outside a build tree | local 6.4.2 tools |
| `tools/verify-ui.ps1` (MSVC, Qt 6.11.1, coverage floor 99, qmllint in-context, QML tests) | **not run** | requires the Windows toolchain; this sandbox is Linux with 6.4.2 and cannot configure the tree (`find_package Qt6 6.11` fails locally) |
| `tools/verify.ps1` (server) | not run, not needed | no host/ changes in this PR |

Open items for the gate run on Kelby's machine: the full client build (captures the InTown QML under `all_qmllint` with resolved Skin module), the QML test via `tst_qml_client` now linking `TripPlannerInTownplugin`, the coverage floor over the two new source files, and the no-network greps.

## What this PR does not do (by contract)

- No vote/interests/commit transport: the T2 push, the vote descriptors' server ops, and `POST /api/tp/intown/commit` belong to the host PRs already in the tree; this PR keeps the ballot local (per-process) and leaves the interests export (`TasteProfileService::exportTripInterests`) as the seam the traveler channel consumes next.
- No host GET for `intown_windows`: window ids stay with PR 5's repository work; `openPlace` takes the day deadline as a parameter until then.
- No look-lock coupling into `openPlace`: PR 9's in-memory Halifax window behavior is unchanged and still pinned.
