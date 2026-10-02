# Layer 3 review

Human or Bugbot checklist. Not a scanner. Not invoked from `tools/keel-check.ps1`, `tools/keel-gate.json`, `.github/workflows/ci.yml`, `tools/verify.ps1`, or `tools/verify-ui.ps1`. Layer 2 still checks headings, the Import DAG, leftover mapping, and Feature `secret_pattern` / `storage_pattern` only.

Wiring files and the one-line-per-Feature rule live in `docs/keel-tripplanner.md` App wiring. Named exceptions live there too (Rule 7).

## Composition inventory

Count one ordered composition line per Feature in each wiring file. Extra `if` on product behavior here is still composition if it stays in app wiring; the same `if` in Client, Host, or kit is a product switch.

| File | Today | Leave-by |
| --- | --- | --- |
| `app/main.cpp` | `TodayViewModel::setCreateAttach(&ArtworkSession::attachTo)` | `LeaveByViewModel::setCreateAttach(&ArtworkSession::attachTo)` |
| `app/SessionAttach.cpp` | `ArtworkSession::attachTo(TodayViewModel *)` | `ArtworkSession::attachTo(LeaveByViewModel *)` |
| `app/qml/AppFrame.qml` | tab page `TodayScreen` | stack `Loader` `LeaveByScreen`; props `hasLeaveBy`, `leaveByLabel`, `leaveBy` on `TodayScreen` |
| `app/CMakeLists.txt` | `TripPlannerToday` link + `TripPlanner.Today` DEPENDENCIES | `TripPlannerLeaveBy` link + `TripPlanner.LeaveBy` DEPENDENCIES |

`TodayScreen.qml` must not import `TripPlanner.LeaveBy`. Host `ArtworkSession.cpp` must not include ViewModel headers.

## Product switches

Shared homes: `client/`, `kit/`, `host/` (C++ and QML). App wiring may route; those three may not grow a Feature-named `if`.

Review greps (eyes, not a gate):

- Feature tokens in shared homes: `TodayViewModel`, `LeaveByViewModel`, `TripPlannerToday`, `TripPlannerLeaveBy`, `features/today`, `features/leave-by`
- `if` / `else if` beside those tokens in `client/`, `kit/`, `host/`
- QML `import TripPlanner.Today` or `import TripPlanner.LeaveBy` outside `features/` and `app/`

`AppFrame.qml` `page === "today"` and the leave-by stack Loader are app composition. `Destinations.qml` / `StubScreen.qml` stay app. Do not mkdir Feature folders for briefs 15–18.

## Writer origin

Each durable device value has one Client executor and one originating Feature or Host command. Features do not name `JsonFileStore` / `QSaveFile` / `QSettings` (Layer 2 `storage_pattern`). A Feature may hold a Client cache by value when the root is injected, an empty root does no I/O, and every byte goes through `JsonFileStore`.

| Durable key | Client executor | Origin |
| --- | --- | --- |
| `days/last-good.json` | `DayIdentityCache` → `JsonFileStore` | Host `dayIdentityCacheWrite` (`DayIdentityDescriptor`) |
| `leaveby/yyyy-MM-dd.json` | `LeaveByCache` → `JsonFileStore` | Leave-by `LeaveByViewModel` |
| `leaveby/yyyy-MM-dd.alarms.json` | `LeaveByNotifier` → `JsonFileStore` | Leave-by `LeaveByViewModel` (`m_notifier.sync`) |
| `artwork/` files, manifest, pending | `ArtworkCache` | Host `ArtworkEnsure` / `AssetChannel` |
| QSettings `skin/id` | `SkinController` | Client `setSkin` / `cycle` (Ctrl+T); look-lock skips persist |
| `skin/category-map.json` | `SkinCategoryMap` → `JsonFileStore` | Client `Settings` screen (the settings control writes through SkinCategoryMap); device-local, does not sync |
| `logs/artwork-pipeline.log` | Host `ArtworkPipelineLog` | Host session sets the path; Today writes `today-hero` lines |

A new durable key needs a row here. Host publication is Host, not a Feature write.

## Unnamed exceptions

Named (annex + `docs/keel-refile-map.md`): Group / YOUR GROUP is a leave-by sub-feature, not `features/group`; production copy dest stays `Z:\Dad\Coding\TripPlanner\pb\`; git source is `host/`.

A new layout deviation belongs in the annex (and the refile map if it is leftover layout). A PR comment is not an exception. Unnamed exceptions do not fail the build.
