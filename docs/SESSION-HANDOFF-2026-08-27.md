# Session handoff 2026-08-27 — Keel on origin

Give the next session this file. Do not deploy. Do not open a PR unless Kelby says so. Branch is already pushed.

## Where you are

Repo `D:\projects\tripplanner`. Branch `brief-14/group-positions`, **in sync with origin**.

| What | State |
| --- | --- |
| HEAD | `66d096a` Track `.cursorignore` so clones skip build trees. **Pushed.** |
| Working tree | Clean. |
| Production | Still `:8091` at `Z:\Dad\Coding\TripPlanner\pb\`. Copy dest unchanged. Do not restart/deploy. |

`master` is still `38f86e6`. No PR for this branch.

## Commits on origin since Brief 14

```
66d096a Track .cursorignore so clones skip build trees.
c8b1f74 Make Import DAG a Layer 2 check and fix CLAUDE.md live homes.
642f61f Finish leftover Keel cleanup onto owner CMake and Host homes.
173bae5 Refile the tree onto Keel unique homes and two Features.
27d12ef docs: record Brief 14 as built and re-baseline production to depth 5
```

This session (after the leftover-cleanup commit): Import DAG Layer 2, CLAUDE.md live homes, `.cursorignore` tracked, then push of the three Keel commits plus `.cursorignore`.

## Tree (Keel)

Unique homes: `client/`, `host/`, `kit/`, `app/`. Features: `features/today`, `features/leave-by`. **No `features/group`.** Old piles are gone (`pb/`, `data/`, `tests/`, `client/src/`).

| Path | Owns |
| --- | --- |
| `features/today` | TodayViewModel, ashore, TodayScreen, diary QML, CaptureBar, JournalGrain. URI `TripPlanner.Today`. |
| `features/leave-by` | LeaveByViewModel, engine, walk pack, GroupLine, LeaveByScreen. URI `TripPlanner.LeaveBy`. |
| `client/` | JsonFileStore, fixtures, caches, SkinController. URI `TripPlanner.Skin` (`client/qml/Theme.qml`). |
| `host/` | PocketBase (`pb_hooks` / `pb_migrations` names kept), Qt channel, `DayTripRepository`, `host/tools/`, `host/tests/`. |
| `kit/` | TimeDomain, SlackLadder, GroupFeed, SyncChip, SkinCatalogue, TripData, DayIdentity*, `LeaveByTypes.h`, `kit/data/` packs, `kit/vendor/comfy-client.cjs`. |
| `app/` | main, SessionAttach, Fonts, shell QML, Android, **all Qt tests** (`app/tests`), `app/tools/launch.ps1`. |
| `tools/` | Only `keel-check.ps1`, `keel-gate.json`, `verify.ps1`, `verify-ui.ps1`, `hook-require-model-tier.mjs`, `hook-block-destructive-git.mjs`. |

Configure: `cmake -S .` (not `-S client`). Launch: `app/tools/launch.ps1`. Client gate: `tools/verify-ui.ps1`. Server gate: `tools/verify.ps1` (dotsources `host/tools/pb-local.ps1`).

`product_lock` is `true`. That boolean is **only** unique homes + root `add_subdirectory`. It is not the full Product-lock milestone in `docs/keel.md`.

Kernel `docs/keel.md`. Annex `docs/keel-tripplanner.md`. Map `docs/keel-refile-map.md`.

Rule 7 named exceptions (still in force): Group is a leave-by sub-feature; production dest stays `Z:\Dad\Coding\TripPlanner\pb\`.

## Import DAG (Layer 2, on)

`tools/keel-check.ps1` fails illegal home edges:

- quoted `#include` resolving to another home
- QML `import` of a product URI
- live `target_link_libraries` / QML `DEPENDENCIES`

Allowed: app → Feature/Client/Host/kit; Feature → Client/Host/kit; Client → kit; Host → Client/kit. Feature → Feature and Client → Feature/Host are illegal. `kit/LeaveByTypes.h` is the Client/Feature break. Tests: `host/tests/tools/keel_dag.test.js`.

Legal on this tree: Today includes Host (`AssetChannel`). Host includes Client caches.

## Gates (quoted from the runs)

After leftover cleanup (`642f61f`):

```
keel-check: ok (product_lock=True has_host=True features=2)
PASS  migrations 16/16  collections 35/35 ruled  assertions 2377/2377  coverage line 99.63 branch 95.32  clones 0
PASS verify-ui  tests 34/34  coverage line 99.14 floor 99
```

After Import DAG (`c8b1f74`):

```
keel-check: ok (product_lock=True has_host=True features=2 feature_root=features/present)
PASS  migrations 16/16  collections 35/35 ruled  assertions 2383/2383  coverage line 99.63 branch 95.35  clones 0
```

(`+6` is the DAG suite.) verify-ui was **not** re-run after `c8b1f74`; no Qt/QML change. Wrapper if you re-run: `_work/run-verify-ui.cmd`. PATH must include `C:\Program Files (x86)\Microsoft Visual Studio\Installer`. Never `foreach ($home in …)` in PS 5.1. Coverage walk must skip `_work` and `CMakeFiles`.

## Commands

```
pwsh -File tools/keel-check.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
cmd.exe /c D:\projects\tripplanner\_work\run-verify-ui.cmd
```

Qt: `C:/Qt/6.11.1/msvc2022_64`.

## Next session (optional remnants)

Nothing is blocking. Tree follows Keel; these are leftovers, not unfinished refile.

1. **Qt tests live in `app/tests/`** as a handwritten `tp_add_cpp_test(...)` list. Keel wants tests with their owner (`features/today`, `features/leave-by`, `client/`, `host/`, `kit/`). Host Node tests are already in `host/tests/`. Named in the refile map as “per-class test inventory split.”
2. **Empty dirs:** `client/qml/components/`, `client/qml/screens/`, `client/qml/theme/` (Theme is `client/qml/Theme.qml`).
3. **Layer 2 still does not assert:** leftover-file mapping manifest; that root CMake globs Feature folders (it already does: `CMakeLists.txt` `file(GLOB … features/*/CMakeLists.txt)`); `secret_pattern` / `storage_pattern` (omitted from `keel-gate.json`, so those Feature scans never run). Composition-line / product-switch / writer-origin stay Layer 3.
4. **Paper:** `docs/HANDOFF.md` still says `client/src/`. Design briefs 06–18 do too. `CLAUDE.md` live commands and wave 7/8/10 paths were updated; the long server-architecture narrative still says `pb/` in places, with a pointer that git source is `host/`.
5. **Not now:** Briefs 15–18 Feature folders (StubScreen / Destinations stay app). Live `:8091` folder rename.

## Traps

- `git restore` / `checkout` of paths / `clean` / `reset --hard` are blocked (destructive-git hook). Rewrite files deliberately.
- Do not mkdir `features/group`. Do not mkdir Features for briefs 15–18.
- Only `TripPlannerNetwork` may list `Qt6::Network`. Feature/Client/kit/app Core must `tp_forbid_network`.
- Host → Client is legal. Client → Host is not. Client → Feature is not.
- Production copy scripts still target `Z:\Dad\Coding\TripPlanner\pb\`. Git source is `host/`.
- `tools/verify-ui.ps1` `$RepoRoot = Split-Path -Parent $PSScriptRoot`.
- Old `client/_work` build trees: gitignored; `.cursorignore` keeps Cursor off them. Coverage walk must skip `_work`.
- Layer 2 Feature folders need `CMakeLists.txt` + `verify.md` with headings in order: Sub-features, How to get to it (user POV), Gotchas.

## Progress files (gitignored `_work/`)

`_work/keel-cleanup-progress.md` — leftover cleanup log. Canonical map is `docs/keel-refile-map.md`.
