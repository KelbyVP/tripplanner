# TripPlanner annex

Product facts. The kernel is `docs/keel.md`. Machine knobs are `tools/keel-gate.json`.

## Authority

`docs/product-spec.md` wins on product. `docs/app-spec.md` wins on client UI. `docs/access-control-contract.md` wins on who may read or write a row. `docs/tdd-01-architecture.md` wins on waves and invariants, including I3. Design briefs 03 through 18 win on the screen or pipeline they name. `docs/HANDOFF.md` and dated session handoffs are session state, not architecture.

## Extra principles

TripPlanner adds these. They do not fork the seven rules. They do not fail Layer 2 unless a named check exists.

- Offline first. The Qt client does its job from fixtures and last-good caches. Syncing the trip from PocketBase into the client is a defect.
- The artwork and caption channel is the only network in the Qt client. `TripPlannerCore` and `TripPlannerDomain` do not link `Qt6::Network`. A literal `:8091`, `100.102.12.105`, or `PocketBase` in that channel is also illegal.
- I3. One engine, N descriptors. Artwork, caption, and walk enqueue share `host/pb_hooks/pipeline/`. A new subject is a catalog row. A new asset type is a descriptor.
- Apps must not grow one-off Ollama or Grok clients. Shared `complete(prompt)` text lives in `D:\Projects\kvp-shared` when that library exists. It is not in this tree.
- Layout. Rule 7 map: `docs/keel-refile-map.md`. Leftover mapping: `docs/keel-leftover-map.json`. Homes are `features/`, `client/`, `host/`, `kit/`, `app/`.
- Host credentials stay on Host. `host/firebase-service-account.json` and live admin passwords do not belong in Feature sources.

## Gate

Path: `.github/workflows/ci.yml`. One job. It runs `tools/keel-check.ps1`, then `tools/verify.ps1` (server), then `tools/verify-ui.ps1` (client). Features do not register jobs. Qt 6.11.1 and PocketBase 0.39.5 are product facts, not Keel nouns.

`verify-ui.ps1` is Windows PowerShell 5.1. A pwsh parent can break `Get-FileHash` unless the script pins `PSModulePath`. The CI client step uses `powershell`, not `pwsh`.

## App wiring

Wiring files. Adding a Feature may add at most one ordered composition line in each. That is composition, not a product switch. A new `if` on product behavior in Client, Host, or kit is a product switch.

- `app/main.cpp` — one `setCreateAttach(&ArtworkSession::attachTo)` on that Feature's ViewModel. Today and Leave-by each have that line. QML singletons: `Today` (`TripPlanner.Today`), `LeaveBy` (`TripPlanner.LeaveBy`), `Skin` (`TripPlanner.Skin`). Launch is `app/tools/launch.ps1`.
- `app/SessionAttach.cpp` — one `ArtworkSession::attachTo(<FeatureViewModel> *)` overload. Today creates the session and points Leave-by at its repository. Leave-by records itself and re-points if the session already exists. Host `ArtworkSession.cpp` does not include ViewModel headers.
- `app/qml/AppFrame.qml` — one composition site per Feature. Today is the tab page (`TodayScreen`). Leave-by is a stack `Loader` (`LeaveByScreen`), not a tab. AppFrame passes `hasLeaveBy`, `leaveByLabel`, and `leaveBy` into `TodayScreen`. `TodayScreen.qml` does not import `TripPlanner.LeaveBy`. Destinations and StubScreen stay app.
- `app/CMakeLists.txt` — one Feature target on `TripPlannerCore` `target_link_libraries` and one Feature URI on the shell QML module `DEPENDENCIES`. Today is `TripPlannerToday` / `TripPlanner.Today`. Leave-by is `TripPlannerLeaveBy` / `TripPlanner.LeaveBy`. `TripPlannerApp` plugin links follow those names.

App CMake owns the executable and the shell `TripPlanner` QML module.

## Host

This product has a Host. The other machine is PocketBase on SERVER-2019, Tailscale `100.102.12.105:8091`. Host owns migrations, hook rules, pipeline enqueue, the Qt artwork/caption/walk/checkin channel, `DayTripRepository`, Host CLI under `host/tools/`, and Node tests under `host/tests/`. Client still executes local caches (`JsonFileStore`, artwork and walk manifests).

Dad2023 also runs Ollama and ComfyUI for asset workers. Those workers are Host, not Features. They are Node. They are not the Qt app.

Production copy destination remains `Z:\Dad\Coding\TripPlanner\pb\` this session.

## Verify

Headings in `keel-gate.json` `verify_headings` are required on every Feature `verify.md` and on `client/verify.md` / `host/verify.md`. `tools/verify.ps1` and `tools/verify-ui.ps1` are the product gates. They stay in CI. They are not Feature recipe files. Composition, product-switch, writer-origin, and recipe-quality review is `docs/keel-layer3-review.md`. It is not in the gate.

## Feature list

| Feature | Folder | Owns | Roles |
| --- | --- | --- | --- |
| Today | `features/today` | Day identity chrome, occasion diary, ashore window, TodayViewModel, TodayScreen | n/a |
| Leave-by | `features/leave-by` | Pin, walk minutes, LeaveByEngine, Leave-by screen, GroupLine composer (YOUR GROUP is a sub-feature; no own screen) | n/a |

Not Features: `FixtureRepository` and `JsonFileStore` (Client), PocketBase and the artwork/caption/walk/checkin channel (Host), curated packs and TimeDomain / SlackLadder / GroupFeed / SkinCatalogue / SyncChip (kit), `main.cpp` and QML shell singletons (app wiring), caption and walk providers (Host workers), vendored `comfy-client` (kit, sourced from kvp-shared).

Named exceptions (Rule 7): Group is a leave-by sub-feature, not `features/group`; production destination `Z:\Dad\Coding\TripPlanner\pb\` is unchanged this session. No `features/group`.
