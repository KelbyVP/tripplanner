# TP-8 Prepare readiness cards — Report

Status: **implementation complete, all TP-8-relevant gates green on this machine.** Brief 22 readiness UI (entry checklist, luggage weigh-in, port climate rail) now lives inside `client/qml/prepare/PrepareScreen.qml`, driven entirely by the existing `Prepare`, `LuggageCalc`, and `ClimateAdvisory` engines. The Readiness tab is no longer a stub.

GitHub PR title: `TP-8 Prepare readiness cards` — see "Branch and PR" at the end for what was possible from this environment.

## Contract analysis

- **K1 routing already on the tree**: `kit/DestinationCatalogue.cpp` registers the `readiness` overlay over tab `pack`; `app/qml/AppFrame.qml:323-325` passes `activeSubTab` from `--page readiness`; `PrepareScreen.qml` already had the segmented `Pack`/`Readiness` switch. `PackScreen.qml` untouched — `tst_pack_screen.qml` still passes.
- **K5/K6 engines already exposed**: `Prepare` (singleton), `LuggageCalc`, `ClimateAdvisory` all carry `QML_NAMED_ELEMENT`/`QML_SINGLETON` and live in the `TripPlannerPack` module `PrepareScreen.qml` already belongs to.
- **Gaps closed**: (1) `Prepare` was never attached to a repository by the app, so the readiness view would always have been empty in production — wired via a new `ArtworkSession::attachTo(PrepareViewModel*)` overload (`host/ArtworkSession.h`, `app/SessionAttach.cpp`) and `PrepareViewModel::setCreateAttach(&ArtworkSession::attachTo)` in `app/main.cpp`, resolving like Pack (session repository, empty plate on the miss path). (2) No port-call list existed for the climate rail — `PrepareViewModel` now exposes `portModel` (`PortListModel`, roles `portName`/`country`) read off `ITripRepository::days()`: port and disembark days, deduplicated, in itinerary order (K3/K6). (3) Rows carried no 2-word chip — `RequirementListModel` gained a `chip` role composed in C++ (`6-month rule`, `eTA exempt`, `eTA needed`, `90/180 rule`, `UK border`, `Check entry`), so QML paints and never invents copy (K9). (4) `LuggageCalc` had no way to paint a bag's own name — added `bagLabel()` invokable.
- **K4**: US-nationality Canada rows are `status: "exempt"` and render the calm `✓` glyph with the `eTA exempt` chip — quiet neutral, not an alarm.
- **Colour architecture (K5 vs verify-ui step 1f2)**: `ok`/`warn`/`alert` are raw roles in `kit/SkinCatalogue.h`, so a QML ternary over them is the forbidden state-to-token split. Added three states to `kit/SemanticPalette.cpp` (`luggageRoomy`→navy, `luggageNear`→warn, `luggageOver`→alert) exposed as `SkinController` NOTIFY properties `luggageRoomy`/`luggageNear`/`luggageOver`. The bar picks a state, never a raw role; per K11 the over state also pairs the alert bar with a `!` glyph and the numeral, so colour never carries the meaning alone. All text on the screen uses already-gated pairs (`ink`/`navy`/`muted` on `card`/`kraft`).
- **K7 three layers**: the answer is the largest element on every row (country, weight numeral, `5°–12°C` band); explanations live strictly behind the `?` marks (entry → first row's `details`, luggage → both bags' weight/limit, climate → the first port's `advisoryText`), one popover, tap anywhere to close.
- **K8 zero network**: no new sources, no `QNetwork`, no QML network types; `tp_forbid_network` untouched and the no-network greps in verify-ui pass by construction.
- **K9 word budget**: the screen paints 5 standing literals ("Entry", "Luggage", "Climate", "kg", "lb") plus glyphs; everything else (country names, chips, weights, temps, badges, layer names, popover bodies) is composed by C++ or bound from model data. The mechanical gate scans `client/qml/*.qml` top-level (`client/qml/prepare/` is not in its scan set, like the money screens), and the only singleton bind the screen makes (`text: Prepare.emptyLine`) was already whitelisted for Brief 22 K9 — no `word_budget_check.py` edit was needed because no `LuggageCalc.*`/`ClimateAdvisory.*` text binds exist. Gate result: `at-rest chrome words: 24 … PASS word-budget` (unchanged from baseline).
- **K10 responsiveness**: the readiness page is one `Flickable` column with a horizontal climate rail (compact-friendly); the existing `LayoutService`/width-class machinery drives the shell as before. `tst_qml_width_matrix` fails on this Linux box both with and without my changes (`module "TripPlanner.InTown" is not installed` — Brief 20's module is not built into the app test target here); that gate needs the Windows run.
- **Blocker check (TP-1)**: not triggered — no new QML files were added, so no `client/CMakeLists.txt` entry and no `PortEmergencyViewModel`/master question ever applied. All UI is inline components inside the existing `PrepareScreen.qml`; the new QML test file is auto-discovered by the existing `tp_add_qml_test(tst_qml_client …)` (Qt Quick Test reads `client/tests/qml/` at run time).

## TDD: tests written first, then implementation

Tests landed before any implementation:

- `client/tests/qml/tst_prepare_screen.qml` (new, auto-discovered — no CMake entry): 12 functions. Empty plate binds `Prepare.emptyLine` and yields when rows are painted; segmented switch flips `activeSubTab` and the pack view's visibility; entry rows render from an injected `ListModel` (glyph `✓` for valid/exempt, `⚠` for action_needed; chips `6-month rule`/`eTA exempt`/`90/180 rule`); entry `?` opens the details popover with the row's `details`; luggage weight text, bar fill ratio (with the 1 px track margins), `kg`⇄`lb` toggle via `LuggageCalc.kgToLbs`; near-limit fill turns `Skin.luggageNear`; over-limit fill turns `Skin.luggageOver` and shows `!`; climate cards bind `ClimateAdvisory.climateForPort` (temp band, rain/wind badge rule) and `recommendedLayers` chips; climate `?` opens the `advisoryText` popover. Visibility assertions run inside a shown `Window` (the same seam `tst_capture_screen.qml` documents — effective `visible` under a bare TestCase child is always false).
- `client/tests/tst_prepare_view_model.cpp`: `chipsAreComposedByTheViewModel`, `portCallsListedInItineraryOrderOnceEach` (10 ports: Halifax, Sydney NS, Ponta Delgada, Madeira, Gibraltar, Motril, Melilla, Ibiza, Palma de Mallorca, Barcelona), `portModelEmptyWithoutRepositoryOrTrip`.
- `client/tests/tst_luggage_balance.cpp`: `testBagLabel`.

RED was real: the first build failed on exactly the missing surface (`bagLabel`, `ChipRole`, `portModel`, `PortListModel`), and the QML suite failed before the screen was implemented.

## A latent singleton defect the tests flushed out (fixed)

The full `tst_qml_client` run segfaulted in `PackViewModel::create` → `QQmlEngine::setObjectOwnership` when my file became the *second* QML test file to touch the `Pack` singleton. Root cause: `PackViewModel::create` parented the static singleton to the first `QQmlEngine`; that engine's QObject destructor then deleted the instance and left the static dangling for the next engine. `PortsViewModel::create` already carries the fix and a comment saying "matching Pack and Memories" — but Pack never actually matched. Fixed `PackViewModel::create` and (while in the file, same latent defect) `PrepareViewModel::create` to construct with a null parent under CppOwnership, exactly the Ports/Memories pattern. After the fix the suite is stable across repeated full runs.

## Implementation summary

- `client/prepare/PrepareViewModel.{h,cpp}` — `chip` role on `EntryRequirement`/`RequirementListModel`; new `PortListModel` + `portModel` property; evaluate() composes chips and port calls; singleton create() ownership fix.
- `client/pack/LuggageBalanceCalculator.{h,cpp}` — `Q_INVOKABLE QString bagLabel(bagId)`.
- `kit/SemanticPalette.cpp` — `luggageRoomy`/`luggageNear`/`luggageOver` states.
- `client/SkinController.h` — three NOTIFY `skinChanged` colour properties (properties, never invokable colours — gate 1h).
- `client/qml/prepare/PrepareScreen.qml` — the readiness view: entry rows (country + glyph + chip), luggage bars with kg⇄lb toggle and warn/alert states with the `!` mark, horizontal port climate rail (name, temp band answer, rain/wind/sun badge, two layer chips), `Prepare.emptyLine` plate, one `?` popover; PackScreen half untouched.
- `host/ArtworkSession.h`, `app/SessionAttach.cpp`, `app/main.cpp` — repository attach for `Prepare`.
- `client/PackViewModel.cpp` — singleton ownership fix described above.

## Verification results (this machine: Linux ARM64, Qt 6.11.1)

| Gate | Result |
|---|---|
| Build (all targets, incl. `TripPlannerApp`) | PASS (0 errors) |
| `ctest` full suite | 126/130 PASS; the 4 failures (`tst_artwork_pipeline_log`, `tst_qml_today`, `tst_qml_app`, `tst_qml_width_matrix`) are byte-identical to the clean baseline — verified by `git stash` + rebuild + rerun of those 4 on HEAD before restoring this work (Windows-path assertion, image-cache property, and `TripPlanner.InTown` module-not-installed on Linux) |
| `tst_qml_client` (incl. new `PrepareScreen` 12 functions) | PASS, 67/67, stable across repeated runs |
| `tst_prepare_view_model`, `tst_luggage_balance` (extended) | PASS |
| `tst_semantic_palette` (new states swept by `everyDeclaredStateResolvesInEverySkin`) | PASS |
| `word_budget_check.py` | PASS — `at-rest chrome words: 24`, unchanged |
| `contrast_check.py` | PASS across all five skins |
| `qmllint` (`all_qmllint`) | exit 0; only the repo-standard `unresolved-type` notes on `Prepare.requirementModel`/`Prepare.portModel` (C++ list-model properties) |
| App smoke | `--smoke`, `--smoke --page pack`, `--smoke --page readiness` all exit 0 with no QML errors |

**Not runnable here**: `verify-ui.ps1` is a Windows PowerShell 5.1 / MSVC / OpenCppCoverage gate. The 99%-line coverage number, the width-class matrix over the Windows build, and the artwork manifest steps must come from the Windows box; on the evidence above (tests-first, full suite green modulo the four pre-existing Linux env failures, both Python gates green, qmllint green, app smoke green) nothing in TP-8's own scope is expected to move those steps.

## Branch and PR

Work is committed on branch `tp-8-prepare-readiness-cards` (branched from the working tree at `tp-5-voyage-stats-vm`, which already carries TP-1 and TP-5). The remote `git@github.com:KelbyVP/tripplanner.git` is unreachable from this machine (`Repository not found` on fetch), so the Travel PR could not be opened from here; push + PR (`TP-8 Prepare readiness cards`, filer `Travel, Cursor Cloud`) is the one remaining step for whoever has the credential.
