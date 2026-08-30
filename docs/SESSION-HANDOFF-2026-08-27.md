# Session handoff 2026-08-27 — Brief 15 PR 1 (CaptureIndex)

Superseded for "where next" by `docs/SESSION-HANDOFF-2026-08-30.md` (Brief 15 PR 2). Keep this file for the PR 1 stamp.

The earlier snapshots in this same filename (living-paper path rewrite, leftover cleanup stamps) are superseded. Dated `SESSION-HANDOFF-2026-08-23` through `08-25` stay historical.

## Where you are

Repo `D:\projects\tripplanner`. Branch `brief-14/group-positions`, **ahead of origin**. Do not push.

Quoted before this docs commit (`git status -sb` / `git log -6 --oneline`):

```
## brief-14/group-positions...origin/brief-14/group-positions [ahead 4]
dd66ace Harden CaptureIndex atomic writes and IPlatformServices stub home.
673b10d Add CaptureIndex and CaptureClock for Brief 15 PR 1.
20e4893 Stamp the 2026-08-27 handoff with the living-paper commit hash.
67ab0c7 Retarget living briefs 06b-18 onto Keel homes.
ae245b3 Stamp the 2026-08-27 handoff with leftover-cleanup commit hashes.
4fd1e09 Name app wiring files and thicken verify recipes without gating Layer 3.
```

| What | State |
| --- | --- |
| Work | Brief 15 PR 1 product commits `673b10d`, `dd66ace` (client-only). |
| Also local | `20e4893` living-paper stamp. `67ab0c7` living-paper path rewrite. This docs commit on top. |
| Origin tip | `ae245b3` Stamp the 2026-08-27 handoff with leftover-cleanup commit hashes. |
| This file | On the branch tip after the docs commit. Confirm with `git log -1 --oneline`. |
| Production | Still `:8091` at `Z:\Dad\Coding\TripPlanner\pb\`. Copy dest unchanged. Do not restart/deploy. |

`master` is still `38f86e6`. No PR for this branch.

## Commits since Brief 14

```
dd66ace Harden CaptureIndex atomic writes and IPlatformServices stub home.  local
673b10d Add CaptureIndex and CaptureClock for Brief 15 PR 1.               local
20e4893 Stamp the 2026-08-27 handoff with the living-paper commit hash.   local
67ab0c7 Retarget living briefs 06b-18 onto Keel homes.                    local
ae245b3 Stamp the 2026-08-27 handoff with leftover-cleanup commit hashes. origin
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

This session: **Brief 15 PR 1** (CaptureIndex / CaptureClock / IPlatformServices stub). Not paper. Capture stays under `client/capture/` and `client/platform/`. No `features/capture`. No Network. No Multimedia. No QML. No Destinations tab.

Shipped:

- `client/capture/CaptureIndex.*` — `FileCaptureIndex` ledger at injected `<root>/index.json` via `JsonFileStore::writeBytes` (tmp-then-rename). Empty root does no I/O.
- `client/capture/CaptureClock.*` — `dayStampFrom` / `stamp`. K9 reads typed `DayIdentityRow::shipTimeOffsetMin` (no untyped extra bag). Present including `0` → `offsetSource = "day_field"`, confidence `0.4`; `nullopt` → `"unknown"`, confidence `0`, `shipOffsetMin = 0`.
- `client/platform/IPlatformServices.h` + `PlatformServices.cpp` — stub `deviceId()` returns one compile-time constant UUID. Never `device_local.json`. Never `QUuid::createUuid()` per launch.
- Tests: `client/tests/tst_capture_index.cpp` (54), `tst_capture_clock.cpp` (11). Fakes under `client/tests/fake/`.
- `JsonFileStore::writeBytes` for non-empty payloads (ledger key order + media). Empty refused.
- Review `_work/brief-15-pr1-review.md` — 0 bugs; 6 suggestions/nits all Status: fixed in `dd66ace`.

Halifax walk **18** in Brief 13 is the original pin; live manifest is **17** — do not “fix” that here. Living-paper Keel path rewrite for briefs 06b–18 is already done (`67ab0c7`). Unique homes unchanged. `product_lock` boolean is unique homes + root `add_subdirectory` only, not the Product-lock milestone in `docs/keel.md`. Ignore draft GitHub PRs 25–33.

## Tree (Keel)

Unique homes: `client/`, `host/`, `kit/`, `app/`. Features: `features/today`, `features/leave-by`. **No `features/group`.** **No Feature folders for briefs 15–18.** Old piles are gone (`pb/`, `data/`, `tests/`, `client/src/`).

| Path | Owns |
| --- | --- |
| `features/today` | TodayViewModel, ashore, TodayScreen, diary QML, CaptureBar, JournalGrain. URI `TripPlanner.Today`. Tests: `features/today/tests/`. |
| `features/leave-by` | LeaveByViewModel, engine, walk pack, GroupLine, LeaveByScreen. URI `TripPlanner.LeaveBy`. Tests: `features/leave-by/tests/`. |
| `client/` | JsonFileStore, fixtures, caches, SkinController, **`capture/`** (CaptureIndex, CaptureClock), **`platform/`** (IPlatformServices stub). URI `TripPlanner.Skin` (`client/qml/Theme.qml`). Tests: `client/tests/` (incl. `fake/`, capture tests). |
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

This session (Brief 15 PR 1; client-only; server `tools/verify.ps1` **not** re-run):

```
keel-check: ok (product_lock=True has_host=True features=2 feature_root=features/present)
PASS verify-ui  tests 42/42  coverage line 99.07 floor 99  branch n/a (MSVC reports no branch number)
```

Last full server gate remains the leftover-cleanup quote:

```
PASS  migrations 16/16  collections 35/35 ruled  assertions 2410/2410  coverage line 99.63 branch 95.36  clones 0
```

Earlier leftover-cleanup client quote was `verify-ui tests 40/40 line 99.14`; PR 1 added capture test binaries → **42/42**. Coverage floor walk skips `[\\/]tests[\\/]`. OpenCppCoverage `--excluded_sources` lists every owner `tests/` dir.

keel-check needs **pwsh** (PowerShell 7). Windows PowerShell 5.1 refuses `#requires -Version 7`. Wrapper if you re-run verify-ui: `_work/run-verify-ui.cmd`. PATH must include `C:\Program Files (x86)\Microsoft Visual Studio\Installer`. Never `foreach ($home in …)` in PS 5.1. Coverage walk must skip `_work` and `CMakeFiles`.

## Commands

```
pwsh -File tools/keel-check.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
cmd.exe /c D:\projects\tripplanner\_work\run-verify-ui.cmd
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\dev-build-test.ps1 -Target tst_capture_index -Run
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\dev-build-test.ps1 -Target tst_capture_clock -Run
```

Qt: `C:/Qt/6.11.1/msvc2022_64`.

## Next session

1. **Brief 15 PR 2** — CaptureController, two-button bar, overlay. Code under `client/capture/` plus `client/qml/CaptureScreen.qml`. **Still no Feature folder.** **Do not touch `Destinations.qml`.** Still no Network / Multimedia until a later PR that owns them.
2. **Not now:** Briefs 15–18 Feature folders (StubScreen / Destinations stay app). Live `:8091` folder rename. Do not mkdir `features/group`.
3. Layer 3 Plumb/Bugbot automation only if Kelby wants it. Paper checklist already in `docs/keel-layer3-review.md`. Not a keel-check.
4. Do not deploy. Do not push. Production dest stays `Z:\Dad\Coding\TripPlanner\pb\`.
5. **New tracked root file** still needs leftover-map `allow` or a home.

## Traps

- `git restore` / `checkout` of paths / `clean` / `reset --hard` are blocked (destructive-git hook). Rewrite files deliberately.
- Do not mkdir `features/group`. Do not mkdir Features for briefs 15–18. Capture is `client/capture/`, not a Feature.
- Only `TripPlannerNetwork` may list `Qt6::Network`. Feature/Client/kit/app Core must `tp_forbid_network`. Host `tst_artwork_channel` may link Network; verify-ui path is `host/tests/tst_artwork_channel.cpp`.
- Host → Client is legal. Client → Host is not. Client → Feature is not. Feature → Feature is not. Feature/Client/Host/kit tests must not link `TripPlannerCore` or `TripPlannerAttach` (app).
- Production copy scripts still target `Z:\Dad\Coding\TripPlanner\pb\`. Git source is `host/`.
- `tools/verify-ui.ps1` `$RepoRoot = Split-Path -Parent $PSScriptRoot`.
- Old `client/_work` build trees: gitignored; `.cursorignore` keeps Cursor off them. Coverage walk must skip `_work`.
- Layer 2 Feature folders need `CMakeLists.txt` + `verify.md` with headings in order: Sub-features, How to get to it (user POV), Gotchas.
- Feature test sources matching `secret_pattern` / `storage_pattern` fail CI. `TpWriteFile.h` exists because of that, not as a storage executor.
- `host/CMakeLists.txt` `add_subdirectory(tests)` is the Qt tests. Node tests already lived in `host/tests/`; do not glob `*.js` into CMake.
- K9 offset is typed `DayIdentityRow::shipTimeOffsetMin` only — no `extra` bag. K21 never writes `device_local.json`.
- Halifax walk brief pin 18 vs live manifest 17: do not “fix”.

## Progress files (gitignored `_work/`)

`_work/brief-15-pr1-review.md` — adversarial review (0 bugs; 6 nits fixed in `dd66ace`). Earlier notes: `_work/stale-paths-census.md`, `_work/paper-diff-review.md`, `_work/live-path-proof.md`, `_work/qt-test-owner-map.md`, `_work/layer2-leftover-spec.md`, `_work/paper-stale-paths.md`. Canonical maps: `docs/keel-refile-map.md`, `docs/keel-leftover-map.json`.
