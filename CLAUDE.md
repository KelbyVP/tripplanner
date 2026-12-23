# CLAUDE.md

Guidance and working agreements for engineers and coding agents in `KelbyVP/tripplanner`.

## 1. Repository & Product Baseline (December 2026)

TripPlanner ("Are We There Yet", `1.0.2`, `TP_VERSION_CODE = 10002`) is an offline-first multi-trip planning, live transit/leave-by, and memory-capture application for **Windows and Android** (no iOS), backed by **PocketBase `0.39.5`**. All engineering phases and full product modules are complete and documented in [`docs/tasks-board.md`](docs/tasks-board.md), [`docs/HANDOFF.md`](docs/HANDOFF.md), and [`docs/LOCKED_DECISIONS.md`](docs/LOCKED_DECISIONS.md).

### Keel Homes

- **`kit/`** — Shared C++20 value types (`TimeDomain`, `SlackLadder`, `GroupFeed`, `SemanticPalette`, `SkinCatalogue`, `DestinationCatalogue`), vendored `kvp-shared` libraries (`core-kernel`, `store`, `auth`, `sync`, `comfy-client`), and curated JSON packs (`kit/data/*/packs/`).
- **`client/`** — Local persistence, `SkinController`, capture/faces/screening/speech, sync queue, and destination ViewModels/QML (`Ports`, `Plan`, `Pack`, `Prepare`, `Money`, `InTown`, `Memories`, `Screening`). Must never link `Qt6::Network` (`tp_forbid_network`).
- **`features/`** — Five feature modules (`leave-by`, `onboarding`, `today`, `travel`, `update`), each carrying a `CMakeLists.txt` and `verify.md`.
- **`host/`** — PocketBase `0.39.5` (`pb_migrations/` `001` through `026_tripplanner_security_hardening.js` defining 51 ruled collections; `pb_hooks/`), Qt network/asset/sync/Drive/travel/update/model-fetch channels (`TripPlannerHost`, `TripPlannerNetwork`), Host CLI (`host/tools/`), and the Node server test suite (`host/tests/`).
- **`app/`** — Composition root (`main.cpp`, `AppServices.cpp`, `SessionAttach.cpp`), QML shell (`AppFrame.qml`), fonts/icons/ONNX models, Windows Inno Setup installer (`app/installer/TripPlannerSetup.iss`), and Android/Windows release packaging (`app/android/`, `app/tools/`).

Measure git/PR state directly without hardcoding commit counts in docs:

```bash
git rev-list --count origin/master..HEAD
gh pr list --state open
git merge-base --is-ancestor <ref> origin/master
```

## 2. Working Agreements

### Orchestration & Subagent Delegation
- Delegate independent multi-file workstreams to parallel subagents on disjoint directory boundaries; serialize shared build (`CMakeLists.txt`) and migration files.
- Keep context clean: pass exact `file:line` findings and explicit exit criteria to subagents.
- Never run destructive working-tree commands (`git reset --hard`, `git checkout --`, `git restore`, `git clean`); `tools/hook-block-destructive-git.mjs` enforces this.

### Test-Driven Development & Honest Coverage Gates
- Every behavior change or bug fix starts with a failing test that reproduces the defect or specifies the contract, followed by the minimal production fix.
- **Server Gate** (`tools/verify.ps1` / `npm run verify:server`): Runs `seed-escape-deadlines --dry-run`, all `sync-*.mjs` pack-twin checks, `jscpd` zero-clone check on `host/pb_hooks` and `host/tools`, all discovered `host/tests/**/*.test.js` + `kit/tests/comfy_client.test.js` against a live local PocketBase `0.39.5` instance (`99%` line / `94%` deterministic branch coverage via `host/tools/coverage-branches.mjs`), and live `/api/collections` non-empty API rule checks.
- **Client Gate** (`tools/verify-ui.ps1`): Runs `ui-static.ps1`, `ui-content.ps1`, `word_budget_check.py` (40 words/screen ceiling per `docs/app-spec.md` §2.8), Release + `all_qmllint` build (with `qmlcachegen` enabled), Debug CTest suite, width-class matrix, text-scale check, and C++ line coverage (`90%` floor with `OrtSession.cpp` measured via `tst_ort_session`, while `AppServices.cpp` is excluded as the `main()` composition body in `tools/coverage.ps1`).
- Run `verify.ps1` and `verify-ui.ps1` sequentially on Windows, never concurrently against the same `_work/` directory.

## 3. Production Deployment (`SERVER-2019`)

- **Location & Ports**: `Z:\Dad\Coding\TripPlanner\pb\`, bound to Tailscale `100.102.12.105:8091` and exposed publicly at `https://tripplanner-pb.rock-my-retirement.com` via Cloudflare Tunnel (`host/tools/configure-cloudflare-tunnel.ps1`, which blocks `^/_/` with `http_status:403`). Port **8090** is Health Tracker — never stop, bind, or probe port `8090` as a rehearsal target.
- **Serve Guard**: `host/tools/serve-guard.mjs` and `pb-serve-guard.ps1` refuse to start PocketBase whenever any migration file on disk is unapplied in `_migrations`. `register-and-start.ps1`, `start-pocketbase.ps1`, `pb-serve-guard.ps1`, and `serve-guard.mjs` travel together to `Z:\Dad\Coding\TripPlanner\pb\`.

**Migrations apply before hooks ever boot.** Take a native PocketBase backup first, **stop the service**, deploy `pb_migrations/` and `pb_hooks/` (via `ops-occasions-artwork.ps1`), apply pending migrations offline with `node host/tools/migrate-up.mjs --data Z:\Dad\Coding\TripPlanner\pb\pb_data`, and only then restart via `host/tools/register-and-start.ps1 -Restart` followed by `host/tools/verify-prod.ps1`.

## 4. Authoritative References

| Document | Scope |
|---|---|
| [`docs/product-spec.md`](docs/product-spec.md) | Master product behavior, data model, scopes, offline & privacy rules |
| [`docs/app-spec.md`](docs/app-spec.md) | 5 destinations, 3-pane desktop layout, 5 skins, `?` popovers, and UX targets |
| [`docs/access-control-contract.md`](docs/access-control-contract.md) | Collection rule templates (`T1`-`T8R`) and scope boundaries |
| [`docs/tdd-01-architecture.md`](docs/tdd-01-architecture.md) | System invariants (`I1`-`I6`), data packs, and sync contracts |
| [`docs/HANDOFF.md`](docs/HANDOFF.md) | PR contract, operational guardrails, and v1.0.2 execution handoff |
| [`docs/tasks-board.md`](docs/tasks-board.md) | Completed engineering backlog and milestone exit criteria |
| [`docs/LOCKED_DECISIONS.md`](docs/LOCKED_DECISIONS.md) | Hard stop-line product, security, and Gemini zero-overage rulings enforced by `host/tests/locked_decisions.test.js` |
