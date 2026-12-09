# TripPlanner

Offline-first Windows and Android trip companion (`1.0.0`, `TP_VERSION_CODE = 10000`), built with C++20, Qt `6.11.1` / QML, and a PocketBase `0.39.5` backend.

## Current Baseline (December 2026)

| Component | Baseline |
|---|---|
| Branch & Version | `1.0.0` (`TP_VERSION_CODE = 10000` in `CMakeLists.txt`) |
| Client Toolchain | Qt `6.11.1` (`msvc2022_64` & `android_arm64_v8a`, API 33-35), C++20, ONNX Runtime `1.21.0` |
| Backend Runtime | PocketBase `0.39.5`, **25 migrations** (`001_access_spine.js`-`025_sync_rev_and_rules.js`), 51 collections |
| Specifications | **26 design briefs** (`03`-`27` plus `06b`) alongside product, UI, ACL, TDD, and Keel specs |
| Ship Roadmap | All 6 v1.0 engineering phases complete — tracked in [`docs/HANDOFF.md`](docs/HANDOFF.md) and [`docs/tasks-board.md`](docs/tasks-board.md) |

Measure live git and GitHub state directly rather than hardcoding volatile counts:

```bash
git rev-list --count origin/master..HEAD
gh pr list --state open
git merge-base --is-ancestor <ref> origin/master
```

## Keel Repository Layout

| Path | Role |
|---|---|
| [`kit/`](kit/) | Pure shared C++ kernel (`TimeDomain`, `SlackLadder`, `GroupFeed`, `SemanticPalette`, `SkinCatalogue`, `DestinationCatalogue`), vendored `kvp-shared` libraries, and curated JSON packs (`kit/data/*/packs/`) |
| [`client/`](client/) | Local device stores, `SkinController`, capture/faces/screening/speech, sync queue, and destination ViewModels & QML (`Ports`, `Plan`, `Pack`, `Prepare`, `Money`, `InTown`, `Memories`, `Screening`) |
| [`features/`](features/) | **5 feature directories** (`leave-by`, `onboarding`, `today`, `travel`, `update`), each with `CMakeLists.txt` and `verify.md` |
| [`host/`](host/) | PocketBase `0.39.5` (`pb_migrations/` `001`-`025`, `pb_hooks/`), Qt network/asset/sync/Drive/travel/update channels (`TripPlannerHost`, `TripPlannerNetwork`), Host CLI (`host/tools/`), and Node test suites (`host/tests/`) |
| [`app/`](app/) | Composition root (`main.cpp`, `AppServices.cpp`, `SessionAttach.cpp`), QML shell (`AppFrame.qml`), bundled fonts/icons/ONNX models, Android packaging, and `app/tools/launch.ps1` |
| [`tools/`](tools/) | Verification gates (`keel-check.ps1`, `verify.ps1`, `verify-ui.ps1`, `local-gate.ps1`, `local-gate.mjs`) |
| [`docs/`](docs/) | Authoritative specifications, access-control contract, design briefs `03`-`27`, and v1.0 release board |

## Verification Gates

```bash
# Cross-platform pure-Node live PocketBase 0.39.5 server gate (Linux / macOS / Windows)
npm run verify:server

# PowerShell 7 Keel + server + Windows Qt/QML client gates
pwsh -NoProfile -File ./tools/keel-check.ps1
pwsh -NoProfile -File ./tools/verify.ps1
pwsh -NoProfile -File ./tools/verify-ui.ps1
```

## Production (`SERVER-2019`)

| Item | Value |
|---|---|
| Path | `Z:\Dad\Coding\TripPlanner\pb\` |
| Port | **8091** (8090 is Health Tracker — never touch) |
| Bind | Tailscale (`100.102.12.105:8091`) |
| Push Copy | Lock-screen notification copy is always `"Something needs your attention"` |

## Authoritative Specs

- [`docs/product-spec.md`](docs/product-spec.md) — Product requirements and domain rules
- [`docs/app-spec.md`](docs/app-spec.md) — Client UI, skins, breakpoints, and screen contracts
- [`docs/access-control-contract.md`](docs/access-control-contract.md) — Scope isolation and collection templates (`T1`-`T8R`)
- [`docs/tdd-01-architecture.md`](docs/tdd-01-architecture.md) — Architectural invariants and system seams
- [`docs/HANDOFF.md`](docs/HANDOFF.md) — Operational rules, PR contract, and v1.0 milestone handoff
- [`docs/tasks-board.md`](docs/tasks-board.md) — Master 6-phase v1.0 shipping board
