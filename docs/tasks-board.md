# Master Tasks Board: TripPlanner v1.0 Ship Plan

| Field | Value |
|---|---|
| **Project** | TripPlanner ("Are We There Yet") — Windows + Android (Qt `6.11.1` / C++20 / QML), PocketBase `0.39.5`, Offline-First |
| **Baseline** | `0.6.41` on `master` (24 migrations, 51 collections, 26 design briefs `03`-`27` + `06b`) |
| **Target** | General Multi-Trip v1.0 Release (Cruises, Flights + Hotels, Road Trips, Rail) |
| **Last Updated** | 2026-12-08 |

## Phase Execution Summary

| Phase | Focus | Parallel Subagents | Status |
|---|---|---|---|
| **Phase 1** | Repo hygiene, `qmlcachegen` fix, brittle regex test pruning, cross-platform `verify:server` & cached CI | 3 (`A`, `B`, `C`) | **DONE** |
| **Phase 2** | P0 runtime bugs (`SessionAttach`, `OrtSession`, Qt6 `AudioOutput`, `UpdateService`) & server crash fixes | 3 (`A`, `B`, `C`) | **READY** |
| **Phase 3** | Real invite JWT auth, `X-TP-Device`, migration `025` conflict/ACL fixes & single scoped SQLite two-way sync | Serial schema + 2 (`A`, `B`) | BACKLOG |
| **Phase 4** | End-to-end 5-destination workflows & full decoupling from *Norwegian Escape* fixtures | 4 (`A`, `B`, `C`, `D`) | BACKLOG |
| **Phase 5** | Responsive 3-pane Windows layout, true dark/high-contrast skins, anchored `?` popovers & 200% text scale | 2 (`A`, `B`) | BACKLOG |
| **Phase 6** | Production Android keystore, Windows installer, Tailscale TLS, deploy automation & hardware sign-off (`K-8`) | 2 (`A`, `B`) + Hardware | BACKLOG |

## Detailed Phase Backlog

### Phase 1 — Repo Hygiene, Gate Pruning & Fast CI (DONE)
- [x] **P1-01**: Remove broken `.cursor/skills/{fleet,wave}` symlinks, portable `.claude/settings.json` hook paths, and 299 unreferenced historical review/TDD/session-handoff logs.
- [x] **P1-02**: Fix broken `Skin`/`Theme` bindings in [`features/onboarding/qml/OnboardingOverlay.qml`](../features/onboarding/qml/OnboardingOverlay.qml) and `modelData` in [`features/travel/qml/TravelItemSection.qml`](../features/travel/qml/TravelItemSection.qml); re-enable `qmlcachegen` across [`app/CMakeLists.txt`](../app/CMakeLists.txt) and [`client/CMakeLists.txt`](../client/CMakeLists.txt).
- [x] **P1-03**: Prune 30 brittle AST/semicolon/prose-policing JS tests, fix Linux/Node compatibility across all 194 kept Node test suites, align [`client/tools/word_budget_check.py`](../client/tools/word_budget_check.py) to 40 words/screen ([`docs/app-spec.md`](app-spec.md) §2.8), and include `AppServices.cpp` + `OrtSession.cpp` in C++ coverage.
- [x] **P1-04**: Add cross-platform [`host/tools/verify-server.mjs`](../host/tools/verify-server.mjs), Linux/macOS support in [`host/tools/pb-local.ps1`](../host/tools/pb-local.ps1) and [`tools/verify.ps1`](../tools/verify.ps1), and split/cached GitHub Actions in [`.github/workflows/ci.yml`](../.github/workflows/ci.yml).

### Phase 2 — P0 Runtime & Backend Crash Hotfixes (NEXT)
- [ ] **P2-01**: Wire `PlanViewModel` and `MoneyViewModel` in [`app/SessionAttach.cpp`](../app/SessionAttach.cpp) (`attachInstalled`), move `ArtworkSession`/`ServerSession` ownership out of `TodayViewModel` into `AppServices`, fix stack-pointer globals & join ONNX `QThreadPool` tasks on shutdown, unify `QSettings` org/app names, and attach `AudioOutput` to voice `MediaPlayer` instances.
- [ ] **P2-02**: Match `QFileInfo(path).fileName()` inside `ortLoadModelBytes` ([`client/vision-onnx/OrtSession.cpp`](../client/vision-onnx/OrtSession.cpp)), enable Android CLIP screening + `IScreenFaceOracle`, request Android 13+ `POST_NOTIFICATIONS` asynchronously, and make `UpdateService` platform-aware.
- [ ] **P2-03**: Replace uncaught `unmapped country` error in [`host/pb_hooks/entry/entry_rules_lib.js`](../host/pb_hooks/entry/entry_rules_lib.js) with graceful advisory fallback + per-trip `try/catch` and `trip.end` cutoff; fix `buildPassportTripPrompts` scope; fix `/api/tp/intown/commit` column names in [`host/pb_hooks/routes/intown_route_lib.js`](../host/pb_hooks/routes/intown_route_lib.js).

### Phase 3 — Real Auth, Migration `025` & Unified Scoped SQLite Sync
- [ ] **P3-01**: Fix `mintInvite` personal `home_scope` ownership + editor grants, return bearer JWT on `POST /api/tp/register`, and enforce `X-TP-Device` revocation checks.
- [ ] **P3-02**: Ship migration `025` (`rev`, `contested_fields`, tombstones on post-020 tables, owner-only `backup_targets` reads, `album_media.memory` -> `published_media`, cross-scope `AFTER_WRITE` checks, and server-resident author tracking in `conflicts`).
- [ ] **P3-03**: Consolidate the 8 local JSON/file storage silos into one WAL-mode scoped SQLite database (`Qt6::Sql`) wired end-to-end through `OnboardingService` JWT auth, `WriteQueue`, `SyncPushChannel` (create + update + tombstone), and `SyncPullChannel` (`WriteQueue::applyRemote()`).

### Phase 4 — Core 5-Destination Flows & Escape Decoupling
- [ ] **P4-01**: Today & Leave-by: live GPS -> `RouteMetricsService`, `has_departure_deadline` activation, cached offline map tiles, user capture hero resolution, live CTA & port-agent dialer.
- [ ] **P4-02**: Plan & In-Town: unified day-card timeline with currency dividers, occasion & travel-item CRUD on Plan, dynamic traveler chips, UI entry from `PortsScreen` into `InTownScreen`, synced `intown_votes`, and diary commit.
- [ ] **P4-03**: Prepare: zero-trip Prepare access, Task Inbox + FCM token registration + Document vault UI, server-triggered `packing_lib.recommend()` & `buildCashPlans()`, and item weights wired to `LuggageBalanceCalculator`.
- [ ] **P4-04**: Money & Memories: group `Expenses` ledger + receipt photo + settle-up math; functional 2-tap `ReviewTray`, Windows `FolderLibraryScanner`, `published_media` promotion on share approval, and Drive backup check before purge.

### Phase 5 — Desktop 3-Pane Shell, True Skins & Accessibility
- [ ] **P5-01**: Remove `400x852` phone bezel clamp in [`app/qml/AppFrame.qml`](../app/qml/AppFrame.qml); implement `Compact` / `Medium` (2-pane + rail) / `Expanded` (3-pane + centered dialogs) layouts, live scope switcher + 3dp private accent bars, reachable `SettingsScreen`, and desktop keyboard shortcuts.
- [ ] **P5-02**: Fix dark grounds on `Deck` (`#0B1B2E`) and `Night ashore` (`#05070B`), add `Plain` skin, add 3-signal Android skin proposals, replace full-screen `WhySheet` with per-row anchored `?` popovers, and fix 200% OS font-scale clipping.

### Phase 6 — Production Hardening, Signing & Release Packaging
- [ ] **P6-01**: Production Android signing keystore (replacing `debug.keystore`), Windows per-user installer + SHA-256 + SmartScreen guide, and dual-platform signed OTA updates.
- [ ] **P6-02**: Fix `ops-common.ps1` post-Keel paths, DPAPI-protect `pb-superuser.secrets.json`, enable Tailscale TLS + public HTTPS front, fix `T8` worker permissions for `walks`/`intown`, run `SERVER-2019` restore rehearsal, and complete physical ARM64 handset verification (`K-8`).
