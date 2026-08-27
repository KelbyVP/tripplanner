# Session handoff 2026-08-27 — Keel refile

Next session: finish leftover cleanup (uncommitted), confirm `verify-ui` on this tree, commit. Do not deploy. Do not push unless Kelby says so.

## Where you are

Repo `D:\projects\tripplanner`. Branch `brief-14/group-positions`.

| What | State |
| --- | --- |
| HEAD | `173bae5` Refile the tree onto Keel unique homes and two Features. **Not pushed.** |
| Working tree | Large uncommitted leftover-cleanup (git mv + CMake/QML/path rewrites + `kit/LeaveByTypes.h`). |
| Production | Still `:8091` at `Z:\Dad\Coding\TripPlanner\pb\`. Copy dest unchanged. Do not restart/deploy. |

Kelby: refile to Keel, then “clean up everything.” Context full; this session stops here.

## Tree now (Keel)

Unique homes at repo root: `client/`, `host/`, `kit/`, `app/`. Features: `features/today`, `features/leave-by`. **No `features/group`** (YOUR GROUP is a leave-by sub-feature).

| Path | Owns |
| --- | --- |
| `features/today` | TodayViewModel, ashore, TodayScreen, diary QML, CaptureBar, JournalGrain. QML URI `TripPlanner.Today`. |
| `features/leave-by` | LeaveByViewModel, engine, walk pack, GroupLine, LeaveByScreen. URI `TripPlanner.LeaveBy`. |
| `client/` | JsonFileStore, fixtures, caches, SkinController. URI `TripPlanner.Skin` (`Theme.qml`). |
| `host/` | PocketBase `pb_hooks`/`pb_migrations`, Qt channel C++, `DayTripRepository`, `host/tools/` (CLI), `host/tests/` (Node). |
| `kit/` | TimeDomain, SlackLadder, GroupFeed, SyncChip, SkinCatalogue, TripData, DayIdentity*, **LeaveByTypes.h** (untracked until commit), `kit/data/` packs, `kit/vendor/comfy-client.cjs`, `kit/tests/comfy_client.test.js`. |
| `app/` | main, SessionAttach, Fonts, shell QML, Android, `app/tests` (Qt), `app/tools/launch.ps1`. |
| `tools/` | **Only** `keel-check.ps1`, `keel-gate.json`, `verify.ps1`, `verify-ui.ps1`, `hook-require-model-tier.mjs`, `hook-block-destructive-git.mjs`. |

Configure: `cmake -S .` (not `-S client`). Launch: `app/tools/launch.ps1`. Client gate: `tools/verify-ui.ps1`. Server gate: `tools/verify.ps1` (dotsources `host/tools/pb-local.ps1`).

`product_lock` is `true`. Kernel `docs/keel.md`. Annex `docs/keel-tripplanner.md`. Map `docs/keel-refile-map.md`.

Rule 7 still named: Group is not its own Feature; production dest stays `Z:\Dad\Coding\TripPlanner\pb\`.

## What landed in `173bae5`

First refile: Feature folders, unique homes, `pb/` → `host/` (inner `pb_hooks` names kept), attach in `app/SessionAttach.cpp`, TodayScreen does not bind `LeaveBy.*` (AppFrame passes properties). `QT_QML_SKIP_CACHEGEN` existed then; **deleted in the uncommitted cleanup**.

Gates on that commit (and again after cleanup, see below):

```
keel-check: ok (product_lock=True has_host=True features=2)
PASS  migrations 16/16  collections 35/35 ruled  assertions 2376/2376  coverage line 99.65 branch 95.4  clones 0
PASS verify-ui  tests 34/34  coverage line 99.14 floor 99
```

Cleanup server gate (this tree, after Host CLI/tests/packs move):

```
PASS  migrations 16/16  collections 35/35 ruled  assertions 2377/2377  coverage line 99.63 branch 95.32  clones 0
```

(`+1` assertion is the leftover-cleanup test delta, not a product behavior change.)

## Uncommitted work (do this first)

All leftover cleanup is **unstaged/uncommitted**. Includes:

- Compile homes: ViewModels in Feature CMake + Feature QML modules; Client compiles caches/Skin; Host compiles `DayTripRepository`; app Core is Fonts + shell only.
- `data/` → `kit/data/`. Host CLI → `host/tools/`. Node tests → `host/tests/` except kit comfy test.
- Repo-root walkers: `host/tests/support/repo-root.js`, `host/tools/lib/repo-root.mjs` (walk up until `CMakeLists.txt` **and** `docs/keel.md`).
- **BLUE after the cleanup agent:** Client was still including Feature (`LeaveByCache.h` → `LeaveByEngine.h`). Types + `kEngineVersion` extracted to `kit/LeaveByTypes.h`. Client no longer lists `features/leave-by` in CMake. `tst_leave_by_engine` pins the constant on `kit/LeaveByTypes.h` and requires the engine header to include that file. `ctest -R tst_leave_by_` **5/5** on `_work/build-tests` after that extract.

Untracked also: `.cursorignore` (unrelated; do not fold into the Keel commit unless Kelby wants it).

### verify-ui after LeaveByTypes

Finished green (started after `LeaveByTypes.h`):

```
PASS verify-ui  tests 34/34  coverage line 99.14 floor 99  branch n/a (MSVC reports no branch number)
```

NativeStyle “Cannot open input file Default*.qml” warnings on configure are ambient Qt 6.11; they did not fail the gate.

Next session may commit. Re-run only if the tree moved again. Wrapper: `_work/run-verify-ui.cmd`. Never `foreach ($home in …)` in PS 5.1 (`$HOME` is read-only). Coverage walk must skip `_work` and `CMakeFiles`.

## Commands

```
pwsh -File tools/keel-check.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
cmd.exe /c D:\projects\tripplanner\_work\run-verify-ui.cmd
```

Qt: `C:/Qt/6.11.1/msvc2022_64`. PATH must include `C:\Program Files (x86)\Microsoft Visual Studio\Installer` before cmake/ctest.

## Next session job list

1. `git add` the cleanup (not `_work/`, not secrets, not `pb_data`, not `pocketbase.exe`, not `.cursorignore` unless asked). Commit. Suggested subject: leftover cleanup onto owner CMake / `host/tools` / `host/tests` / `kit/data` / `LeaveByTypes`. Include this handoff file.
3. Do not push. Do not deploy.
4. Optional later (not blocking): CLAUDE.md still has historical `client/src/` paths in wave tables; live commands were updated to `cmake -S .`, `app/tools/launch.ps1`, `tools/verify-ui.ps1`. Import DAG is still not a Layer 2 check.

## Traps

- `git restore` / `checkout` of paths / `clean` / `reset --hard` are blocked (destructive-git hook). Rewrite files deliberately.
- Layer 2 Feature folders need `CMakeLists.txt` + `verify.md` with headings in order: Sub-features, How to get to it (user POV), Gotchas. Do not mkdir `features/group`.
- Only `TripPlannerNetwork` may list `Qt6::Network`. Feature/Client/kit/app Core must `tp_forbid_network`.
- Host → Client is legal. Client → Host is not (`DayTripRepository` is Host because it includes `AssetChannel`). Client → Feature is not (`LeaveByTypes.h` is the break).
- Production copy scripts still target `Z:\Dad\Coding\TripPlanner\pb\`. Git source is `host/`.
- `tools/verify-ui.ps1` `$RepoRoot = Split-Path -Parent $PSScriptRoot` (script now lives in repo `tools/`).
- Old `client/_work` build trees fail coverage if the never-loaded walk does not skip `_work`.

## Progress files (gitignored `_work/`)

`_work/keel-cleanup-progress.md` — leftover cleanup log. `_work/keel-refile-map.md` is a copy; canonical map is `docs/keel-refile-map.md`.
