# Session handoff 2026-08-27 — living-paper path rewrite (briefs 06b–18)

Give the next session this file. Do not deploy. Do not push. Do not open a PR unless Kelby says so.

The earlier snapshot in this same filename (commit `ae245b3`) is superseded. Remnants 1–4, remnant-3 host/kit paper, the Layer 3 paper slice, and the briefs 06b / 08–18 path rewrite are done. Dated `SESSION-HANDOFF-2026-08-23` through `08-25` stay historical.

## Where you are

Repo `D:\projects\tripplanner`. Branch `brief-14/group-positions`. This paper commit sits on `ae245b3`. Do not push.

| What | State |
| --- | --- |
| Work | Living-paper path rewrite (briefs 06b–18 + `CLAUDE.md`). This file's commit. Previous tip `ae245b3` stamp. |
| Also local | `ae245b3` stamp. `4fd1e09` Layer 3 recipes. `27fa063` living paper + leftover `gone` prefixes. |
| Origin tip | `ae245b3` Stamp the 2026-08-27 handoff with leftover-cleanup commit hashes. |
| This file | On the branch tip after the paper commit. Confirm with `git log -1 --oneline`. |
| Production | Still `:8091` at `Z:\Dad\Coding\TripPlanner\pb\`. Copy dest unchanged. Do not restart/deploy. |

`master` is still `38f86e6`. No PR for this branch.

## Commits since Brief 14

```
ae245b3 Stamp the 2026-08-27 handoff with leftover-cleanup commit hashes.  origin
4fd1e09 Name app wiring files and thicken verify recipes without gating Layer 3.  origin
27fa063 Rewrite living paper onto host/ and kit/ homes and lock leftover gone prefixes.  origin
f1b54f4 Record the 2026-08-27 handoff after owner tests and Layer 2 leftover.  origin
d3578bc Move Qt tests onto owner homes and fail leftover paths.   origin
91e129b Refresh 2026-08-27 handoff to the pushed Keel state.     origin
66d096a Track .cursorignore so clones skip build trees.          origin
c8b1f74 Make Import DAG a Layer 2 check and fix CLAUDE.md live homes.
642f61f Finish leftover Keel cleanup onto owner CMake and Host homes.
173bae5 Refile the tree onto Keel unique homes and two Features.
27d12ef docs: record Brief 14 as built and re-baseline production to depth 5
```

This session: docs only. Living-paper path retarget on briefs 06b and 08–18. Feature homes (`features/today`, `features/leave-by`); `kit/TripData` / `SkinCatalogue` / `DayIdentity*`; flat `client/FixtureTrip` / `TripDataParser` / caches / Theme; `host/tests` Node and channel tests; `kit/data` + `host/tools` packs; app shell QML (`StubScreen`, `NavIcon`, `AppFrame`, `Destinations`). Brief 13 invented `leaveby_walk` → shipped `walk_methods` twin + `client/assets/leaveby/walk_manifest.json` (by_port minutes on the manifest; methods pack is methods/berths only). Halifax walk **18** in the brief is the original pin; live manifest is 17 — do not “fix” that here. Brief 14 checkins file is `host/pb_migrations/016_checkins.js` (autodate stays 012). Status headers: brief 10 shipped PR #56; brief 11 shipped PR #57; brief 13 built wave 8, no GitHub PR. CLAUDE.md: briefs 03–14 shipped/built vs 15–18 remaining; Host owns server work 01–05/07–09 and living brief files are 03–18 (no 01/02 files); `product_lock` boolean is unique homes + root `add_subdirectory` only, not the Product-lock milestone. Punch-list closed: brief 10/17 `tst_artwork_channel` + FakeArtworkTransport → `host/tests`; brief 13 by_port on walk_manifest; brief 12 dropped `src/ashore/`. Census `_work/stale-paths-census.md`. Audit `_work/paper-diff-review.md`. Proof `_work/live-path-proof.md`.

## Tree (Keel)

Unique homes: `client/`, `host/`, `kit/`, `app/`. Features: `features/today`, `features/leave-by`. **No `features/group`.** Old piles are gone (`pb/`, `data/`, `tests/`, `client/src/`).

| Path | Owns |
| --- | --- |
| `features/today` | TodayViewModel, ashore, TodayScreen, diary QML, CaptureBar, JournalGrain. URI `TripPlanner.Today`. Tests: `features/today/tests/`. |
| `features/leave-by` | LeaveByViewModel, engine, walk pack, GroupLine, LeaveByScreen. URI `TripPlanner.LeaveBy`. Tests: `features/leave-by/tests/`. |
| `client/` | JsonFileStore, fixtures, caches, SkinController. URI `TripPlanner.Skin` (`client/qml/Theme.qml`). Tests: `client/tests/` (incl. `fake/FakeTripRepository.h`, `qml/tst_theme.qml`). |
| `host/` | PocketBase (`pb_hooks` / `pb_migrations` names kept), Qt channel, `DayTripRepository`, `host/tools/`. Node tests and Qt tests both under `host/tests/` (CMake lists the `.cpp` only). Fake: `host/tests/fake/FakeArtworkTransport.h`. |
| `kit/` | TimeDomain, SlackLadder, GroupFeed, SyncChip, SkinCatalogue, TripData, DayIdentity*, `LeaveByTypes.h`, `kit/data/` packs, `kit/vendor/comfy-client.cjs`. Test helper `kit/cmake/TpAddTest.cmake` (included from root when `TP_BUILD_TESTS`). Harness `kit/tests/` (`TpNoModalDialogs.h`, `TpPropertySweep.h`, `TpWriteFile.h`, shared `tst_qml_main.cpp`). |
| `app/` | main, SessionAttach, Fonts, shell QML, Android, **app-owned** Qt tests, `app/tools/launch.ps1`. |
| `tools/` | Only `keel-check.ps1`, `keel-gate.json`, `verify.ps1`, `verify-ui.ps1`, `hook-require-model-tier.mjs`, `hook-block-destructive-git.mjs`. |

App-owned tests still in `app/tests/`: `tst_android_*`, `tst_build_android`, `tst_face_probe`, `tst_models`, `tst_fonts`, `tst_session_attach`, `tst_qml_main.cpp`, `qml/tst_jill_bottom_nav.qml`, `qml/tst_shell.qml`.

Configure: `cmake -S .` (not `-S client`). Launch: `app/tools/launch.ps1`. Client gate: `tools/verify-ui.ps1`. Server gate: `tools/verify.ps1` (dotsources `host/tools/pb-local.ps1`).

`product_lock` is `true`. That boolean is **only** unique homes + root `add_subdirectory`. It is not the full Product-lock milestone in `docs/keel.md`.

Kernel `docs/keel.md`. Annex `docs/keel-tripplanner.md`. Refile map `docs/keel-refile-map.md`. Leftover map `docs/keel-leftover-map.json`.

Rule 7 named exceptions (still in force): Group is a leave-by sub-feature; production dest stays `Z:\Dad\Coding\TripPlanner\pb\`.

## Layer 2 (on)

Import DAG, leftover mapping, Feature CMake glob, secret/storage scans.

**DAG.** Quoted `#include` resolving to another home, QML `import` of a product URI, live `target_link_libraries` / QML `DEPENDENCIES`. Allowed: app → Feature/Client/Host/kit; Feature → Client/Host/kit; Client → kit; Host → Client/kit. Feature → Feature and Client → Feature/Host are illegal. `kit/LeaveByTypes.h` is the Client/Feature break. Tests: `host/tests/tools/keel_dag.test.js`. Legal on this tree: Today includes Host (`AssetChannel`). Host includes Client caches.

**Leftover map.** `tools/keel-gate.json` `leftover_map` → `docs/keel-leftover-map.json`. `gone` prefixes: `pb/`, `data/`, `tests/` (repo root only), `client/src/`, `client/qml/screens|components|theme/`, `host/tests/shared/`, `host/tools/vendor/`, `app/tests/fake/`, plus exact moved `app/tests/…` files (including `tst_link_boundary.cpp`) so the old inventory cannot return. `allow`: `docs/`, `.github/`, the six `tools/` files, listed root papers, `.claude/settings.json`, `.grok/` (tracked `refresh-docs.rhai`). Unique-home files are legal except when they match `gone` (`client/src/` is inside `client/` and still red). Empty leftover directories fail, not only files. Tests: `host/tests/tools/keel_leftover.test.js`. Vendored copy is `kit/vendor/comfy-client.cjs`. jscpd ignore is only `**/pb_hooks/*_pack.js`.

**Feature glob.** Root `CMakeLists.txt` must `file(GLOB … features/*/CMakeLists.txt)` and `add_subdirectory` each. Hand-listed `add_subdirectory(features/today)` fails. Unique homes stay explicit `add_subdirectory` lines.

**secret_pattern / storage_pattern.** On in `keel-gate.json`. Scan Feature `*.cpp`/`*.h`/`*.ps1`/`*.cmake`/`CMakeLists.txt`. Comments are not stripped. Feature tests are in the Feature folder, so they are scanned: do not write `PocketBase`, `JsonFileStore`, or `QIODevice::WriteOnly` there. Temp-file writes go through `kit/tests/TpWriteFile.h`. Legal: `#include "LeaveByCache.h"`, `QFile::exists`, `QIODevice::ReadOnly`, `TP_ARTWORK_PASSWORD` forwarding.

Composition-line / product-switch / writer-origin stay Layer 3. Not in the gate. Paper slice: `docs/keel-tripplanner.md` App wiring names `main.cpp`, `SessionAttach.cpp`, `AppFrame.qml`, `app/CMakeLists.txt`. Checklist `docs/keel-layer3-review.md`. Feature/Client/Host `verify.md` recipes thickened; headings unchanged.

## Gates (quoted from the runs)

This session (leftover tests + keel-check; full `verify.ps1` / `verify-ui.ps1` not re-run):

```
keel leftover tests 28/28
keel-check: ok (product_lock=True has_host=True features=2 feature_root=features/present)
```

Last full gates, after `d3578bc`:

```
keel-check: ok (product_lock=True has_host=True features=2 feature_root=features/present)
PASS  migrations 16/16  collections 35/35 ruled  assertions 2410/2410  coverage line 99.63 branch 95.36  clones 0
PASS verify-ui  tests 40/40  coverage line 99.14 floor 99
```

(`+27` leftover suite vs Import DAG `2383`; verify-ui `40` binaries, not `34` — per-home QML runners plus split suites. Coverage floor walk skips `[\\/]tests[\\/]`. OpenCppCoverage `--excluded_sources` lists every owner `tests/` dir.)

keel-check needs **pwsh** (PowerShell 7). Windows PowerShell 5.1 refuses `#requires -Version 7`. Wrapper if you re-run verify-ui: `_work/run-verify-ui.cmd`. PATH must include `C:\Program Files (x86)\Microsoft Visual Studio\Installer`. Never `foreach ($home in …)` in PS 5.1. Coverage walk must skip `_work` and `CMakeFiles`.

## Commands

```
pwsh -File tools/keel-check.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
cmd.exe /c D:\projects\tripplanner\_work\run-verify-ui.cmd
```

Qt: `C:/Qt/6.11.1/msvc2022_64`.

## Next session (optional remnants)

Nothing is blocking. Tree follows Keel.

1. **Not now:** Briefs 15–18 Feature folders (StubScreen / Destinations stay app). Live `:8091` folder rename.
2. Layer 3 Plumb/Bugbot automation only if Kelby wants it. Paper checklist already in `docs/keel-layer3-review.md`. Not a keel-check.
3. Living-paper Keel path rewrite for briefs 06b–18 is **done**. Dated handoffs 08-23–08-25, autodate runbook, `phase-a-depth*` stay historical.
4. **New tracked root file** still needs leftover-map `allow` or a home.

## Traps

- `git restore` / `checkout` of paths / `clean` / `reset --hard` are blocked (destructive-git hook). Rewrite files deliberately.
- Do not mkdir `features/group`. Do not mkdir Features for briefs 15–18.
- Only `TripPlannerNetwork` may list `Qt6::Network`. Feature/Client/kit/app Core must `tp_forbid_network`. Host `tst_artwork_channel` may link Network; verify-ui path is `host/tests/tst_artwork_channel.cpp`.
- Host → Client is legal. Client → Host is not. Client → Feature is not. Feature → Feature is not. Feature/Client/Host/kit tests must not link `TripPlannerCore` or `TripPlannerAttach` (app).
- Production copy scripts still target `Z:\Dad\Coding\TripPlanner\pb\`. Git source is `host/`.
- `tools/verify-ui.ps1` `$RepoRoot = Split-Path -Parent $PSScriptRoot`.
- Old `client/_work` build trees: gitignored; `.cursorignore` keeps Cursor off them. Coverage walk must skip `_work`.
- Layer 2 Feature folders need `CMakeLists.txt` + `verify.md` with headings in order: Sub-features, How to get to it (user POV), Gotchas.
- Feature test sources matching `secret_pattern` / `storage_pattern` fail CI. `TpWriteFile.h` exists because of that, not as a storage executor.
- `host/CMakeLists.txt` `add_subdirectory(tests)` is the Qt tests. Node tests already lived in `host/tests/`; do not glob `*.js` into CMake.

## Progress files (gitignored `_work/`)

`_work/stale-paths-census.md`, `_work/paper-diff-review.md`, `_work/live-path-proof.md` — this session’s census, audit, and disk proof. Earlier notes: `_work/qt-test-owner-map.md`, `_work/layer2-leftover-spec.md`, `_work/paper-stale-paths.md`. Canonical maps: `docs/keel-refile-map.md`, `docs/keel-leftover-map.json`.
