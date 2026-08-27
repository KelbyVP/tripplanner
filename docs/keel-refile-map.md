# TripPlanner Keel refile map

Rule 7 named change. Leftover `client/` / `pb/` / `tools/` / `tests/` / `data/` are not Keel homes. This map is the exception that ends leftover layout for the Qt half and for Host C++. PocketBase JS (`pb/`) is retargeted in the same change: `pb/` becomes `host/` (inner `pb_hooks`, `pb_migrations`, `pb_data` names stay).

## Features

| Folder | Owns | Not a Feature |
| --- | --- | --- |
| `features/today` | Today screen, diary QML, TodayViewModel, AshoreWindow | — |
| `features/leave-by` | Leave-by screen, engine, walk pack, GroupLine composer, group rows on that screen | — |

Group is a **sub-feature of leave-by**, not `features/group`. It has no screen of its own. A third Feature folder would be hollow. GroupFeed / GroupLineRow / `ladderOf` go to **kit** so Client and Host do not include a Feature header.

Do not mkdir Features for briefs 15–18. StubScreen + Destinations stay **app**.

## Unique homes

| Home | Owns |
| --- | --- |
| `kit/` | TimeDomain, TripData.h, GroupFeed+GroupLineRow (`GroupFeed.h`), `ladderOf` (`SlackLadder.h`/`.cpp` extracted from LeaveByEngine), SyncChip, SkinCatalogue |
| `client/` | JsonFileStore, ITripRepository, FixtureRepository, FixtureTrip, TripDataParser, HeroResolve, DayTripRepository, DayIdentityCache, ArtworkCache, LeaveByCache, LeaveByNotifier, SkinController |
| `host/` | C++ channel (AssetChannel, descriptors, ArtworkSession without ViewModel includes, QNetwork transport, BlockedQmlNetwork, OccasionMapper, DayIdentityProject, ArtworkEnsure, AssetReplyRouter, PipelineLog) AND PocketBase (`pb_hooks`, `pb_migrations`, `pocketbase.exe`, secrets, `pb_data`). Host CLI stays at repo `tools/` this session. |
| `app/` | main.cpp, FaceProbe, Fonts, QML shell (main, AppFrame, Destinations, StubScreen, Theme.qml, JillBottomNav, CaptureBar, JournalGrain, NavIcon), Android, icons, DeployQtRuntime, launch scripts, the Qt executable and the one `qt_add_qml_module` URI `TripPlanner` |

Stay at repo `tools/`: keel-check, keel-gate.json, verify.ps1, Host CLI, and `verify-ui.ps1` (move from `client/tools/verify-ui.ps1`). Update `.github/workflows/ci.yml` Client step to `./tools/verify-ui.ps1`.

Node tests: keep `tests/` at repo root. Update `pb/` strings to `host/`. Per-owner test CMake is not this change.

`data/` curated packs stay at `data/` this session.

## Illegal-edge fixes (must land with the moves)

1. Extract `GroupFeed` + `GroupLineRow` to `kit/GroupFeed.h`. ITripRepository and AssetChannel include kit only.
2. Extract `ladderOf` + `kCalmFromMin` to `kit/SlackLadder`. GroupLine.cpp and LeaveByEngine include kit. LeaveByEngine can wrap/re-export or call kit.
3. `ArtworkSession.cpp` must not include ViewModel headers. Keep `attachTo` declarations that take ViewModel pointers in a new `app/SessionAttach.cpp` (or move the two `attachTo` bodies + `g_session`/`g_leaveBy` into app). Host session keeps transport, channels, `tripRepository()`, `configureFromEnvironment()`.
4. `TodayScreen.qml` must not bind `LeaveBy.*`. AppFrame passes `hasLeaveBy`, `leaveByLabel`, `leaveBy` as properties on TodayScreen (app composition). Click still `leaveByRequested()`.

## CMake

Root `CMakeLists.txt`: `project(TripPlanner)`, C++20, `find_package(Qt6 6.11 REQUIRED COMPONENTS Core Gui Qml Quick Network Test QuickTest)`, `qt_standard_project_setup`, then live lines:

```
add_subdirectory(kit)
add_subdirectory(client)
add_subdirectory(host)
add_subdirectory(app)
```

Glob `features/*` that contain CMakeLists.txt and `add_subdirectory` each.

`product_lock`: true after unique homes exist and those four `add_subdirectory` lines are live.

Host CMake: C++ `TripPlannerHost` / `TripPlannerNetwork` (Network link lives here ONLY). PocketBase JS is not compiled. CMakeLists must be non-empty.

Configure becomes `cmake -S .` not `cmake -S client`. Update `verify-ui.ps1` and `launch.ps1`. `tst_android_cmake.cpp` / `tst_link_boundary.cpp` must read the CMakeLists that now own ANDROID and Network FATAL_ERROR (app and host).

Keep Network FATAL_ERROR: kit+client+today+leave-by+app(except Host link) must not link Qt6::Network. Host network lib may.

## verify.md headings (exact, in order)

`## Sub-features` then `## How to get to it (user POV)` then `## Gotchas` on: `features/today/verify.md`, `features/leave-by/verify.md`, `client/verify.md`, `host/verify.md`.

## Production

Do not deploy. Ops scripts that copy to `Z:\Dad\Coding\TripPlanner\pb\` keep that **destination**. Git source becomes `host/`.

## Out of this change

Import DAG as a Layer 2 check. Per-class test inventory split. Host CLI move into `host/tools/`. `data/` → `kit/data/`. Briefs 15–18 Feature folders. Live `:8091` folder rename.
